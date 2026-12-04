#include <array>
#include <span>
#include <stdexcept>
#include <vector>

#include <atom_core/atom.hh>
#include <atom_core/parser.hh>
#include <calculus_core/derivative.hh>
#include <eval_core/interpreter.hh>
#include <symbol_table/symbol.hh>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief M8-T1 tests for eval_core's interpreted evaluator: known-value
/// evaluation of hand-built (via atom_core::parse(), for readability)
/// expressions, the sin/cos/exp/ln builtin alignment with calculus_core's
/// symbol namespace, and compile()/evaluate()'s error paths.
using atom_core::Atom;
using atom_core::AtomStore;
using eval_core::compile;
using eval_core::evaluate;
using eval_core::Program;
using eval_core::register_builtin_function;
using symbol_table::Symbol;

namespace {
constexpr const char* kNs = "eval_core_tests";
}

TEST_CASE("eval_core::compile/evaluate: polynomial known-value", "[eval_core][interpreter]") {
  AtomStore store;
  Symbol x = symbol_table::get_symbol(kNs, "x");
  Atom expr = atom_core::parse("x^2 + 2*x + 1", store, kNs);

  Program program = compile(expr, {x});
  // (3)^2 + 2*3 + 1 == 16
  REQUIRE(evaluate(program, std::array{3.0}) == Catch::Approx(16.0));
  REQUIRE(evaluate(program, std::array{0.0}) == Catch::Approx(1.0));
  REQUIRE(evaluate(program, std::array{-1.0}) == Catch::Approx(0.0));
}

TEST_CASE("eval_core::compile/evaluate: multivariate known-value", "[eval_core][interpreter]") {
  AtomStore store;
  Symbol x = symbol_table::get_symbol(kNs, "x2");
  Symbol y = symbol_table::get_symbol(kNs, "y2");
  Atom expr = atom_core::parse("x2*y2 + y2", store, kNs);

  Program program = compile(expr, {x, y});
  // 2*3 + 3 == 9
  REQUIRE(evaluate(program, std::array{2.0, 3.0}) == Catch::Approx(9.0));
}

TEST_CASE("eval_core::compile/evaluate: Pow handles zero/negative integer exponents exactly",
          "[eval_core][interpreter]") {
  AtomStore store;
  Symbol x = symbol_table::get_symbol(kNs, "x3");

  Program zero_power = compile(atom_core::parse("x3^0", store, kNs), {x});
  REQUIRE(evaluate(zero_power, std::array{5.0}) == Catch::Approx(1.0));

  Program negative_power = compile(atom_core::parse("x3^-1", store, kNs), {x});
  REQUIRE(evaluate(negative_power, std::array{4.0}) == Catch::Approx(0.25));
}

TEST_CASE("eval_core: sin/cos/exp/ln builtins match calculus_core's symbol namespace",
          "[eval_core][interpreter]") {
  AtomStore store;
  // Parsing under the "calculus_core" namespace (not kNs) so the parsed
  // function heads resolve to exactly the same Symbols
  // calculus_core::sin_symbol() etc. return - the alignment-by-namespace
  // eval_core's builtins rely on, confirmed directly here.
  Symbol x = symbol_table::get_symbol("calculus_core", "x");
  REQUIRE(symbol_table::get_symbol("calculus_core", "sin") == calculus_core::sin_symbol());

  Program sin_program = compile(atom_core::parse("sin(x)", store, "calculus_core"), {x});
  REQUIRE(evaluate(sin_program, std::array{0.0}) == Catch::Approx(0.0));

  Program cos_program = compile(atom_core::parse("cos(x)", store, "calculus_core"), {x});
  REQUIRE(evaluate(cos_program, std::array{0.0}) == Catch::Approx(1.0));

  Program exp_program = compile(atom_core::parse("exp(x)", store, "calculus_core"), {x});
  REQUIRE(evaluate(exp_program, std::array{0.0}) == Catch::Approx(1.0));

  Program ln_program = compile(atom_core::parse("ln(x)", store, "calculus_core"), {x});
  REQUIRE(evaluate(ln_program, std::array{1.0}) == Catch::Approx(0.0));
}

TEST_CASE("eval_core: a user-registered builtin is usable from compile()",
          "[eval_core][interpreter]") {
  AtomStore store;
  Symbol square_head = symbol_table::get_symbol(kNs, "my_square");
  register_builtin_function(square_head, [](double value) { return value * value; });

  Symbol x = symbol_table::get_symbol(kNs, "x4");
  Atom arg = store.var(x);
  Atom expr = store.fun(square_head, std::array{arg});

  Program program = compile(expr, {x});
  REQUIRE(evaluate(program, std::array{3.0}) == Catch::Approx(9.0));
}

TEST_CASE("eval_core::compile reports errors rather than silently misbehaving",
          "[eval_core][interpreter]") {
  AtomStore store;

  SECTION("unbound variable") {
    Symbol unused = symbol_table::get_symbol(kNs, "unused5");
    Atom expr = atom_core::parse("x5 + 1", store, kNs);
    REQUIRE_THROWS_AS(compile(expr, {unused}), std::invalid_argument);
  }

  SECTION("non-unary function call") {
    Atom expr = atom_core::parse("f5(x5, x5)", store, kNs);
    Symbol x = symbol_table::get_symbol(kNs, "x5");
    REQUIRE_THROWS_AS(compile(expr, {x}), std::invalid_argument);
  }

  SECTION("unregistered unary function") {
    Atom expr = atom_core::parse("g5(x5)", store, kNs);
    Symbol x = symbol_table::get_symbol(kNs, "x5");
    REQUIRE_THROWS_AS(compile(expr, {x}), std::invalid_argument);
  }
}

TEST_CASE("eval_core::evaluate rejects a mismatched input count", "[eval_core][interpreter]") {
  AtomStore store;
  Symbol x = symbol_table::get_symbol(kNs, "x6");
  Program program = compile(atom_core::parse("x6 + 1", store, kNs), {x});
  REQUIRE_THROWS_AS(evaluate(program, std::array<double, 2>{1.0, 2.0}), std::invalid_argument);
  REQUIRE_THROWS_AS(evaluate(program, std::span<const double>{}), std::invalid_argument);
}
