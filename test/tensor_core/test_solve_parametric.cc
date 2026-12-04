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
/// @brief M6-T4's flagship whole-stack integration test: a parametric
/// (symbolic-entry) linear system solve, exercising
/// `numerica_core` (`Rational`) -> `algebra_core` (`RationalField`,
/// `Field` concept) -> `poly_core` (`MultivariatePolynomial`,
/// `RationalPolynomial`, `RationalPolynomialField`) ->
/// `tensor_core` (`Matrix::solve`) in one shot. Per the roadmap, this test
/// is kept permanently in the suite as a whole-stack smoke test - do not
/// delete or weaken it in later milestones, and it carries no
/// hidden/benchmark tag so it always runs, not just opt-in.
///
/// The scenario: a linearized pendulum step, discretized with a single
/// implicit-Euler timestep of symbolic length `t` (the "parametric-t"
/// example from the original design discussion):
///
///   theta_{n+1} - t * omega_{n+1} = theta_n
///   t * theta_{n+1} + omega_{n+1} = omega_n
///
/// i.e. `A(t) * [theta_{n+1}, omega_{n+1}]^T = [theta_n, omega_n]^T` with
///   A(t) = [[1, -t], [t, 1]]
/// Solved once, symbolically, for a free parameter `t` rather than for one
/// numeric timestep at a time - `det(A(t)) = 1 + t^2` never vanishes for
/// any real `t`, so the system is well-posed for every timestep, which is
/// exactly the point of solving it this way instead of re-solving
/// numerically per step.
using algebra_core::RationalField;
using numerica_core::Rational;
using poly_core::Exponent;
using poly_core::Monomial;
using poly_core::RationalPoly;
using poly_core::RationalPolynomial;
using poly_core::RationalPolynomialField;
using tensor_core::Matrix;

TEST_CASE("test_solve_parametric_pendulum: whole-stack parametric linear system solve",
          "[integration][tensor_core][pendulum]") {
  const RationalField qfield;
  symbol_table::Symbol t = symbol_table::get_symbol("tensor_core_integration_tests", "timestep");
  std::vector<symbol_table::Symbol> vars{t};
  const RationalPolynomialField field(qfield, vars);

  RationalPoly t_poly = RationalPoly::from_term(qfield, vars, Monomial({Exponent(1)}), Rational(1));
  RationalPolynomial t_elem = RationalPolynomial::from_polynomial(qfield, t_poly);
  RationalPolynomial neg_t = -t_elem;

  // theta_n = 0 (starting at the bottom), omega_n = 1 (unit angular velocity
  // kick) - arbitrary but fixed hand-verifiable initial state.
  RationalPolynomial theta_n = field.zero();
  RationalPolynomial omega_n = field.one();

  Matrix<RationalPolynomialField> a(field, {{field.one(), neg_t}, {t_elem, field.one()}});
  Matrix<RationalPolynomialField> rhs(field, {{theta_n}, {omega_n}});

  Matrix<RationalPolynomialField> solution = a.solve(rhs);

  // Hand-derived closed form: theta_{n+1} = t/(1+t^2), omega_{n+1} = 1/(1+t^2).
  RationalPolynomial one_plus_t_sq = field.add(field.one(), field.mul(t_elem, t_elem));
  RationalPolynomial expected_theta = t_elem / one_plus_t_sq;
  RationalPolynomial expected_omega = field.one() / one_plus_t_sq;

  REQUIRE(solution(0, 0) == expected_theta);
  REQUIRE(solution(1, 0) == expected_omega);

  // And independently: the solution actually satisfies A(t) * x == rhs,
  // the real content of "solve" - not just agreement with a hand-derived
  // formula that could share the same mistake.
  REQUIRE((a * solution) == rhs);
}
