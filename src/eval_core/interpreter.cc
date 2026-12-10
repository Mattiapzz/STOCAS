#include <cmath>
#include <map>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <utility>

#include <eval_core/interpreter.hh>

namespace eval_core {

namespace {

using atom_core::AtomTag;
using atom_core::AtomView;
using symbol_table::Symbol;

// Symbol has no operator< (only identity/equality is guaranteed by the
// symbol table contract) - same ordering trick as calculus_core's
// SymbolIdLess, duplicated locally rather than shared since eval_core
// doesn't otherwise depend on calculus_core/pattern_core.
struct SymbolIdLess {
  [[nodiscard]] bool operator()(const Symbol& lhs, const Symbol& rhs) const noexcept {
    return lhs.id() < rhs.id();
  }
};

using SlotMap = std::map<Symbol, std::size_t, SymbolIdLess>;

// Process-wide registry of per-function-head numeric builtins. Same
// reader/writer-split concurrency contract as calculus_core's HookRegistry:
// concurrent compile() calls only ever take the shared (read) lock.
class BuiltinRegistry {
public:
  static BuiltinRegistry& instance() {
    static BuiltinRegistry registry;
    return registry;
  }

  void set(Symbol head, std::function<double(double)> fn) {
    const std::unique_lock lock(mutex_);
    fns_[head] = std::move(fn);
  }

