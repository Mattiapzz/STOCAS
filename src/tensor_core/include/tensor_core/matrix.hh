#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <algebra_core/concepts.hh>
#include <algebra_core/generic_algorithms.hh>

/// @file
/// @brief `Matrix<R>` (M6-T3): a dense matrix generic over any
/// `algebra_core::Ring`, following the same "generic over a ring-struct
/// type, never a concrete numeric type" discipline as
/// `poly_core::MultivariatePolynomial` (see algebra_core/concepts.hh's
/// coherence-risk note). Row reduction and `solve()` reuse
/// `algebra_core::row_reduce` (M2-T2) directly rather than reimplementing
/// Gauss-Jordan elimination a second time.
///
/// Header-only: every member is a function template over `R`, so (like
/// `algebra_core::generic_algorithms.hh` and
/// `poly_core::MultivariatePolynomial`) there is no non-template
/// translation unit to place in a .cc - tensor_core is declared as a CMake
/// INTERFACE library for exactly this reason (see
/// src/tensor_core/CMakeLists.txt).
namespace tensor_core {

/// @brief A dense `rows x cols` matrix over `R::Element`.
///
/// Holds a non-owning pointer to the `R` ring instance used to build it -
/// same lifetime contract as `poly_core::MultivariatePolynomial`: the ring
/// must outlive the matrix. Row reduction / rank / solve additionally
/// require `R` to satisfy `algebra_core::Field` (division by a pivot is
/// needed); construction and plain arithmetic only need `algebra_core::Ring`.
template <typename R>
  requires algebra_core::Ring<R>
class Matrix {
public:
  /// @brief The matrix's entry type (`R::Element`).
  using Element = typename R::Element;

  /// @brief Builds a @p rows x @p cols zero matrix.
  /// @param ring The ring instance to build entries from; must outlive this matrix.
  /// @param rows Row count.
  /// @param cols Column count.
  Matrix(const R& ring, std::size_t rows, std::size_t cols)
    : ring_(&ring), rows_(rows, std::vector<Element>(cols, ring.zero())) {}

  /// @brief Builds a matrix from explicit row-major data.
  /// @param ring The ring instance to build entries from; must outlive this matrix.
  /// @param data Row-major entries; `data.size()` rows, `data.front().size()` columns.
  /// @throws std::invalid_argument if the rows of @p data don't all have
  ///         the same length.
  Matrix(const R& ring, std::vector<std::vector<Element>> data)
    : ring_(&ring), rows_(std::move(data)) {
    const std::size_t cols = rows_.empty() ? 0 : rows_.front().size();
    for (const auto& row : rows_) {
      if (row.size() != cols) {
        throw std::invalid_argument("Matrix: ragged row data (inconsistent column count)");
      }
    }
  }

  /// @brief The @p n x @p n identity matrix (`ring.one()` on the diagonal,
  /// `ring.zero()` elsewhere).
  /// @param ring The ring instance to build entries from; must outlive the result.
  /// @param n The identity matrix's row/column count.
  /// @return The @p n x @p n identity matrix.
  [[nodiscard]] static Matrix identity(const R& ring, std::size_t n) {
    Matrix result(ring, n, n);
    for (std::size_t i = 0; i < n; ++i) {
      result.rows_[i][i] = ring.one();
    }
    return result;
  }

  /// @return The number of rows.
  [[nodiscard]] std::size_t num_rows() const noexcept { return rows_.size(); }
  /// @return The number of columns.
  [[nodiscard]] std::size_t num_cols() const noexcept {
    return rows_.empty() ? 0 : rows_.front().size();
  }

  /// @param row Row index.
  /// @param col Column index.
  /// @return The entry at (@p row, @p col).
  /// @throws std::out_of_range if @p row or @p col is out of bounds.
  [[nodiscard]] const Element& operator()(std::size_t row, std::size_t col) const {
    return rows_.at(row).at(col);
  }
  /// @param row Row index.
  /// @param col Column index.
  /// @return The entry at (@p row, @p col).
  /// @throws std::out_of_range if @p row or @p col is out of bounds.
  [[nodiscard]] Element& operator()(std::size_t row, std::size_t col) {
    return rows_.at(row).at(col);
  }

  /// @brief Structural (entrywise) equality.
  /// @param other The matrix to compare against.
  /// @return true iff @p other has the same shape and entries.
  [[nodiscard]] bool operator==(const Matrix& other) const { return rows_ == other.rows_; }

  /// @param other The matrix to add.
  /// @return `*this + other`, entrywise.
  /// @throws std::invalid_argument if the shapes of `*this` and @p other differ.
  [[nodiscard]] Matrix operator+(const Matrix& other) const {
    require_same_shape(other, "operator+");
    Matrix result(*ring_, num_rows(), num_cols());
    for (std::size_t r = 0; r < num_rows(); ++r) {
      for (std::size_t c = 0; c < num_cols(); ++c) {
        result.rows_[r][c] = ring_->add(rows_[r][c], other.rows_[r][c]);
      }
    }
    return result;
  }

  /// @param other The matrix to subtract.
  /// @return `*this - other`, entrywise.
  /// @throws std::invalid_argument if the shapes of `*this` and @p other differ.
  [[nodiscard]] Matrix operator-(const Matrix& other) const {
    require_same_shape(other, "operator-");
    Matrix result(*ring_, num_rows(), num_cols());
    for (std::size_t r = 0; r < num_rows(); ++r) {
      for (std::size_t c = 0; c < num_cols(); ++c) {
        result.rows_[r][c] = ring_->sub(rows_[r][c], other.rows_[r][c]);
      }
    }
    return result;
  }

