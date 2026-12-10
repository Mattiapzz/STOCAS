#include "tensor_core_c_api.hh"

#include <algorithm>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>

#include <algebra_core/rings.hh>
#include <numerica_core/finite_field.hh>
#include <numerica_core/rational.hh>
#include <tensor_core/matrix.hh>

namespace {

using algebra_core::RationalField;
using numerica_core::Rational;
using tensor_core::Matrix;

const RationalField kField;

using FiniteFieldRingU64 = algebra_core::FiniteFieldRing<std::uint64_t>;
using FiniteFieldU64 = numerica_core::FiniteField<std::uint64_t>;

// Matrix<R>'s ring_ pointer is non-owning (see matrix.hh's lifetime
// contract), and unlike RationalField, FiniteFieldRing<T> is stateful
// (parameterized by the modulus chosen at creation) - it can't share a
// single process-wide static instance the way kField does, so each
// TensorCoreFiniteFieldMatrix owns its own ring alongside its Matrix.
// `modulus` is kept redundantly (not re-derived from `field`, which has no
// public accessor of its own) purely so this binding doesn't need to add
// one to algebra_core just for this - a self-contained, single-file fix.
struct FiniteFieldMatrixImpl {
  FiniteFieldRingU64 field;
  std::uint64_t modulus;
  Matrix<FiniteFieldRingU64> matrix;

  FiniteFieldMatrixImpl(std::uint64_t modulus_value, size_t rows, size_t cols)
    : field(modulus_value), modulus(modulus_value), matrix(field, rows, cols) {}
};

FiniteFieldMatrixImpl& unwrap_ff(TensorCoreFiniteFieldMatrix* matrix) {
  return *reinterpret_cast<FiniteFieldMatrixImpl*>(matrix);
}

const FiniteFieldMatrixImpl& unwrap_ff(const TensorCoreFiniteFieldMatrix* matrix) {
  return *reinterpret_cast<const FiniteFieldMatrixImpl*>(matrix);
}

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

TensorCoreStatus tensor_core_ff_matrix_create(std::uint64_t modulus,
                                              size_t rows,
                                              size_t cols,
                                              TensorCoreFiniteFieldMatrix** out_matrix) {
  if (out_matrix == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] {
    *out_matrix = reinterpret_cast<TensorCoreFiniteFieldMatrix*>(
        new FiniteFieldMatrixImpl(modulus, rows, cols));
  });
}

void tensor_core_ff_matrix_free(TensorCoreFiniteFieldMatrix* matrix) {
  delete reinterpret_cast<FiniteFieldMatrixImpl*>(matrix);
}

TensorCoreStatus tensor_core_ff_matrix_num_rows(const TensorCoreFiniteFieldMatrix* matrix,
                                                size_t* out_rows) {
  if (matrix == nullptr || out_rows == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] { *out_rows = unwrap_ff(matrix).matrix.num_rows(); });
}

TensorCoreStatus tensor_core_ff_matrix_num_cols(const TensorCoreFiniteFieldMatrix* matrix,
                                                size_t* out_cols) {
  if (matrix == nullptr || out_cols == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] { *out_cols = unwrap_ff(matrix).matrix.num_cols(); });
}

TensorCoreStatus tensor_core_ff_matrix_set(TensorCoreFiniteFieldMatrix* matrix,
                                           size_t row,
                                           size_t col,
                                           std::uint64_t value) {
  if (matrix == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] {
    FiniteFieldMatrixImpl& impl = unwrap_ff(matrix);
    impl.matrix(row, col) = FiniteFieldU64(impl.modulus, value);
  });
}

TensorCoreStatus tensor_core_ff_matrix_get(const TensorCoreFiniteFieldMatrix* matrix,
                                           size_t row,
                                           size_t col,
                                           std::uint64_t* out_value) {
  if (matrix == nullptr || out_value == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] { *out_value = unwrap_ff(matrix).matrix(row, col).value(); });
}

TensorCoreStatus tensor_core_ff_matrix_rank(const TensorCoreFiniteFieldMatrix* matrix,
                                            size_t* out_rank) {
  if (matrix == nullptr || out_rank == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] { *out_rank = unwrap_ff(matrix).matrix.rank(); });
}

TensorCoreStatus tensor_core_ff_matrix_solve(const TensorCoreFiniteFieldMatrix* coefficients,
                                             const TensorCoreFiniteFieldMatrix* rhs,
                                             TensorCoreFiniteFieldMatrix** out_solution) {
  if (coefficients == nullptr || rhs == nullptr || out_solution == nullptr) {
    return kTensorCoreErrorNullArgument;
  }
  return catch_all([&] {
    const FiniteFieldMatrixImpl& coeffs_impl = unwrap_ff(coefficients);
    const FiniteFieldMatrixImpl& rhs_impl = unwrap_ff(rhs);
    if (coeffs_impl.modulus != rhs_impl.modulus) {
      throw std::invalid_argument(
          "tensor_core_ff_matrix_solve: coefficients and rhs must share the same modulus");
    }
    Matrix<FiniteFieldRingU64> raw_solution = coeffs_impl.matrix.solve(rhs_impl.matrix);
    auto result = std::make_unique<FiniteFieldMatrixImpl>(
        coeffs_impl.modulus, raw_solution.num_rows(), raw_solution.num_cols());
    for (size_t r = 0; r < raw_solution.num_rows(); ++r) {
      for (size_t c = 0; c < raw_solution.num_cols(); ++c) {
        result->matrix(r, c) = raw_solution(r, c);
      }
    }
    *out_solution = reinterpret_cast<TensorCoreFiniteFieldMatrix*>(result.release());
  });
}
}