  [[nodiscard]] std::optional<std::function<double(double)>> get(Symbol head) const {
    const std::shared_lock lock(mutex_);
    const auto it = fns_.find(head);
    if (it == fns_.end()) {
      return std::nullopt;
    }
    return it->second;
  }

private:
  mutable std::shared_mutex mutex_;
  std::map<Symbol, std::function<double(double)>, SymbolIdLess> fns_;
};

void compile_node(AtomView node, std::vector<Instruction>& instructions, const SlotMap& slots) {
  switch (node.tag()) {
    case AtomTag::Num: {
      Instruction instr;
      instr.op = OpCode::PushConst;
      instr.constant = node.as_num().to_double();
      instructions.push_back(std::move(instr));
      return;
    }
    case AtomTag::Var: {
      const Symbol symbol = node.as_var();
      const auto it = slots.find(symbol);
      if (it == slots.end()) {
        throw std::invalid_argument("eval_core::compile: unbound variable '" +
                                    symbol_table::symbol_name(symbol) + "'");
      }
      Instruction instr;
      instr.op = OpCode::LoadVar;
      instr.slot = it->second;
      instructions.push_back(std::move(instr));
      return;
    }
    case AtomTag::Add:
    case AtomTag::Mul: {
      const std::size_t count = node.child_count();
      const OpCode op = node.tag() == AtomTag::Add ? OpCode::Add : OpCode::Mul;
      compile_node(node.child(0), instructions, slots);
      for (std::size_t i = 1; i < count; ++i) {
        compile_node(node.child(i), instructions, slots);
        Instruction instr;
        instr.op = op;
        instructions.push_back(instr);
      }
      return;
    }
    case AtomTag::Pow: {
      compile_node(node.child(0), instructions, slots);
      compile_node(node.child(1), instructions, slots);
      Instruction instr;
      instr.op = OpCode::Pow;
      instructions.push_back(instr);
      return;
    }
    case AtomTag::Fun: {
      if (node.child_count() != 1) {
        throw std::invalid_argument("eval_core::compile: only unary Fun calls are supported");
      }
      const Symbol head = node.function_head();
      const std::optional<std::function<double(double)>> fn = BuiltinRegistry::instance().get(head);
      if (!fn.has_value()) {
        throw std::invalid_argument("eval_core::compile: no builtin registered for function '" +
                                    symbol_table::symbol_name(head) + "'");
      }
      compile_node(node.child(0), instructions, slots);
      Instruction instr;
      instr.op = OpCode::Call1;
      instr.unary_fn = *fn;
      instr.function_name = symbol_table::symbol_name(head);
      instructions.push_back(std::move(instr));
      return;
    }
  }
}

// Pre-registers the same sin/cos/exp/ln symbols calculus_core's derivative
// rules use (see interpreter.hh's file comment) - alignment by shared
// symbol-table namespace, not a module dependency.
[[nodiscard]] Symbol sin_symbol() {
  static const Symbol symbol = symbol_table::get_symbol("calculus_core", "sin");
  return symbol;
}
[[nodiscard]] Symbol cos_symbol() {
  static const Symbol symbol = symbol_table::get_symbol("calculus_core", "cos");
  return symbol;
}
[[nodiscard]] Symbol exp_symbol() {
  static const Symbol symbol = symbol_table::get_symbol("calculus_core", "exp");
  return symbol;
}
[[nodiscard]] Symbol ln_symbol() {
  static const Symbol symbol = symbol_table::get_symbol("calculus_core", "ln");
  return symbol;
}

struct BuiltinPreregistration {
  BuiltinPreregistration() {
    register_builtin_function(sin_symbol(), [](double x) { return std::sin(x); });
    register_builtin_function(cos_symbol(), [](double x) { return std::cos(x); });
    register_builtin_function(exp_symbol(), [](double x) { return std::exp(x); });
    register_builtin_function(ln_symbol(), [](double x) { return std::log(x); });
  }
};
const BuiltinPreregistration kBuiltinPreregistration;

// Exact for small-magnitude integer exponents (repeated squaring), falling
// back to std::pow otherwise - same precedent as
// calculus_core::taylor_series's Pow handling (HyperDual::pow_integer /
// exp-log fallback), restated here since eval_core doesn't depend on
// numerica_core::HyperDual.
[[nodiscard]] double pow_double(double base, double exponent) {
  const double rounded = std::round(exponent);
  if (std::abs(exponent - rounded) < 1e-9 && std::abs(rounded) <= 64.0) {
    long long n = static_cast<long long>(rounded);
    const bool negative = n < 0;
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

} // namespace

void register_builtin_function(Symbol head, std::function<double(double)> fn) {
  BuiltinRegistry::instance().set(head, std::move(fn));
}

std::optional<std::function<double(double)>> lookup_builtin_function(Symbol head) {
  return BuiltinRegistry::instance().get(head);
}

Program compile(AtomView expr, std::vector<Symbol> variables) {
  SlotMap slots;
  for (std::size_t i = 0; i < variables.size(); ++i) {
    slots.emplace(variables[i], i);
  }
  std::vector<Instruction> instructions;
  compile_node(expr, instructions, slots);

  Program program;
  program.instructions_ = std::move(instructions);
  program.variables_ = std::move(variables);
  return program;
}

double evaluate(const Program& program, std::span<const double> inputs) {
  if (inputs.size() != program.variables().size()) {
    throw std::invalid_argument(
        "eval_core::evaluate: input count does not match program.variables()");
  }

  std::vector<double> stack;
  stack.reserve(program.instructions().size());
  std::vector<double> slots(program.num_slots());
  for (const Instruction& instr : program.instructions()) {
    switch (instr.op) {
      case OpCode::PushConst:
        stack.push_back(instr.constant);
        break;
      case OpCode::LoadVar:
        stack.push_back(inputs[instr.slot]);
        break;
      case OpCode::StoreSlot:
        slots[instr.slot] = stack.back();
        break;
      case OpCode::LoadSlot:
        stack.push_back(slots[instr.slot]);
        break;
      case OpCode::Add: {
        const double rhs = stack.back();
        stack.pop_back();
        const double lhs = stack.back();
        stack.pop_back();
        stack.push_back(lhs + rhs);
        break;
      }
      case OpCode::Mul: {
        const double rhs = stack.back();
        stack.pop_back();
        const double lhs = stack.back();
        stack.pop_back();
        stack.push_back(lhs * rhs);
        break;
      }
      case OpCode::Pow: {
        const double exponent = stack.back();
        stack.pop_back();
        const double base = stack.back();
        stack.pop_back();
        stack.push_back(pow_double(base, exponent));
        break;
      }
      case OpCode::Call1: {
        const double value = stack.back();
        stack.pop_back();
        stack.push_back(instr.unary_fn(value));
        break;
      }
    }
  }
  return stack.back();
}

} // namespace eval_core
