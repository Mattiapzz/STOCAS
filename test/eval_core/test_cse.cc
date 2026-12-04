#include <array>

#include <atom_core/atom.hh>
#include <atom_core/parser.hh>
#include <eval_core/cse.hh>
#include <eval_core/interpreter.hh>
#include <symbol_table/symbol.hh>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief M8-T2 tests for eval_core::compile_with_cse: instruction-count
/// reduction on a known-redundant expression (exploiting atom_core's
/// hash-consing - building the same subexpression twice already yields the
/// same arena node) and semantic equivalence against plain compile().
using atom_core::Atom;
using atom_core::AtomStore;
using eval_core::compile;
using eval_core::compile_with_cse;
using eval_core::evaluate;
using eval_core::Program;
using symbol_table::Symbol;

namespace {
constexpr const char* kNs = "eval_core_cse_tests";
}

TEST_CASE("compile_with_cse reduces instruction count on a redundant expression",
          "[eval_core][cse]") {
  AtomStore store;
  Symbol x = symbol_table::get_symbol(kNs, "x");
  // (x+1)*(x+1) + (x+1): the parser/normalizer builds "x+1" identically
  // each time it's written, so all three occurrences hash-cons to the same
  // arena node - exactly the case CSE should collapse to one computation.
  Atom expr = atom_core::parse("(x+1)*(x+1) + (x+1)", store, kNs);

  Program plain = compile(expr, {x});
  Program cse = compile_with_cse(expr, {x});

  REQUIRE(cse.instructions().size() < plain.instructions().size());
  REQUIRE(cse.num_slots() >= 1);

  for (double value : {-3.0, 0.0, 1.0, 2.5}) {
    REQUIRE(evaluate(plain, std::array{value}) == Catch::Approx(evaluate(cse, std::array{value})));
  }
}

TEST_CASE("compile_with_cse matches compile() when nothing recurs", "[eval_core][cse]") {
  AtomStore store;
  Symbol x = symbol_table::get_symbol(kNs, "x2");
  Symbol y = symbol_table::get_symbol(kNs, "y2");
  Atom expr = atom_core::parse("x2^2 + y2*3 - 1", store, kNs);

  Program plain = compile(expr, {x, y});
  Program cse = compile_with_cse(expr, {x, y});

  REQUIRE(cse.num_slots() == 0);
  REQUIRE(cse.instructions().size() == plain.instructions().size());

  REQUIRE(evaluate(plain, std::array{2.0, 3.0}) ==
          Catch::Approx(evaluate(cse, std::array{2.0, 3.0})));
}

TEST_CASE("compile_with_cse handles deeply nested shared subexpressions", "[eval_core][cse]") {
  AtomStore store;
  // Parsed under "calculus_core" (not kNs) so "sin" resolves to the
  // builtin eval_core pre-registers under that namespace (see
  // interpreter.hh's file comment) - same convention as
  // test_interpreter.cc's sin/cos/exp/ln test.
  Symbol x = symbol_table::get_symbol("calculus_core", "x3");
  // sin(x3+1) appears twice; (x3+1) itself appears a third time bare -
  // both levels of sharing should be collapsed.
  Atom expr = atom_core::parse("sin(x3+1)*sin(x3+1) + (x3+1)", store, "calculus_core");

  Program plain = compile(expr, {x});
  Program cse = compile_with_cse(expr, {x});

  REQUIRE(cse.instructions().size() < plain.instructions().size());
  REQUIRE(cse.num_slots() >= 2); // (x3+1) and sin(x3+1) both recur

  for (double value : {-1.0, 0.5, 4.0}) {
    REQUIRE(evaluate(plain, std::array{value}) == Catch::Approx(evaluate(cse, std::array{value})));
  }
}
