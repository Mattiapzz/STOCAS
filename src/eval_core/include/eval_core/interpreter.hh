#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include <atom_core/atom.hh>
#include <symbol_table/symbol.hh>

/// @file
/// @brief Interpreted evaluator (M8-T1): compiles an `Atom` expression into
/// a linear bytecode `Program` (a sequence of `Instruction`s over a value
/// stack, native `double` precision) and executes it against concrete input
/// values. This is the *baseline correctness reference* every later
/// `eval_core` backend (CSE, generated-C++, SIMD/ASM/CUDA) is differentially
/// tested against - it is deliberately simple, not fast.
///
/// Supported `Atom` shapes: `Num`, `Var` (must appear in the `variables`
/// list passed to `compile()`), n-ary `Add`/`Mul`, `Pow` (`std::pow`, with
/// exact repeated squaring for small non-negative integer exponents - same
/// precedent as `calculus_core::taylor_series`'s `Pow` handling), and unary
/// `Fun` calls whose head has a registered builtin (see
/// `register_builtin_function()`). `sin`/`cos`/`exp`/`ln` are pre-registered
/// under `calculus_core`'s own symbol namespace (`get_symbol("calculus_core",
/// name)`) so a `Program` compiled from an atom built via
/// `calculus_core::sin_symbol()` etc. evaluates correctly - this is a
/// deliberate alignment-by-convention with calculus_core's existing
/// numeric-function symbols, not a module dependency (`eval_core` does not
/// link `calculus_core`). `Fun` calls with more than one argument, or headed
/// by a symbol with no registered builtin, are a compile-time error (fail
/// fast, not a silent wrong answer) - multi-argument builtins are a
/// documented, deliberate scope limit for this first `eval_core` task, same
/// spirit as poly_core/pattern_core's other documented deferrals.
///
/// `MultivariatePolynomial<R>` compilation (`poly_core`) is likewise
/// deferred to a later `eval_core` task - this task covers `Atom` only, not
/// `eval_core`'s full module-map scope.
namespace eval_core {

/// @brief A bytecode operation, executed over a value stack.
enum class OpCode : std::uint8_t {
  PushConst, ///< Pushes `Instruction::constant`.
  LoadVar,   ///< Pushes `inputs[Instruction::slot]`.
  Add,       ///< Pops two values, pushes their sum.
  Mul,       ///< Pops two values, pushes their product.
  Pow,       ///< Pops exponent then base, pushes `base ^ exponent`.
  Call1      ///< Pops one value, pushes `Instruction::unary_fn(value)`.
};

/// @brief A single bytecode instruction. Only the field(s) relevant to
/// `op` are meaningful; the rest are default-initialized and unused.
struct Instruction {
  OpCode op;                              ///< Which operation to execute.
  double constant = 0.0;                  ///< `PushConst`'s value.
  std::size_t slot = 0;                   ///< `LoadVar`'s index into `evaluate()`'s inputs.
  std::function<double(double)> unary_fn; ///< `Call1`'s function.
};

/// @brief A compiled, directly-executable program: a flat instruction
/// sequence plus the input variable order `LoadVar` slots refer to.
class Program {
public:
  Program() = default;

  /// @return The instruction sequence, in execution order.
  [[nodiscard]] const std::vector<Instruction>& instructions() const noexcept {
    return instructions_;
  }

  /// @return The input variable order - `evaluate()`'s `inputs` span must
  ///         have exactly this many entries, in this order.
  [[nodiscard]] const std::vector<symbol_table::Symbol>& variables() const noexcept {
    return variables_;
  }

private:
  friend Program compile(atom_core::AtomView, std::vector<symbol_table::Symbol>);

  std::vector<Instruction> instructions_;
  std::vector<symbol_table::Symbol> variables_;
};

/// @brief Registers (or overwrites) the numeric builtin for unary `Fun`
/// calls headed by @p head. Thread-safe with respect to concurrent
/// `compile()`/`register_builtin_function()` calls (same contract as
/// `calculus_core::register_derivative_hook`).
/// @param head The function symbol calls are matched against.
/// @param fn The builtin's numeric implementation.
void register_builtin_function(symbol_table::Symbol head, std::function<double(double)> fn);

/// @brief Compiles @p expr into a directly-executable `Program`.
/// @param expr The expression to compile.
/// @param variables The input variable order; every `Var` leaf in @p expr
///        must appear in this list.
/// @return The compiled program.
/// @throws std::invalid_argument if @p expr references a `Var` not present
///         in @p variables, or a `Fun` call that isn't unary or whose head
///         has no registered builtin (see `register_builtin_function()`).
[[nodiscard]] Program compile(atom_core::AtomView expr,
                              std::vector<symbol_table::Symbol> variables);

/// @brief Executes @p program against @p inputs.
/// @param program A program built by `compile()`.
/// @param inputs Input values, in `program.variables()`'s order.
/// @return The program's result.
/// @throws std::invalid_argument if `inputs.size() != program.variables().size()`.
[[nodiscard]] double evaluate(const Program& program, std::span<const double> inputs);

} // namespace eval_core
