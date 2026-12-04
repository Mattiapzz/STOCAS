#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <atom_core/atom.hh>
#include <eval_core/codegen.hh>
#include <eval_core/cse.hh>
#include <eval_core/interpreter.hh>
#include <numerica_core/rational.hh>
#include <symbol_table/symbol.hh>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief M8-T3 tests for eval_core's generated-C++ backend: a
/// differential test (interpreted_eval(e, inputs) == generated_cpp_eval(e,
/// inputs) within float tolerance) over a random-expression corpus,
/// generated-source size sanity on a large CSE'd expression, and a
/// deliberate unsupported-builtin rejection.
using atom_core::Atom;
using atom_core::AtomStore;
using eval_core::compile;
using eval_core::compile_to_native;
using eval_core::compile_with_cse;
using eval_core::evaluate;
using eval_core::generate_cpp_source;
using eval_core::GeneratedEvaluator;
using eval_core::Program;
using numerica_core::Rational;
using symbol_table::Symbol;

namespace {
constexpr const char* kNs = "eval_core_codegen_tests";

class ByteCursor {
public:
  ByteCursor(const std::uint8_t* data, std::size_t size) : data_(data), size_(size) {}

  std::uint8_t next() {
    if (pos_ >= size_) {
      return 0;
    }
    return data_[pos_++];
  }

private:
  const std::uint8_t* data_;
  std::size_t size_;
  std::size_t pos_ = 0;
};

// Builds a random, well-formed expression using only operations the
// generated-C++ backend supports (Num/Var/Add/Mul/Pow and the three
// non-ln builtins - ln is excluded here since a random argument can go
// negative, which isn't a backend bug, just an undefined-for-both-paths
// input not worth chasing in this corpus).
Atom build_codegen_safe_atom(AtomStore& store, ByteCursor& cursor, int depth) {
  const std::uint8_t choice = cursor.next() % (depth <= 0 ? 3 : 6);
  switch (choice) {
    case 0:
      return store.num(Rational(static_cast<int>(cursor.next() % 9) + 1));
    case 1:
      return store.var(symbol_table::get_symbol("calculus_core", "x"));
    case 2:
      return store.var(symbol_table::get_symbol("calculus_core", "y"));
    default: {
      const int child_count = 1 + (cursor.next() % 2);
      std::vector<Atom> children;
      children.reserve(static_cast<std::size_t>(child_count));
      for (int i = 0; i < child_count; ++i) {
        children.push_back(build_codegen_safe_atom(store, cursor, depth - 1));
      }
      switch (cursor.next() % 5) {
        case 0:
          return store.add(children);
        case 1:
          return store.mul(children);
        case 2: {
          Atom exponent = store.num(Rational(static_cast<int>(cursor.next() % 3)));
          return store.pow(children[0], exponent);
        }
        case 3:
          return store.fun(symbol_table::get_symbol("calculus_core", "sin"),
                           std::vector<Atom>{children[0]});
        default:
          return store.fun(symbol_table::get_symbol("calculus_core", "cos"),
                           std::vector<Atom>{children[0]});
      }
    }
  }
}
} // namespace

TEST_CASE("compile_to_native matches the interpreter over a random-expression corpus",
          "[eval_core][codegen]") {
  Symbol x = symbol_table::get_symbol("calculus_core", "x");
  Symbol y = symbol_table::get_symbol("calculus_core", "y");

  for (std::uint32_t seed = 0; seed < 20; ++seed) {
    AtomStore store;
    const std::array<std::uint8_t, 8> bytes{static_cast<std::uint8_t>(seed),
                                            static_cast<std::uint8_t>(seed * 7 + 1),
                                            static_cast<std::uint8_t>(seed * 13 + 2),
                                            static_cast<std::uint8_t>(seed * 3 + 5),
                                            static_cast<std::uint8_t>(seed * 11),
                                            static_cast<std::uint8_t>(seed * 17 + 3),
                                            static_cast<std::uint8_t>(seed * 5 + 9),
                                            static_cast<std::uint8_t>(seed * 19)};
    ByteCursor cursor(bytes.data(), bytes.size());
    Atom expr = build_codegen_safe_atom(store, cursor, /*depth=*/4);

    Program program = compile(expr, {x, y});
    GeneratedEvaluator native = compile_to_native(program);

    for (double xv : {0.3, 1.0, -0.7}) {
      for (double yv : {2.0, -1.5}) {
        const std::array<double, 2> inputs{xv, yv};
        const double interpreted = evaluate(program, inputs);
        const double generated = native.evaluate(inputs);
        INFO("seed=" << seed << " x=" << xv << " y=" << yv);
        REQUIRE(interpreted == Catch::Approx(generated).margin(1e-9));
      }
    }
  }
}

TEST_CASE("compile_to_native also matches the interpreter for a CSE'd program",
          "[eval_core][codegen]") {
  AtomStore store;
  Symbol x = symbol_table::get_symbol(kNs, "x1");
  Atom shared = store.add(std::vector<Atom>{store.var(x), store.num(Rational(1))}); // x+1
  Atom expr = store.add(std::vector<Atom>{store.mul(std::vector<Atom>{shared, shared}), shared});

  Program cse_program = compile_with_cse(expr, {x});
  REQUIRE(cse_program.num_slots() >= 1);
  GeneratedEvaluator native = compile_to_native(cse_program);

  for (double value : {-2.0, 0.0, 3.5}) {
    const std::array<double, 1> inputs{value};
    REQUIRE(evaluate(cse_program, inputs) == Catch::Approx(native.evaluate(inputs)).margin(1e-9));
  }
}

TEST_CASE("generate_cpp_source stays compact on a large CSE'd expression", "[eval_core][codegen]") {
  AtomStore store;
  Symbol x = symbol_table::get_symbol(kNs, "x2");
  Atom term = store.var(x);
  // Chain 12 levels of pow(prev, prev) - Pow never flattens (unlike
  // Add/Mul, which splice nested same-tag operands into one node, so
  // repeated self-add/self-mul collapses into a single wide node instead
  // of a nested structure), so this is a genuine depth-12 DAG where each
  // level references the previous one twice: naive (non-CSE) compilation
  // would recompile exponentially (2^12 leaf visits), while CSE collapses
  // it to O(12) cached instructions.
  for (int i = 0; i < 12; ++i) {
    term = store.pow(term, term);
  }

  Program cse_program = compile_with_cse(term, {x});
  std::string source = generate_cpp_source(cse_program, "stocas_generated_eval");

  // A loose, generous bound: linear-ish in the instruction count, nowhere
  // near what an uncollapsed 2^12-leaf expansion would require.
  REQUIRE(source.size() < 20000);
  REQUIRE(cse_program.instructions().size() < 200);
}

TEST_CASE("generate_cpp_source rejects a Fun call it can't serialize", "[eval_core][codegen]") {
  AtomStore store;
  Symbol x = symbol_table::get_symbol(kNs, "x3");
  Symbol custom = symbol_table::get_symbol(kNs, "my_custom_fn");
  eval_core::register_builtin_function(custom, [](double v) { return v * 2.0; });

  Atom expr = store.fun(custom, std::vector<Atom>{store.var(x)});
  Program program = compile(expr, {x});

  // compile()/evaluate() handles it fine (it's a real registered builtin) -
  // only codegen can't serialize an arbitrary std::function to source.
  REQUIRE(evaluate(program, std::array{2.0}) == Catch::Approx(4.0));
  REQUIRE_THROWS_AS(generate_cpp_source(program, "stocas_generated_eval"), std::invalid_argument);
}
