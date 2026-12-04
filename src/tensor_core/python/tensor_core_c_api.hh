#pragma once

#include <stddef.h>
#include <stdint.h>

#include "tensor_core_export.hh"

/// @file
/// @brief Stable C ABI boundary for tensor_core, per CLAUDE.md §9. No C++
/// types cross this boundary; every exported function catches all
/// exceptions internally and returns a status code.
///
/// Unlike every other M9-T2 module, `tensor_core::Matrix<R>` doesn't
/// operate on `Atom`s at all - it's purely numeric - so this API needs no
/// dependency on atom_core's C API/header.
///
/// Scope (M9-T2): `Matrix<R>` is generic; this boundary fixes a single
/// concrete instantiation, `Matrix<algebra_core::RationalField>` (exact
/// rational arithmetic over ℚ) - `FiniteFieldRing<T>`/
/// `RationalPolynomialField` instantiations aren't exposed, a documented,
/// deliberate scope limit for this first tensor_core binding task.
/// Entries are *set* as `int64_t` numerator/denominator pairs (the common
/// case for hand-built test/example matrices, matching atom_core's
/// `atom_core_num_from_fraction` convention) but *read back* as an exact
/// base-10 string (`"n"` or `"n/d"`, matching `numerica_core::Rational::
/// to_string()`'s format) - a solved/multiplied result's entries aren't
/// bounded to `int64_t` range, so the general-case accessor must be
/// string-based even though the common-case constructor doesn't need to be.
extern "C" {

/// @brief Status codes returned by every tensor_core_* C API call.
typedef enum TensorCoreStatus {
  kTensorCoreOk = 0,
  kTensorCoreErrorNullArgument = 1,
  /// @brief A caught `std::invalid_argument` (a shape mismatch, a matrix
  /// not belonging to this API's owned set, or (for `solve()`) a
  /// non-square coefficient matrix or row-count mismatch).
  kTensorCoreErrorInvalidArgument = 2,
  /// @brief A caught `std::out_of_range` (a bad row/column index).
  kTensorCoreErrorOutOfRange = 3,
  /// @brief A caught `std::domain_error` (`solve()`'s coefficient matrix
  /// is singular or the system is inconsistent).
  kTensorCoreErrorDomain = 4,
  kTensorCoreErrorUnknown = 5,
} TensorCoreStatus;

/// @brief Opaque handle to a `tensor_core::Matrix<algebra_core::
/// RationalField>`.
typedef struct TensorCoreMatrix TensorCoreMatrix;

/// @brief Creates a @p rows x @p cols zero matrix.
/// @param rows Row count.
/// @param cols Column count.
/// @param out_matrix Receives the owning handle on success. Caller must
///        release it with tensor_core_matrix_free().
/// @return kTensorCoreOk on success, an error code otherwise.
TENSOR_CORE_EXPORT TensorCoreStatus tensor_core_matrix_create(size_t rows,
                                                              size_t cols,
                                                              TensorCoreMatrix** out_matrix);

/// @brief Releases a handle obtained from tensor_core_matrix_create() or
/// returned by another tensor_core_* call. Passing nullptr is a no-op.
/// @param matrix The handle to free.
TENSOR_CORE_EXPORT void tensor_core_matrix_free(TensorCoreMatrix* matrix);

/// @param matrix The matrix to query.
/// @param out_rows Receives the row count on success.
/// @return kTensorCoreOk on success, an error code otherwise.
TENSOR_CORE_EXPORT TensorCoreStatus tensor_core_matrix_num_rows(const TensorCoreMatrix* matrix,
                                                                size_t* out_rows);

/// @param matrix The matrix to query.
/// @param out_cols Receives the column count on success.
/// @return kTensorCoreOk on success, an error code otherwise.
TENSOR_CORE_EXPORT TensorCoreStatus tensor_core_matrix_num_cols(const TensorCoreMatrix* matrix,
                                                                size_t* out_cols);

/// @brief Sets the entry at (@p row, @p col) to `numerator / denominator`.
/// @param matrix The matrix to modify.
/// @param row Row index.
/// @param col Column index.
/// @param numerator The entry's numerator.
/// @param denominator The entry's denominator.
/// @return kTensorCoreOk on success, an error code otherwise.
/// @throws (mapped to kTensorCoreErrorOutOfRange) if @p row or @p col is
///         out of bounds.
/// @throws (mapped to kTensorCoreErrorDomain) if @p denominator is zero
///         (matches `numerica_core::Rational`'s own constructor contract).
TENSOR_CORE_EXPORT TensorCoreStatus tensor_core_matrix_set(
    TensorCoreMatrix* matrix, size_t row, size_t col, int64_t numerator, int64_t denominator);

/// @brief Reads the entry at (@p row, @p col) as an exact base-10 string.
/// @param matrix The matrix to query.
/// @param row Row index.
/// @param col Column index.
/// @param buffer Destination buffer.
/// @param buffer_size Size of @p buffer in bytes.
/// @param out_written Receives the number of bytes written (excluding the
///        null terminator), truncated to fit @p buffer_size if necessary.
/// @return kTensorCoreOk on success, an error code otherwise.
/// @throws (mapped to kTensorCoreErrorOutOfRange) if @p row or @p col is
///         out of bounds.
TENSOR_CORE_EXPORT TensorCoreStatus tensor_core_matrix_get(const TensorCoreMatrix* matrix,
                                                           size_t row,
                                                           size_t col,
                                                           char* buffer,
                                                           unsigned buffer_size,
                                                           unsigned* out_written);

/// @brief The row rank (number of linearly independent rows).
/// @param matrix The matrix to query.
/// @param out_rank Receives the rank on success.
/// @return kTensorCoreOk on success, an error code otherwise.
TENSOR_CORE_EXPORT TensorCoreStatus tensor_core_matrix_rank(const TensorCoreMatrix* matrix,
                                                            size_t* out_rank);

/// @brief Solves `coefficients * x = rhs` for a square coefficient matrix.
/// @param coefficients The coefficient matrix.
/// @param rhs The right-hand side(s).
/// @param out_solution Receives a newly-allocated solution matrix handle
///        on success. Caller must release it with
///        tensor_core_matrix_free(), same as any other matrix handle.
/// @return kTensorCoreOk on success, an error code otherwise.
/// @throws (mapped to kTensorCoreErrorInvalidArgument) if @p coefficients
///         isn't square, or `rhs`'s row count doesn't match.
/// @throws (mapped to kTensorCoreErrorDomain) if the system is
///         inconsistent or @p coefficients is singular.
TENSOR_CORE_EXPORT TensorCoreStatus tensor_core_matrix_solve(const TensorCoreMatrix* coefficients,
                                                             const TensorCoreMatrix* rhs,
                                                             TensorCoreMatrix** out_solution);
}
