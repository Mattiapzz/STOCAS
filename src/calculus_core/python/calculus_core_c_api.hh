#pragma once

#include <atom_core_c_api.hh>

#include "calculus_core_export.hh"

/// @file
/// @brief Stable C ABI boundary for calculus_core, per CLAUDE.md §9. No C++
/// types cross this boundary; every exported function catches all
/// exceptions internally and returns a status code.
///
/// Reuses `AtomCoreAtom`/`AtomCoreAtomStore` from atom_core's C API
/// (`atom_core_c_api.hh`) directly rather than inventing a second,
/// incompatible handle type for the same concept - every atom this API
/// operates on necessarily came from an `atom_core`-created store already.
/// `AtomCoreAtom::store` is (per `atom_core_c_api.cc`'s own convention) a
/// type-erased pointer to the *real* `atom_core::AtomStore`, not to the
/// opaque `AtomCoreAtomStore` wrapper - so a function that only needs to
/// build *into* the store an input atom already belongs to (both functions
/// below) takes no separate store parameter at all, it reuses the input
/// atom's own `store` field. This module links `atom_core`'s C++ library
/// directly (not `atom_core_c_api`'s shared library) and only borrows its
/// header for the shared struct layout.
///
/// Scope (M9-T2): `derivative()` and `taylor_series()`. `taylor_series()`
/// is a compile-time-`Order` template in C++; this boundary fixes a single
/// maximum order (`calculus_core_max_series_order()`) and always computes
/// that many coefficients internally, truncating to the caller's
/// requested order - simpler than exposing a runtime-to-compile-time
/// dispatch table, a documented, deliberate scope choice.
extern "C" {

/// @brief Status codes returned by every calculus_core_* C API call.
typedef enum CalculusCoreStatus {
  kCalculusCoreOk = 0,
  kCalculusCoreErrorNullArgument = 1,
  /// @brief A caught `std::invalid_argument` (e.g. no derivative hook for
  /// a `Fun` head, a free variable other than the expansion variable, a
  /// non-unary `Fun` call, or a requested series order exceeding
  /// `calculus_core_max_series_order()`).
  kCalculusCoreErrorInvalidArgument = 2,
  /// @brief A caught `std::domain_error` (a pole or non-positive `log`
  /// argument hit while expanding a series).
  kCalculusCoreErrorDomain = 3,
  kCalculusCoreErrorUnknown = 4,
} CalculusCoreStatus;

/// @return The maximum series order `calculus_core_taylor_series()` can
///         compute (its `order` parameter must be `<=` this value).
CALCULUS_CORE_EXPORT unsigned calculus_core_max_series_order(void);

/// @brief Differentiates @p expr with respect to the symbol
/// `variable_namespace::variable_name`, built into @p expr's own store.
/// @param expr The expression to differentiate.
/// @param variable_namespace The differentiation variable's namespace.
/// @param variable_name The differentiation variable's name within that namespace.
/// @param out_atom Receives the (unsimplified) derivative on success.
/// @return kCalculusCoreOk on success, an error code otherwise.
/// @throws (mapped to kCalculusCoreErrorInvalidArgument) if @p expr
///         contains a `Fun` call headed by a symbol with no registered
///         derivative hook.
CALCULUS_CORE_EXPORT CalculusCoreStatus calculus_core_derivative(AtomCoreAtom expr,
                                                                 const char* variable_namespace,
                                                                 const char* variable_name,
                                                                 AtomCoreAtom* out_atom);

/// @brief Expands @p expr in a Taylor series around `variable == point`,
/// through @p order, via forward-mode automatic differentiation (see
/// `calculus_core::taylor_series`'s contract - supported node/function
/// shapes, the integer-`Pow` special case, Taylor-only/no-Laurent limit).
/// @param expr The expression to expand; must contain no free variable
///        other than `variable_namespace::variable_name`.
/// @param variable_namespace The expansion variable's namespace.
/// @param variable_name The expansion variable's name within that namespace.
/// @param point The expansion point.
/// @param order The truncation order; must be `<=
///        calculus_core_max_series_order()`.
/// @param out_coefficients Receives `order + 1` coefficients (of `(x -
///        point)^0` through `(x - point)^order`); caller-allocated, at
///        least `order + 1` entries.
/// @return kCalculusCoreOk on success, an error code otherwise.
/// @throws (mapped to kCalculusCoreErrorInvalidArgument) if @p order
///         exceeds `calculus_core_max_series_order()`, @p expr contains a
///         free variable other than the expansion variable, or a `Fun`
///         call that isn't unary or isn't one of sin/cos/exp/ln.
/// @throws (mapped to kCalculusCoreErrorDomain) if evaluation hits a pole
///         or a `log` of a non-positive constant term.
CALCULUS_CORE_EXPORT CalculusCoreStatus calculus_core_taylor_series(AtomCoreAtom expr,
                                                                    const char* variable_namespace,
                                                                    const char* variable_name,
                                                                    double point,
                                                                    unsigned order,
                                                                    double* out_coefficients);
}
