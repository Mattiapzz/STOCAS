#pragma once

#include <vector>

#include <algebra_core/rings.hh>
#include <eval_core/interpreter.hh>
#include <poly_core/polynomial.hh>
#include <symbol_table/symbol.hh>

/// @file
/// @brief Compiles a `poly_core::MultivariatePolynomial<RationalField>`
/// directly into an `eval_core::Program` - the follow-up M8-T1 explicitly
/// deferred (see `interpreter.hh`'s file comment: "this task covers Atom
/// only, not eval_core's full module-map scope").
///
/// Implemented as a thin wrapper around `poly_core::polynomial_to_atom()`
/// plus the existing `Atom`-based `compile()`, rather than a second
/// bytecode generator: reuses the already-tested instruction-emission
/// logic directly, so a compiled polynomial program behaves identically
/// to compiling its equivalent `Atom` form - no new ways for the two
/// compilation paths to silently disagree.
namespace eval_core {

/// @brief Compiles @p polynomial into a directly-executable `Program`.
/// @param polynomial The polynomial to compile.
/// @param variables The input variable order; every variable @p polynomial
///        is defined over must appear in this list (see `compile(AtomView,
///        ...)`'s identical contract - this overload converts @p
///        polynomial to its equivalent `Atom` form and delegates to it).
/// @return The compiled program.
/// @throws std::invalid_argument if @p polynomial references a variable
///         not present in @p variables.
[[nodiscard]] Program
compile(const poly_core::MultivariatePolynomial<algebra_core::RationalField>& polynomial,
        std::vector<symbol_table::Symbol> variables);

} // namespace eval_core
