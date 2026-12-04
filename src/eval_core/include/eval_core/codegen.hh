#pragma once

#include <memory>
#include <span>
#include <string>

#include <eval_core/interpreter.hh>

/// @file
/// @brief Generated-C++ backend (M8-T3): translates a `Program` (M8-T1,
/// optionally CSE'd - M8-T2) into a standalone C++ translation unit,
/// compiles it with the host C++ compiler into a temporary shared library,
/// and loads it - the most natural "fast" backend given the stack is
/// already C++, per the roadmap.
///
/// Codegen is a direct transliteration of the bytecode's own stack-machine
/// semantics onto a fixed-size local array (`double stack[N]`) and an
/// explicit slot array for `StoreSlot`/`LoadSlot` - not a from-scratch
/// expression-tree-to-C++ translation - so the generated function is
/// guaranteed semantically identical to `evaluate()`, not just "close":
/// same operation order, same `Pow` repeated-squaring special case
/// (duplicated verbatim as a generated static helper so it matches
/// `evaluate()`'s bit-for-bit, not just within tolerance).
///
/// Scope limit (documented, not silent): only the four built-ins
/// `eval_core` pre-registers under `calculus_core`'s namespace (`sin`,
/// `cos`, `exp`, `ln`) can be generated - codegen recognizes them by
/// fully-qualified name (`Instruction` now also carries that name, see
/// `interpreter.hh`), and there is no way to serialize an arbitrary
/// runtime-registered `std::function<double(double)>` (a user's custom
/// builtin) into source text. `compile_to_native()` throws rather than
/// silently dropping or miscompiling such a call.
namespace eval_core {

/// @brief Generates a standalone C++ translation unit implementing
/// @p program as `extern "C" double <function_name>(const double*
/// inputs)`.
/// @param program A program built by `compile()`/`compile_with_cse()`.
/// @param function_name The generated function's (extern "C") name.
/// @return The generated C++ source text.
/// @throws std::invalid_argument if @p program contains a `Call1`
///         instruction whose function isn't one of the four recognized
///         builtins (see this file's comment).
[[nodiscard]] std::string generate_cpp_source(const Program& program,
                                              const std::string& function_name);

/// @brief A function compiled at runtime from generated C++ source and
/// loaded via the platform's dynamic-loading API (`dlopen`/`dlsym` on
/// POSIX, `LoadLibrary`/`GetProcAddress` on Windows). Move-only; owns the
/// loaded shared library and the backing temporary files for its lifetime.
class GeneratedEvaluator {
public:
  /// @brief Transfers ownership of @p other's loaded library.
  /// @param other The evaluator to move from; left in a moved-from state.
  GeneratedEvaluator(GeneratedEvaluator&& other) noexcept;
  /// @brief Transfers ownership of @p other's loaded library.
  /// @param other The evaluator to move from; left in a moved-from state.
  /// @return `*this`.
  GeneratedEvaluator& operator=(GeneratedEvaluator&& other) noexcept;
  GeneratedEvaluator(const GeneratedEvaluator&) = delete;
  GeneratedEvaluator& operator=(const GeneratedEvaluator&) = delete;
  ~GeneratedEvaluator();

  /// @brief Executes the generated function against @p inputs.
  /// @param inputs Input values, in the originating `Program::variables()`
  ///        order.
  /// @return The result.
  [[nodiscard]] double evaluate(std::span<const double> inputs) const;

private:
  friend GeneratedEvaluator compile_to_native(const Program&);

  struct Impl;
  explicit GeneratedEvaluator(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

/// @brief Generates, compiles (with the host C++ compiler, invoked as a
/// subprocess), and loads a native evaluator for @p program.
/// @param program A program built by `compile()`/`compile_with_cse()`.
/// @return The loaded, directly-callable evaluator.
/// @throws std::invalid_argument if @p program can't be generated (see
///         `generate_cpp_source()`).
/// @throws std::runtime_error if the host compiler invocation fails, or
///         the resulting shared library can't be loaded.
[[nodiscard]] GeneratedEvaluator compile_to_native(const Program& program);

} // namespace eval_core
