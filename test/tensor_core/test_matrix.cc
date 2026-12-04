#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <vector>

#include <algebra_core/rings.hh>
#include <numerica_core/rational.hh>
#include <poly_core/monomial.hh>
#include <poly_core/polynomial.hh>
#include <poly_core/rational_polynomial.hh>
#include <symbol_table/symbol.hh>
#include <tensor_core/matrix.hh>

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief M6-T3 tests for `tensor_core::Matrix<R>`: construction, arithmetic,
/// row reduction, rank, and `solve()` known-answer tests across all three
/// ring instantiations the roadmap calls for - `algebra_core::RationalField`,
/// `algebra_core::FiniteFieldRing<uint32_t>`, and
/// `poly_core::RationalPolynomialField` (the parametric-entry case) - plus
/// the singular/inconsistent-system error paths.
using algebra_core::FiniteFieldRing;
using algebra_core::RationalField;
using numerica_core::Rational;
using poly_core::Exponent;
using poly_core::Monomial;
using poly_core::RationalPoly;
using poly_core::RationalPolynomial;
using poly_core::RationalPolynomialField;
using tensor_core::Matrix;

namespace {
constexpr const char* kNs = "tensor_core_matrix_tests";

// Builds `value` (small, possibly negative) as a ring element via repeated
// add/sub from zero/one - works for any Ring without assuming a literal
// constructor, so the same helper serves every ring type tested below
// (mirrors test_generic_algorithms.cc's TEMPLATE_TEST_CASE construction
// style).
template <typename R> typename R::Element from_int(const R& ring, int value) {
  typename R::Element result = ring.zero();
  if (value >= 0) {
    for (int i = 0; i < value; ++i) {
      result = ring.add(result, ring.one());
    }
  } else {
    for (int i = 0; i < -value; ++i) {
      result = ring.sub(result, ring.one());
    }
  }
  return result;
}
} // namespace

TEST_CASE("Matrix: construction, shape, element access, identity", "[tensor_core][matrix]") {
  const RationalField field;
  Matrix<RationalField> zero(field, 2, 3);
  REQUIRE(zero.num_rows() == 2);
  REQUIRE(zero.num_cols() == 3);
  REQUIRE(zero(0, 0) == field.zero());
  REQUIRE(zero(1, 2) == field.zero());

  Matrix<RationalField> identity = Matrix<RationalField>::identity(field, 3);
  REQUIRE(identity(0, 0) == field.one());
  REQUIRE(identity(1, 1) == field.one());
  REQUIRE(identity(0, 1) == field.zero());
  REQUIRE(identity(2, 1) == field.zero());

  REQUIRE_THROWS_AS((Matrix<RationalField>(field, {{Rational(1), Rational(2)}, {Rational(3)}})),
                    std::invalid_argument);
}

TEST_CASE("Matrix: operator+/- and operator* match hand-computed results",
          "[tensor_core][matrix]") {
  const RationalField field;
  Matrix<RationalField> a(field, {{Rational(1), Rational(2)}, {Rational(3), Rational(4)}});
  Matrix<RationalField> b(field, {{Rational(5), Rational(6)}, {Rational(7), Rational(8)}});

  Matrix<RationalField> sum(field, {{Rational(6), Rational(8)}, {Rational(10), Rational(12)}});
  REQUIRE((a + b) == sum);

  Matrix<RationalField> difference(field,
                                   {{Rational(-4), Rational(-4)}, {Rational(-4), Rational(-4)}});
  REQUIRE((a - b) == difference);

  // [1 2] [5 6]   [1*5+2*7  1*6+2*8]   [19 22]
  // [3 4] [7 8] = [3*5+4*7  3*6+4*8] = [43 50]
  Matrix<RationalField> product(field,
                                {{Rational(19), Rational(22)}, {Rational(43), Rational(50)}});
  REQUIRE((a * b) == product);

  Matrix<RationalField> wrong_shape(field, 3, 3);
  REQUIRE_THROWS_AS(a + wrong_shape, std::invalid_argument);
  REQUIRE_THROWS_AS(a * wrong_shape, std::invalid_argument);
}

TEST_CASE("Matrix::row_reduce produces the expected RREF over RationalField",
          "[tensor_core][matrix]") {
  const RationalField field;
  // Same system as algebra_core's row_reduce test, via the Matrix API.
  Matrix<RationalField> m(
      field, {{Rational(1), Rational(1), Rational(3)}, {Rational(2), Rational(-1), Rational(0)}});
  m.row_reduce();
  REQUIRE(m(0, 2) == Rational(1));
  REQUIRE(m(1, 2) == Rational(2));
}

