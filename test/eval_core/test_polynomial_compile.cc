#include <array>
#include <vector>

#include <algebra_core/rings.hh>
#include <eval_core/polynomial_compile.hh>
#include <numerica_core/rational.hh>
#include <poly_core/monomial.hh>
#include <poly_core/polynomial.hh>
#include <symbol_table/symbol.hh>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief M8-T1 follow-up: compiling a `poly_core::MultivariatePolynomial`
/// directly into an `eval_core::Program`, closing the gap
/// `interpreter.hh`'s file comment documents as deferred.
using algebra_core::RationalField;
using numerica_core::Rational;
using poly_core::Exponent;
using poly_core::Monomial;
using poly_core::MultivariatePolynomial;

TEST_CASE("eval_core::compile(MultivariatePolynomial): matches a hand-computed value",
          "[eval_core][polynomial_compile]") {
  RationalField field;
  symbol_table::Symbol x = symbol_table::get_symbol("eval_core_polynomial_compile_tests", "x");
  symbol_table::Symbol y = symbol_table::get_symbol("eval_core_polynomial_compile_tests", "y");
  std::vector<symbol_table::Symbol> vars{x, y};

  // p(x, y) = 3*x^2*y + 2*y - 5
  MultivariatePolynomial<RationalField> poly =
      MultivariatePolynomial<RationalField>::from_term(
          field, vars, Monomial({Exponent(2), Exponent(1)}), Rational(3)) +
      MultivariatePolynomial<RationalField>::from_term(
          field, vars, Monomial({Exponent(0), Exponent(1)}), Rational(2)) +
      MultivariatePolynomial<RationalField>::from_term(
          field, vars, Monomial({Exponent(0), Exponent(0)}), Rational(-5));

  eval_core::Program program = eval_core::compile(poly, vars);

  // p(2, 3) = 3*4*3 + 2*3 - 5 = 36 + 6 - 5 = 37.
  const double result = eval_core::evaluate(program, std::array<double, 2>{2.0, 3.0});
  REQUIRE(result == Catch::Approx(37.0));

  // p(-1, 4) = 3*1*4 + 2*4 - 5 = 12 + 8 - 5 = 15.
  const double result2 = eval_core::evaluate(program, std::array<double, 2>{-1.0, 4.0});
  REQUIRE(result2 == Catch::Approx(15.0));
}

TEST_CASE("eval_core::compile(MultivariatePolynomial): the zero polynomial evaluates to 0",
          "[eval_core][polynomial_compile]") {
  RationalField field;
  symbol_table::Symbol x = symbol_table::get_symbol("eval_core_polynomial_compile_tests", "x_zero");
  std::vector<symbol_table::Symbol> vars{x};
  MultivariatePolynomial<RationalField> zero(field, vars);

  eval_core::Program program = eval_core::compile(zero, vars);
  REQUIRE(eval_core::evaluate(program, std::array<double, 1>{7.0}) == Catch::Approx(0.0));
}
