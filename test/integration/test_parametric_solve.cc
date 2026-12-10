#include <vector>

#include <algebra_core/rings.hh>
#include <numerica_core/rational.hh>
#include <poly_core/monomial.hh>
#include <poly_core/polynomial.hh>
#include <poly_core/rational_polynomial.hh>
#include <symbol_table/symbol.hh>
#include <tensor_core/matrix.hh>

#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief M10-T1: "parametric linear system solve", one of the three
/// worked examples from the original design discussion the roadmap calls
/// for under test/integration/. This is the same linearized-pendulum
/// implicit-Euler scenario as M6-T4's `test_solve_parametric_pendulum`
/// (test/tensor_core/test_solve_parametric.cc,
/// kept there permanently per M6-GATE's exit criteria as that module's own
/// whole-stack regression test) with different initial conditions, so this
/// file is a genuine independent instance of the worked example - not a
/// byte-for-byte copy - living under the milestone-10-mandated
/// test/integration/ path alongside the other two worked examples.
///
/// Exercises numerica_core (Rational) -> algebra_core (RationalField,
/// Field concept) -> poly_core (MultivariatePolynomial, RationalPolynomial,
/// RationalPolynomialField) -> tensor_core (Matrix::solve) in one shot.
using algebra_core::RationalField;
using numerica_core::Rational;
using poly_core::Exponent;
using poly_core::Monomial;
using poly_core::RationalPoly;
using poly_core::RationalPolynomial;
using poly_core::RationalPolynomialField;
using tensor_core::Matrix;

TEST_CASE("integration: parametric linear system solve (linearized-pendulum implicit-Euler step)",
          "[integration][whole_stack][pendulum]") {
  const RationalField qfield;
  symbol_table::Symbol t = symbol_table::get_symbol("integration_tests", "parametric_timestep");
  std::vector<symbol_table::Symbol> vars{t};
  const RationalPolynomialField field(qfield, vars);

  RationalPoly t_poly = RationalPoly::from_term(qfield, vars, Monomial({Exponent(1)}), Rational(1));
  RationalPolynomial t_elem = RationalPolynomial::from_polynomial(qfield, t_poly);
  RationalPolynomial neg_t = -t_elem;

  // theta_n = 1 (starting displaced), omega_n = 0 (released from rest) -
  // a different, still hand-verifiable instance of M6-T4's scenario.
  RationalPolynomial theta_n = field.one();
  RationalPolynomial omega_n = field.zero();

  Matrix<RationalPolynomialField> a(field, {{field.one(), neg_t}, {t_elem, field.one()}});
  Matrix<RationalPolynomialField> rhs(field, {{theta_n}, {omega_n}});

  Matrix<RationalPolynomialField> solution = a.solve(rhs);

  // Hand-derived closed form: from t*theta + omega = 0, omega = -t*theta;
  // substituting into theta - t*omega = 1 gives theta*(1+t^2) = 1, so
  // theta_{n+1} = 1/(1+t^2), omega_{n+1} = -t/(1+t^2).
  RationalPolynomial one_plus_t_sq = field.add(field.one(), field.mul(t_elem, t_elem));
  RationalPolynomial expected_theta = field.one() / one_plus_t_sq;
  RationalPolynomial expected_omega = neg_t / one_plus_t_sq;

  REQUIRE(solution(0, 0) == expected_theta);
  REQUIRE(solution(1, 0) == expected_omega);

  // Independently: the solution actually satisfies A(t) * x == rhs, not
  // just agreement with a hand-derived formula that could share the same
  // mistake (same discipline as M6-T4's original).
  REQUIRE((a * solution) == rhs);
}