TEST_CASE("Matrix::rank distinguishes full-rank from rank-deficient matrices",
          "[tensor_core][matrix]") {
  const RationalField field;
  Matrix<RationalField> full_rank(field, {{Rational(1), Rational(0)}, {Rational(0), Rational(1)}});
  REQUIRE(full_rank.rank() == 2);

  // Row 2 is twice row 1: rank 1, not 2.
  Matrix<RationalField> deficient(field, {{Rational(1), Rational(2)}, {Rational(2), Rational(4)}});
  REQUIRE(deficient.rank() == 1);
}

TEMPLATE_TEST_CASE("Matrix::solve recovers a known 2x2 linear system, generic over the field type",
                   "[tensor_core][matrix]",
                   RationalField,
                   FiniteFieldRing<std::uint32_t>) {
  TestType field = [] {
    if constexpr (std::is_same_v<TestType, RationalField>) {
      return RationalField();
    } else {
      return FiniteFieldRing<std::uint32_t>(101);
    }
  }();

  // x + y = 3
  // 2x - y = 0  =>  x = 1, y = 2
  Matrix<TestType> a(
      field, {{from_int(field, 1), from_int(field, 1)}, {from_int(field, 2), from_int(field, -1)}});
  Matrix<TestType> b(field, {{from_int(field, 3)}, {from_int(field, 0)}});

  Matrix<TestType> x = a.solve(b);
  REQUIRE(x(0, 0) == from_int(field, 1));
  REQUIRE(x(1, 0) == from_int(field, 2));
  REQUIRE((a * x) == b);
}

TEST_CASE("Matrix::solve recovers a known 2x2 linear system over RationalPolynomialField "
          "(parametric/symbolic entries)",
          "[tensor_core][matrix]") {
  const RationalField qfield;
  symbol_table::Symbol t = symbol_table::get_symbol(kNs, "t1");
  std::vector<symbol_table::Symbol> vars{t};
  const RationalPolynomialField field(qfield, vars);

  RationalPoly t_poly = RationalPoly::from_term(qfield, vars, Monomial({Exponent(1)}), Rational(1));
  RationalPolynomial t_elem = RationalPolynomial::from_polynomial(qfield, t_poly);

  // x1 + t*x2 = 1+t
  // t*x1 + x2 = 1+t  =>  x1 = x2 = 1, for any t (determinant 1-t^2 is a
  // nonzero polynomial, so it's invertible as a rational function even
  // though it vanishes at t = +-1 - exactly the "solve with a free
  // parameter t" use case this field type exists for).
  RationalPolynomial one_plus_t = field.add(field.one(), t_elem);
  Matrix<RationalPolynomialField> a(field, {{field.one(), t_elem}, {t_elem, field.one()}});
  Matrix<RationalPolynomialField> b(field, {{one_plus_t}, {one_plus_t}});

  Matrix<RationalPolynomialField> x = a.solve(b);
  REQUIRE(x(0, 0) == field.one());
  REQUIRE(x(1, 0) == field.one());
  REQUIRE((a * x) == b);
}

TEST_CASE("Matrix::solve reports errors rather than silently misbehaving",
          "[tensor_core][matrix]") {
  const RationalField field;

  SECTION("non-square coefficient matrix") {
    Matrix<RationalField> a(field, 2, 3);
    Matrix<RationalField> b(field, 2, 1);
    REQUIRE_THROWS_AS(a.solve(b), std::invalid_argument);
  }

  SECTION("rhs row count mismatch") {
    Matrix<RationalField> a(field, 2, 2);
    Matrix<RationalField> b(field, 3, 1);
    REQUIRE_THROWS_AS(a.solve(b), std::invalid_argument);
  }

  SECTION("singular but consistent system: infinitely many solutions") {
    Matrix<RationalField> a(field, {{Rational(1), Rational(2)}, {Rational(2), Rational(4)}});
    Matrix<RationalField> b(field, {{Rational(2)}, {Rational(4)}});
    REQUIRE_THROWS_AS(a.solve(b), std::domain_error);
  }

  SECTION("inconsistent system: no solution") {
    Matrix<RationalField> a(field, {{Rational(1), Rational(1)}, {Rational(2), Rational(2)}});
    Matrix<RationalField> b(field, {{Rational(2)}, {Rational(5)}});
    REQUIRE_THROWS_AS(a.solve(b), std::domain_error);
  }
}
