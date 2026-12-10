#pragma once

#include <atom_core_c_api.hh>
#include <stddef.h>

#include "poly_core_export.hh"

/// @file
/// @brief Stable C ABI boundary for poly_core, per CLAUDE.md §9. No C++
/// types cross this boundary; every exported function catches all
/// exceptions internally and returns a status code.
///
/// Reuses `AtomCoreAtom`/`AtomCoreAtomStore` from atom_core's C API
/// directly (see calculus_core_c_api.hh's file comment for the full
/// rationale).
///
/// Scope (M9-T2): poly_core's generic `MultivariatePolynomial<R>` template
/// can't cross the C ABI directly (no generic types here); this boundary
/// fixes a single concrete instantiation - `RationalPolynomial` (exact
/// rational-function arithmetic over ℚ, always auto-reduced to lowest
/// terms via GCD) - and exposes it entirely through `atom_to_rational_
/// polynomial()`/`rational_polynomial_to_atom()` round-trips: every
/// function here takes/returns plain `Atom`s, never a polynomial handle,
/// so the Python side never needs a second expression representation.
/// `poly_core_simplify_rational()` is thus a genuine "rational function
/// simplifier" (combine fractions, cancel common factors); the four
/// arithmetic functions combine two atoms as rational polynomials and
/// convert the (reduced) result back. `poly_core_gcd()` exposes
/// `rational_multivariate_gcd()` for plain polynomial inputs (a
/// nontrivial-denominator rational function is rejected, not silently
/// taken-the-numerator-of). Factorization/finite-field evaluation are
/// still not exposed - a documented, deliberate scope limit for this
/// first poly_core binding task.
///
/// Every function's variable list is a single, shared namespace plus an
/// array of bare names (`variables_namespace`/`variable_names`/
/// `variable_count`) - the common case, and the same convention
/// `atom_core_parse()` itself uses; a polynomial over variables spanning
/// more than one namespace isn't representable through this API.
extern "C" {

/// @brief Status codes returned by every poly_core_* C API call.
typedef enum PolyCoreStatus {
  kPolyCoreOk = 0,
  kPolyCoreErrorNullArgument = 1,
  /// @brief A caught `std::invalid_argument` (e.g. a `Fun` node, a
  /// variable not in the given list, or a non-integer `Pow` exponent - see
  /// `atom_to_rational_polynomial()`'s contract; or `lhs`/`rhs` from
  /// different stores for a binary operation).
  kPolyCoreErrorInvalidArgument = 2,
  /// @brief A caught `std::domain_error` (division by the zero
  /// polynomial, or a negative exponent applied to a zero base).
  kPolyCoreErrorDomain = 3,
  kPolyCoreErrorUnknown = 4,
} PolyCoreStatus;

/// @brief Converts @p expr to a `RationalPolynomial` and back - a genuine
/// rational-function simplifier (combines fractions, cancels common
/// factors via GCD).
/// @param expr The expression to simplify.
/// @param variables_namespace The namespace every variable in @p expr
///        (and @p variable_names) belongs to.
/// @param variable_names The expression's variables, in the order the
///        underlying polynomial representation should use.
/// @param variable_count Number of entries in @p variable_names.
/// @param out_atom Receives the simplified atom, built into @p expr's own
///        store.
/// @return kPolyCoreOk on success, an error code otherwise.
POLY_CORE_EXPORT PolyCoreStatus poly_core_simplify_rational(AtomCoreAtom expr,
                                                            const char* variables_namespace,
                                                            const char* const* variable_names,
                                                            size_t variable_count,
                                                            AtomCoreAtom* out_atom);

/// @brief `lhs + rhs`, as rational polynomials over the given variables.
/// @param lhs The left operand; its store is where @p out_atom is built.
/// @param rhs The right operand; must belong to the same store as @p lhs.
/// @param variables_namespace The namespace every variable belongs to.
/// @param variable_names The variables, in order.
/// @param variable_count Number of entries in @p variable_names.
/// @param out_atom Receives the (reduced) result on success.
/// @return kPolyCoreOk on success, an error code otherwise.
POLY_CORE_EXPORT PolyCoreStatus poly_core_rational_add(AtomCoreAtom lhs,
                                                       AtomCoreAtom rhs,
                                                       const char* variables_namespace,
                                                       const char* const* variable_names,
                                                       size_t variable_count,
                                                       AtomCoreAtom* out_atom);

/// @brief `lhs - rhs`, as rational polynomials. See `poly_core_rational_add`.
/// @param lhs The left operand; its store is where @p out_atom is built.
/// @param rhs The right operand; must belong to the same store as @p lhs.
/// @param variables_namespace The namespace every variable belongs to.
/// @param variable_names The variables, in order.
/// @param variable_count Number of entries in @p variable_names.
/// @param out_atom Receives the (reduced) result on success.
/// @return kPolyCoreOk on success, an error code otherwise.
POLY_CORE_EXPORT PolyCoreStatus poly_core_rational_sub(AtomCoreAtom lhs,
                                                       AtomCoreAtom rhs,
                                                       const char* variables_namespace,
                                                       const char* const* variable_names,
                                                       size_t variable_count,
                                                       AtomCoreAtom* out_atom);

/// @brief `lhs * rhs`, as rational polynomials. See `poly_core_rational_add`.
/// @param lhs The left operand; its store is where @p out_atom is built.
/// @param rhs The right operand; must belong to the same store as @p lhs.
/// @param variables_namespace The namespace every variable belongs to.
/// @param variable_names The variables, in order.
/// @param variable_count Number of entries in @p variable_names.
/// @param out_atom Receives the (reduced) result on success.
/// @return kPolyCoreOk on success, an error code otherwise.
POLY_CORE_EXPORT PolyCoreStatus poly_core_rational_mul(AtomCoreAtom lhs,
                                                       AtomCoreAtom rhs,
                                                       const char* variables_namespace,
                                                       const char* const* variable_names,
                                                       size_t variable_count,
                                                       AtomCoreAtom* out_atom);

/// @brief `lhs / rhs`, as rational polynomials. See `poly_core_rational_add`.
/// @param lhs The left operand; its store is where @p out_atom is built.
/// @param rhs The right operand; must belong to the same store as @p lhs.
/// @param variables_namespace The namespace every variable belongs to.
/// @param variable_names The variables, in order.
/// @param variable_count Number of entries in @p variable_names.
/// @param out_atom Receives the (reduced) result on success.
/// @return kPolyCoreOk on success, an error code otherwise.
/// @throws (mapped to kPolyCoreErrorDomain) if @p rhs is zero.
POLY_CORE_EXPORT PolyCoreStatus poly_core_rational_div(AtomCoreAtom lhs,
                                                       AtomCoreAtom rhs,
                                                       const char* variables_namespace,
                                                       const char* const* variable_names,
                                                       size_t variable_count,
                                                       AtomCoreAtom* out_atom);

/// @brief The GCD of @p lhs and @p rhs as plain polynomials (not rational
/// functions) over the given variables, monic-normalized.
/// @param lhs The first operand; its store is where @p out_atom is built.
/// @param rhs The second operand; must belong to the same store as @p lhs.
/// @param variables_namespace The namespace every variable belongs to.
/// @param variable_names The variables, in order.
/// @param variable_count Number of entries in @p variable_names.
/// @param out_atom Receives the GCD on success.
/// @return kPolyCoreOk on success, an error code otherwise.
/// @throws (mapped to kPolyCoreErrorInvalidArgument) if @p lhs or @p rhs
///         has a nontrivial denominator as a rational function (this
///         function only accepts plain polynomials).
/// @throws (mapped to kPolyCoreErrorUnknown) if no verified GCD could be
///         computed (`std::runtime_error` - see
///         `rational_multivariate_gcd()`'s own contract; extremely
///         unlikely absent pathological coefficients).
POLY_CORE_EXPORT PolyCoreStatus poly_core_gcd(AtomCoreAtom lhs,
                                              AtomCoreAtom rhs,
                                              const char* variables_namespace,
                                              const char* const* variable_names,
                                              size_t variable_count,
                                              AtomCoreAtom* out_atom);
}
