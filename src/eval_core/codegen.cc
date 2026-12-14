#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

#if defined(_WIN32)
// NOMINMAX: windows.h otherwise #defines max/min function-like macros,
// which textually corrupt every std::max/std::min call below it in this
// file (MSVC error C2589 "'(' illegal token on right side of '::'' at
// `std::max(...)` - the macro expansion mangles the `std::max(` token
// sequence). WIN32_LEAN_AND_MEAN trims windows.h's own transitive include
// set (winsock, etc.) that this file has no use for.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <process.h>
#include <windows.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#endif

#include <eval_core/codegen.hh>

#ifndef STOCAS_CXX_COMPILER
#error "STOCAS_CXX_COMPILER must be injected by CMake (see src/eval_core/CMakeLists.txt)"
#endif

namespace eval_core {

namespace {

[[nodiscard]] long current_process_id() {
#if defined(_WIN32)
  return static_cast<long>(_getpid());
#else
  return static_cast<long>(getpid());
#endif
}

// A base-10 double literal precise enough to round-trip exactly (17
// significant digits suffices for any IEEE-754 double), with a trailing
// ".0" forced on whole numbers so it parses as `double`, not `int`.
[[nodiscard]] std::string double_literal(double value) {
  std::ostringstream out;
  out.precision(17);
  out << value;
  std::string text = out.str();
  if (text.find_first_of(".eEnN") == std::string::npos) { // no '.', exponent, nan/inf marker
    text += ".0";
  }
  return text;
}

// Verbatim restatement of interpreter.cc's pow_double() as generated
// source, so Pow codegens to bit-for-bit the same result as evaluate() -
// not just "within tolerance".
constexpr const char* kPowHelperSource = R"cpp(
static double stocas_pow_double(double base, double exponent) {
  double rounded = std::round(exponent);
  if (std::abs(exponent - rounded) < 1e-9 && std::abs(rounded) <= 64.0) {
    long long n = static_cast<long long>(rounded);
    bool negative = n < 0;
    if (negative) {
      n = -n;
    }
    double accumulator = 1.0;
    double squared_base = base;
    while (n > 0) {
      if ((n & 1) != 0) {
        accumulator *= squared_base;
      }
      squared_base *= squared_base;
      n >>= 1;
    }
    return negative ? 1.0 / accumulator : accumulator;
  }
  return std::pow(base, exponent);
}
)cpp";

// Maps a Call1 instruction's fully-qualified function name to the C++
// standard-library call that implements it - only the four builtins
// eval_core itself pre-registers (see interpreter.hh's file comment) are
// recognized; anything else can't be generated (see codegen.hh's scope
// limit note).
[[nodiscard]] const char* builtin_call_expression(const std::string& function_name) {
  if (function_name == "calculus_core::sin") {
    return "std::sin";
  }
  if (function_name == "calculus_core::cos") {
    return "std::cos";
  }
  if (function_name == "calculus_core::exp") {
    return "std::exp";
  }
  if (function_name == "calculus_core::ln") {
    return "std::log";
  }
  throw std::invalid_argument(
      "eval_core::generate_cpp_source: cannot generate code for function '" + function_name +
      "' (only sin/cos/exp/ln are supported - see codegen.hh)");
}

} // namespace

std::string generate_cpp_source(const Program& program, const std::string& function_name) {
  std::size_t depth = 0;
  std::size_t max_depth = 0;
  for (const Instruction& instr : program.instructions()) {
    switch (instr.op) {
      case OpCode::PushConst:
      case OpCode::LoadVar:
      case OpCode::LoadSlot:
        ++depth;
        break;
      case OpCode::Add:
      case OpCode::Mul:
      case OpCode::Pow:
        --depth;
        break;
      case OpCode::Call1:
      case OpCode::StoreSlot:
        break;
    }
    max_depth = std::max(max_depth, depth);
  }
  max_depth = std::max<std::size_t>(max_depth, 1);

  std::ostringstream out;
  out << "#include <cmath>\n"
      << kPowHelperSource << "\nextern \"C\" double " << function_name
      << "(const double* inputs) {\n";
  out << "  double stack[" << max_depth << "];\n  int sp = 0;\n";
  if (program.num_slots() > 0) {
    out << "  double slots[" << program.num_slots() << "];\n";
  }

  for (const Instruction& instr : program.instructions()) {
    switch (instr.op) {
      case OpCode::PushConst:
        out << "  stack[sp++] = " << double_literal(instr.constant) << ";\n";
        break;
      case OpCode::LoadVar:
        out << "  stack[sp++] = inputs[" << instr.slot << "];\n";
        break;
      case OpCode::Add:
        out << "  stack[sp - 2] = stack[sp - 2] + stack[sp - 1]; --sp;\n";
        break;
      case OpCode::Mul:
        out << "  stack[sp - 2] = stack[sp - 2] * stack[sp - 1]; --sp;\n";
        break;
      case OpCode::Pow:
        out << "  stack[sp - 2] = stocas_pow_double(stack[sp - 2], stack[sp - 1]); --sp;\n";
        break;
      case OpCode::Call1:
        out << "  stack[sp - 1] = " << builtin_call_expression(instr.function_name)
            << "(stack[sp - 1]);\n";
        break;
      case OpCode::StoreSlot:
        out << "  slots[" << instr.slot << "] = stack[sp - 1];\n";
        break;
      case OpCode::LoadSlot:
        out << "  stack[sp++] = slots[" << instr.slot << "];\n";
        break;
    }
  }
  out << "  return stack[0];\n}\n";
  return out.str();
}

