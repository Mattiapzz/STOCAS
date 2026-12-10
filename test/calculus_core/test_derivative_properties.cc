#include <array>
#include <cmath>
#include <random>
#include <vector>

#include <atom_core/atom.hh>
#include <calculus_core/derivative.hh>
#include <eval_core/interpreter.hh>
#include <symbol_table/symbol.hh>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief Randomized finite-difference cross-check for
/// `calculus_core::derivative()` - closes the testing gap the roadmap has
/// flagged since M6 ("derivative correctness ... against numerical
/// differentiation (finite-difference cross-check) for randomly generated
/// expressions" - pre-existing gap, never a gate blocker, but never
/// closed either). `test_derivative.cc` already covers hand-computed
/// tables per rule; this instead generates random expressions over
/// Add/Mul/Pow (small positive integer exponents only, to stay inside
/// `derivative()`'s and `eval_core`'s supported scope) and sin/cos/exp,
/// computes the symbolic derivative, and compares it against a central
/// finite-difference approximation of the original expression - an
/// independent numerical path, not just internal self-consistency (same
/// discipline as M6-T4's parametric-solve cross-check).
///
/// A fixed seed keeps this deterministic (no CI flakiness) while still
/// exercising inputs beyond the hand-picked cases in test_derivative.cc.
/// Trials that hit a genuinely numerically-degenerate evaluation (a
/// non-finite value, or a magnitude where finite-difference's own
/// rounding error dominates) are skipped and reported via WARN, not
/// silently dropped - every other trial is a real, failing-if-wrong
/// assertion, so an actual derivative() bug shows up as a test failure,
/// not a quietly-skipped trial (unlike poly_core's GCD property test,
/// where the *skip* condition is the known limitation under test - here
/// skipping is purely about "this evaluation attempt is numerically
/// meaningless", not about tolerating wrong answers).
using atom_core::Atom;
using atom_core::AtomStore;
using calculus_core::cos_symbol;
using calculus_core::derivative;
using calculus_core::exp_symbol;
using calculus_core::sin_symbol;

namespace {
constexpr const char* kNs = "calculus_core_derivative_property_tests";

/// @brief Builds a random expression in @p x over {Num, Var, Add, Mul,
/// Pow(small positive int exponent), sin/cos/exp} - every op
/// `derivative()` and `eval_core::compile()` fully support, so no
/// unsupported-function/negative-exponent edge case is ever generated.
Atom random_expr(AtomStore& store, symbol_table::Symbol x, std::mt19937_64& rng, int depth) {
  std::uniform_int_distribution<int> kind_dist(0, depth <= 0 ? 1 : 5);
  switch (kind_dist(rng)) {
    case 0:
      return store.var(x);
    case 1: {
      std::uniform_int_distribution<int> coeff_dist(-5, 5);
      int coeff = coeff_dist(rng);
      if (coeff == 0) {
        coeff = 1;
      }
      return store.num(numerica_core::Rational(coeff));
    }
    case 2:
      return store.add(std::array<Atom, 2>{random_expr(store, x, rng, depth - 1),
                                           random_expr(store, x, rng, depth - 1)});
    case 3:
      return store.mul(std::array<Atom, 2>{random_expr(store, x, rng, depth - 1),
                                           random_expr(store, x, rng, depth - 1)});
    case 4: {
      std::uniform_int_distribution<int> exponent_dist(1, 3);
      return store.pow(random_expr(store, x, rng, depth - 1),
                       store.num(numerica_core::Rational(exponent_dist(rng))));
    }
    default: {
      std::uniform_int_distribution<int> fn_dist(0, 2);
      const int fn_choice = fn_dist(rng);
      const symbol_table::Symbol head =
          fn_choice == 0 ? sin_symbol() : (fn_choice == 1 ? cos_symbol() : exp_symbol());
      return store.fun(head, std::array<Atom, 1>{random_expr(store, x, rng, depth - 1)});
    }
  }
}
} // namespace

TEST_CASE("property: derivative() matches a central finite-difference approximation",
          "[calculus_core][derivative_property]") {
  AtomStore store;
  symbol_table::Symbol x = symbol_table::get_symbol(kNs, "x");
  std::mt19937_64 rng(2026);
  std::uniform_real_distribution<double> point_dist(-1.0, 1.0);

  constexpr double kStep = 1e-4;
  constexpr int kTrials = 50;
  int checked = 0;
  int skipped = 0;

  for (int trial = 0; trial < kTrials; ++trial) {
    Atom expr = random_expr(store, x, rng, 3);
    Atom deriv = derivative(store, expr.view(), x);

    eval_core::Program f_program = eval_core::compile(expr.view(), {x});
    eval_core::Program fprime_program = eval_core::compile(deriv.view(), {x});

    const double x0 = point_dist(rng);
    const double f_plus = eval_core::evaluate(f_program, std::array<double, 1>{x0 + kStep});
    const double f_minus = eval_core::evaluate(f_program, std::array<double, 1>{x0 - kStep});
    const double analytic = eval_core::evaluate(fprime_program, std::array<double, 1>{x0});

    if (!std::isfinite(f_plus) || !std::isfinite(f_minus) || !std::isfinite(analytic)) {
      WARN("trial " << trial << " skipped: non-finite evaluation (likely nested exp() overflow)");
      ++skipped;
      continue;
    }

    const double central_diff = (f_plus - f_minus) / (2.0 * kStep);
    const double scale = std::max({1.0, std::abs(analytic), std::abs(central_diff)});
    if (scale > 1e6) {
      WARN("trial " << trial << " skipped: magnitude " << scale
                    << " too large for finite-difference rounding error to stay negligible");
      ++skipped;
      continue;
    }

    CHECK(analytic == Catch::Approx(central_diff).epsilon(1e-2).margin(1e-2 * scale));
    ++checked;
  }

  INFO("checked=" << checked << " skipped=" << skipped << " out of " << kTrials << " trials");
  REQUIRE(checked >= kTrials / 2);
}
