#include "tensor_core_c_api.hh"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>

#include <algebra_core/rings.hh>
#include <numerica_core/rational.hh>
#include <tensor_core/matrix.hh>

namespace {

using algebra_core::RationalField;
using numerica_core::Rational;
using tensor_core::Matrix;

const RationalField kField;

template <typename Fn> TensorCoreStatus catch_all(Fn&& fn) {
  try {
    fn();
    return kTensorCoreOk;
  } catch (const std::out_of_range&) {
    return kTensorCoreErrorOutOfRange;
  } catch (const std::domain_error&) {
    return kTensorCoreErrorDomain;
  } catch (const std::invalid_argument&) {
    return kTensorCoreErrorInvalidArgument;
  } catch (...) {
    return kTensorCoreErrorUnknown;
  }
}

Matrix<RationalField>& unwrap(TensorCoreMatrix* matrix) {
  return *reinterpret_cast<Matrix<RationalField>*>(matrix);
}

const Matrix<RationalField>& unwrap(const TensorCoreMatrix* matrix) {
  return *reinterpret_cast<const Matrix<RationalField>*>(matrix);
}

TensorCoreMatrix* wrap(Matrix<RationalField> matrix) {
  return reinterpret_cast<TensorCoreMatrix*>(new Matrix<RationalField>(std::move(matrix)));
}

} // namespace

extern "C" {

TensorCoreStatus
tensor_core_matrix_create(size_t rows, size_t cols, TensorCoreMatrix** out_matrix) {
  if (out_matrix == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] { *out_matrix = wrap(Matrix<RationalField>(kField, rows, cols)); });
}

void tensor_core_matrix_free(TensorCoreMatrix* matrix) {
  delete reinterpret_cast<Matrix<RationalField>*>(matrix);
}

TensorCoreStatus tensor_core_matrix_num_rows(const TensorCoreMatrix* matrix, size_t* out_rows) {
  if (matrix == nullptr || out_rows == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] { *out_rows = unwrap(matrix).num_rows(); });
}

TensorCoreStatus tensor_core_matrix_num_cols(const TensorCoreMatrix* matrix, size_t* out_cols) {
  if (matrix == nullptr || out_cols == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] { *out_cols = unwrap(matrix).num_cols(); });
}

TensorCoreStatus tensor_core_matrix_set(
    TensorCoreMatrix* matrix, size_t row, size_t col, int64_t numerator, int64_t denominator) {
  if (matrix == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] {
    if (denominator == 0) {
      throw std::invalid_argument("tensor_core_matrix_set: denominator must not be zero");
    }
    unwrap(matrix)(row, col) = Rational(numerator, denominator);
  });
}

TensorCoreStatus tensor_core_matrix_get(const TensorCoreMatrix* matrix,
                                        size_t row,
                                        size_t col,
                                        char* buffer,
                                        unsigned buffer_size,
                                        unsigned* out_written) {
  if (matrix == nullptr || buffer == nullptr || out_written == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] {
    const std::string text = unwrap(matrix)(row, col).to_string();
    const unsigned to_copy = static_cast<unsigned>(
        std::min<size_t>(text.size(), buffer_size == 0 ? 0 : buffer_size - 1));
    if (buffer_size > 0) {
      std::memcpy(buffer, text.data(), to_copy);
      buffer[to_copy] = '\0';
    }
    *out_written = to_copy;
  });
}

TensorCoreStatus tensor_core_matrix_rank(const TensorCoreMatrix* matrix, size_t* out_rank) {
  if (matrix == nullptr || out_rank == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] { *out_rank = unwrap(matrix).rank(); });
}

TensorCoreStatus tensor_core_matrix_solve(const TensorCoreMatrix* coefficients,
                                          const TensorCoreMatrix* rhs,
                                          TensorCoreMatrix** out_solution) {
  if (coefficients == nullptr || rhs == nullptr || out_solution == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] { *out_solution = wrap(unwrap(coefficients).solve(unwrap(rhs))); });
}
}
