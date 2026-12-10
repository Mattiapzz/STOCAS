#include <array>
#include <cmath>

#include <atom_core/atom.hh>
#include <atom_core/normalize.hh>
#include <atom_core/printer.hh>
#include <calculus_core/derivative.hh>
#include <eval_core/interpreter.hh>
#include <numerica_core/rational.hh>
#include <symbol_table/symbol.hh>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief M10-T1: "derivative + simplify pipeline", one of the three
/// worked examples from the original design discussion the roadmap calls
/// for under test/integration/. `calculus_core::derivative()`'s own file
/// comment documents the pipeline directly: derivative results are built
/// unsimplified (product/power/chain rules leave `*1`/`+0` artifacts), and
/// the caller is expected to pass the result through `atom_core::
/// normalize()` for a canonical, simplified form.
///
/// Exercises atom_core (building the expression, printing, normalizing),
/// calculus_core (differentiation), and eval_core (numeric compilation/
/// evaluation) in one pipeline.
///
/// Rather than asserting an exact canonical-printer string (fragile - this
/// suite deliberately doesn't assume knowledge of print()'s exact
/// precedence/ordering choices, consistent with every other test in this
/// repo that avoids string-matching composite expressions), correctness is
/// checked the same way M6-T4's parametric solve test checks its own
/// result: numerically, against an independently hand-computed answer, at
/// several sample points - for both the raw and the simplified derivative,
/// proving normalize() didn't change the function it represents.
using atom_core::Atom;
using atom_core::AtomStore;
using calculus_core::derivative;
using calculus_core::sin_symbol;
using numerica_core::Rational;

TEST_CASE("integration: derivative + simplify pipeline preserves the derivative's value",
          "[integration][whole_stack]") {
  AtomStore store;
  symbol_table::Symbol x = symbol_table::get_symbol("integration_tests", "deriv_simplify_x");

  // f(x) = x^3 * sin(x); f'(x) = 3*x^2*sin(x) + x^3*cos(x) (product rule).
  Atom f =
      store.mul(std::array<Atom, 2>{store.pow(store.var(x), store.num(Rational(3))),
                                    store.fun(sin_symbol(), std::array<Atom, 1>{store.var(x)})});

  Atom raw_derivative = derivative(store, f.view(), x);
  Atom simplified = atom_core::normalize(store, raw_derivative.view());

  // normalize() must have actually done something to this input (it
  // deliberately contains *1/+0 artifacts per derivative()'s documented
  // contract) - without assuming any particular canonical string.
  REQUIRE(atom_core::print(raw_derivative.view()) != atom_core::print(simplified.view()));

  eval_core::Program raw_program = eval_core::compile(raw_derivative.view(), {x});
  eval_core::Program simplified_program = eval_core::compile(simplified.view(), {x});

  for (const double sample : {0.3, 1.0, 2.0, -1.5}) {
    const double expected =
        3.0 * sample * sample * std::sin(sample) + sample * sample * sample * std::cos(sample);
    const double raw_value = eval_core::evaluate(raw_program, std::array<double, 1>{sample});
    const double simplified_value =
        eval_core::evaluate(simplified_program, std::array<double, 1>{sample});

    REQUIRE(raw_value == Catch::Approx(expected));
    REQUIRE(simplified_value == Catch::Approx(expected));
  }
}