struct GeneratedEvaluator::Impl {
  std::filesystem::path source_path;
  std::filesystem::path library_path;
  void* handle = nullptr;
  double (*fn)(const double*) = nullptr;
  std::size_t num_variables = 0;

  ~Impl() {
    if (handle != nullptr) {
#if defined(_WIN32)
      FreeLibrary(static_cast<HMODULE>(handle));
#else
      dlclose(handle);
#endif
    }
    std::error_code ec;
    std::filesystem::remove(source_path, ec);
    std::filesystem::remove(library_path, ec);
  }
};

GeneratedEvaluator::GeneratedEvaluator(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
GeneratedEvaluator::GeneratedEvaluator(GeneratedEvaluator&&) noexcept = default;
GeneratedEvaluator& GeneratedEvaluator::operator=(GeneratedEvaluator&&) noexcept = default;
GeneratedEvaluator::~GeneratedEvaluator() = default;

double GeneratedEvaluator::evaluate(std::span<const double> inputs) const {
  if (inputs.size() != impl_->num_variables) {
    throw std::invalid_argument(
        "eval_core::GeneratedEvaluator::evaluate: input count does not match the originating "
        "Program::variables()");
  }
  return impl_->fn(inputs.data());
}

GeneratedEvaluator compile_to_native(const Program& program) {
  static std::atomic<int> counter{0};
  const int id = counter.fetch_add(1);
  const std::string function_name = "stocas_generated_eval";
  const std::string source = generate_cpp_source(program, function_name);

  const std::filesystem::path dir = std::filesystem::temp_directory_path();
  const std::string base_name =
      "stocas_eval_core_gen_" + std::to_string(current_process_id()) + "_" + std::to_string(id);
  const std::filesystem::path source_path = dir / (base_name + ".cc");
#if defined(_WIN32)
  const std::filesystem::path library_path = dir / (base_name + ".dll");
#elif defined(__APPLE__)
  const std::filesystem::path library_path = dir / (base_name + ".dylib");
#else
  const std::filesystem::path library_path = dir / (base_name + ".so");
#endif
  const std::filesystem::path log_path = dir / (base_name + ".log");

  {
    std::ofstream source_out(source_path);
    source_out << source;
  }

#if defined(_WIN32)
  // extern "C" (in the generated source) only controls name mangling, not
  // Windows export visibility - unlike CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS
  // (CMakeLists.txt), which only applies to CMake-managed targets, this
  // ad-hoc cl.exe /LD invocation has no such help, so /EXPORT:<symbol> is
  // required or the DLL exports nothing and GetProcAddress()/dlsym()-
  // equivalent symbol resolution below fails. Found by this file's own
  // compile_to_native() tests, the first to exercise this path on Windows.
  const std::string command = "cl.exe /nologo /LD /std:c++20 /O2 \"" + source_path.string() +
                              "\" /Fe:\"" + library_path.string() +
                              "\" /link /EXPORT:" + function_name + " > \"" + log_path.string() +
                              "\" 2>&1";
#elif defined(__APPLE__)
  const std::string command = std::string(STOCAS_CXX_COMPILER) +
                              " -dynamiclib -O2 -std=c++20 -o \"" + library_path.string() +
                              "\" \"" + source_path.string() + "\" > \"" + log_path.string() +
                              "\" 2>&1";
#else
  const std::string command = std::string(STOCAS_CXX_COMPILER) +
                              " -shared -fPIC -O2 -std=c++20 -o \"" + library_path.string() +
                              "\" \"" + source_path.string() + "\" > \"" + log_path.string() +
                              "\" 2>&1";
#endif

  const int result = std::system(command.c_str());

  std::string log_contents;
  {
    std::ifstream log_in(log_path);
    std::ostringstream log_buf;
    log_buf << log_in.rdbuf();
    log_contents = log_buf.str();
  }
  std::error_code ec;
  std::filesystem::remove(log_path, ec);

  if (result != 0) {
    std::filesystem::remove(source_path, ec);
    throw std::runtime_error("eval_core::compile_to_native: host compiler invocation failed:\n" +
                             log_contents);
  }

  auto impl = std::make_unique<GeneratedEvaluator::Impl>();
  impl->source_path = source_path;
  impl->library_path = library_path;
  impl->num_variables = program.variables().size();

#if defined(_WIN32)
  HMODULE module = LoadLibraryA(library_path.string().c_str());
  if (module == nullptr) {
    throw std::runtime_error("eval_core::compile_to_native: failed to load the generated library");
  }
  impl->handle = module;
  auto* fn =
      reinterpret_cast<double (*)(const double*)>(GetProcAddress(module, function_name.c_str()));
#else
  void* module = dlopen(library_path.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (module == nullptr) {
    const char* error = dlerror();
    throw std::runtime_error("eval_core::compile_to_native: dlopen failed: " +
                             std::string(error != nullptr ? error : "unknown error"));
  }
  impl->handle = module;
  auto* fn = reinterpret_cast<double (*)(const double*)>(dlsym(module, function_name.c_str()));
#endif
  if (fn == nullptr) {
    throw std::runtime_error(
        "eval_core::compile_to_native: could not resolve the generated function symbol");
  }
  impl->fn = fn;

  return GeneratedEvaluator(std::move(impl));
}

} // namespace eval_core
