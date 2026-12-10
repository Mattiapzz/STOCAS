#include <array>
#include <cmath>

#include <atom_core/atom.hh>
#include <calculus_core/derivative.hh>
#include <calculus_core/series.hh>
#include <eval_core/interpreter.hh>
#include <numerica_core/float_types.hh>
#include <numerica_core/rational.hh>
#include <symbol_table/symbol.hh>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief M10-T1: "series expansion of the pendulum torque example", one of
/// the three worked examples from the original design discussion the
/// roadmap calls for under test/integration/.
///
/// The simple pendulum's restoring torque (unit mgL) is `tau(theta) =
/// -sin(theta)`; its small-angle Taylor expansion around `theta = 0` is
/// the textbook `-theta + theta^3/6 - theta^5/120 + ...`. This test spans
/// atom_core (building the expression), calculus_core's series expansion
/// (`taylor_series`) AND its symbolic differentiation (`derivative`), and
/// eval_core's numeric compilation/evaluation, cross-checking that the
/// series' linear coefficient agrees with the symbolic derivative
/// evaluated numerically at the expansion point (Taylor's theorem:
/// coefficient(1) == f'(expansion point)) - the same "don't just check one
/// path, check it against an independently-computed path" discipline as
/// M6-T4's parametric solve test.
using atom_core::Atom;
using atom_core::AtomStore;
using calculus_core::derivative;
using calculus_core::Series;
using calculus_core::sin_symbol;
using calculus_core::taylor_series;
using numerica_core::F64;
using numerica_core::Rational;

TEST_CASE("integration: pendulum torque Taylor series matches its own symbolic derivative",
          "[integration][whole_stack][pendulum]") {
  AtomStore store;
  symbol_table::Symbol theta = symbol_table::get_symbol("integration_tests", "pendulum_theta");

  // tau(theta) = -sin(theta), the unit-mgL restoring torque.
  Atom torque = store.mul(std::array<Atom, 2>{
      store.num(Rational(-1)), store.fun(sin_symbol(), std::array<Atom, 1>{store.var(theta)})});

  const Series<F64, 5> series = taylor_series<F64, 5>(torque.view(), theta, F64(0.0));
  REQUIRE(series.coefficient(0).to_double() == Catch::Approx(0.0).margin(1e-12));
  REQUIRE(series.coefficient(1).to_double() == Catch::Approx(-1.0));
  REQUIRE(series.coefficient(2).to_double() == Catch::Approx(0.0).margin(1e-12));
  REQUIRE(series.coefficient(3).to_double() == Catch::Approx(1.0 / 6.0));
  REQUIRE(series.coefficient(4).to_double() == Catch::Approx(0.0).margin(1e-12));
  REQUIRE(series.coefficient(5).to_double() == Catch::Approx(-1.0 / 120.0));

  // Whole-stack cross-check: the series' linear coefficient must equal
  // tau'(0), computed via an entirely independent path - symbolic
  // differentiation (calculus_core::derivative), compiled and evaluated
  // numerically (eval_core) rather than read off the same series object.
  Atom d_torque = derivative(store, torque.view(), theta);
  eval_core::Program program = eval_core::compile(d_torque.view(), {theta});
  const double derivative_at_zero = eval_core::evaluate(program, std::array<double, 1>{0.0});
  REQUIRE(derivative_at_zero == Catch::Approx(-std::cos(0.0)));
  REQUIRE(derivative_at_zero == Catch::Approx(series.coefficient(1).to_double()));
}