  /// @brief Matrix product `(*this) * other`.
  /// @param other The right-hand factor.
  /// @return The matrix product.
  /// @throws std::invalid_argument if `num_cols() != other.num_rows()`.
  [[nodiscard]] Matrix operator*(const Matrix& other) const {
    if (num_cols() != other.num_rows()) {
      throw std::invalid_argument("Matrix::operator*: inner dimensions do not match");
    }
    Matrix result(*ring_, num_rows(), other.num_cols());
    for (std::size_t r = 0; r < num_rows(); ++r) {
      for (std::size_t k = 0; k < num_cols(); ++k) {
        for (std::size_t c = 0; c < other.num_cols(); ++c) {
          result.rows_[r][c] =
              ring_->add(result.rows_[r][c], ring_->mul(rows_[r][k], other.rows_[k][c]));
        }
      }
    }
    return result;
  }

  /// @brief In-place Gauss-Jordan reduction to reduced row echelon form, via
  /// `algebra_core::row_reduce` (M2-T2).
  void row_reduce()
    requires algebra_core::Field<R>
  {
    algebra_core::row_reduce(*ring_, rows_);
  }

  /// @brief The row rank (number of linearly independent rows), computed on
  /// a reduced copy - does not mutate `*this`.
  /// @return The row rank.
  [[nodiscard]] std::size_t rank() const
    requires algebra_core::Field<R>
  {
    std::vector<std::vector<Element>> copy = rows_;
    algebra_core::row_reduce(*ring_, copy);
    std::size_t count = 0;
    for (const auto& row : copy) {
      for (const Element& value : row) {
        if (!(value == ring_->zero())) {
          ++count;
          break;
        }
      }
    }
    return count;
  }

  /// @brief Solves `(*this) * x = rhs` for a square coefficient matrix,
  /// via Gauss-Jordan elimination on the augmented matrix `[*this | rhs]`.
  /// @p rhs may have more than one column, solving several right-hand sides
  /// at once; the returned matrix has one row per variable (`num_cols()`
  /// rows) and `rhs.num_cols()` columns.
  /// @param rhs The right-hand side(s).
  /// @return `x` such that `(*this) * x == rhs`.
  /// @throws std::invalid_argument if `*this` is not square, or if
  ///         `rhs.num_rows() != num_rows()`.
  /// @throws std::domain_error if the system is inconsistent (no solution)
  ///         or `*this` is singular (not full rank, so no *unique*
  ///         solution) - never returns a wrong or partial answer silently.
  [[nodiscard]] Matrix solve(const Matrix& rhs) const
    requires algebra_core::Field<R>
  {
    const std::size_t n = num_rows();
    if (n != num_cols()) {
      throw std::invalid_argument("Matrix::solve: coefficient matrix is not square");
    }
    if (rhs.num_rows() != n) {
      throw std::invalid_argument("Matrix::solve: rhs row count does not match coefficient matrix");
    }
    const std::size_t k = rhs.num_cols();

    std::vector<std::vector<Element>> augmented(n, std::vector<Element>(n + k, ring_->zero()));
    for (std::size_t r = 0; r < n; ++r) {
      for (std::size_t c = 0; c < n; ++c) {
        augmented[r][c] = rows_[r][c];
      }
      for (std::size_t c = 0; c < k; ++c) {
        augmented[r][n + c] = rhs.rows_[r][c];
      }
    }
    algebra_core::row_reduce(*ring_, augmented);

    // Every row's leading nonzero entry (its pivot column, in RREF) lands
    // strictly after the previous row's, so with exactly `n` rows and `n`
    // coefficient columns: a pivot column >= n means that row's whole
    // coefficient block was zero (inconsistent, if its rhs block isn't);
    // `n` such pivots found within [0, n) is only possible if they are a
    // bijection onto the n columns (full rank, unique solution).
    Matrix result(*ring_, n, k);
    std::size_t pivot_rows_found = 0;
    for (std::size_t r = 0; r < n; ++r) {
      std::size_t pivot_col = n + k;
      for (std::size_t c = 0; c < n + k; ++c) {
        if (!(augmented[r][c] == ring_->zero())) {
          pivot_col = c;
          break;
        }
      }
      if (pivot_col == n + k) {
        continue; // All-zero row: a redundant equation, no information lost.
      }
      if (pivot_col >= n) {
        throw std::domain_error("Matrix::solve: system is inconsistent (no solution)");
      }
      ++pivot_rows_found;
      for (std::size_t c = 0; c < k; ++c) {
        result.rows_[pivot_col][c] = augmented[r][n + c];
      }
    }
    if (pivot_rows_found != n) {
      throw std::domain_error("Matrix::solve: coefficient matrix is singular (no unique solution)");
    }
    return result;
  }

private:
  void require_same_shape(const Matrix& other, const char* caller) const {
    if (num_rows() != other.num_rows() || num_cols() != other.num_cols()) {
      throw std::invalid_argument(std::string("Matrix::") + caller + ": shape mismatch");
    }
  }

  const R* ring_;
  std::vector<std::vector<Element>> rows_;
};

} // namespace tensor_core
