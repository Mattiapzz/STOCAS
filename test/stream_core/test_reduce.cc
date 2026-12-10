#include <array>
#include <filesystem>
#include <optional>
#include <string>

#include <atom_core/atom.hh>
#include <atom_core/normalize.hh>
#include <atom_core/printer.hh>
#include <numerica_core/rational.hh>
#include <stream_core/reduce.hh>
#include <stream_core/term_streamer.hh>
#include <symbol_table/symbol.hh>

#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief Tests for stream_core::reduce() - the "merge/reduce combining
/// mapped streams back into a single expression" subtask roadmap.md's
/// stream_core checklist calls for alongside parallel_map(), completing
/// the map-reduce pattern those two functions together form.
using atom_core::Atom;
using atom_core::AtomStore;
using numerica_core::Rational;
using stream_core::TermWriter;

namespace {
std::filesystem::path temp_path(const char* label) {
  static int counter = 0;
  return std::filesystem::temp_directory_path() /
         (std::string("stocas_reduce_") + label + "_" + std::to_string(counter++) + ".bin");
}
} // namespace

TEST_CASE("reduce: sums a stream of numeric terms", "[stream_core][reduce]") {
  const std::filesystem::path path = temp_path("sum");
  AtomStore store;
  {
    TermWriter writer(path);
    writer.write(store.num(Rational(3)).view());
    writer.write(store.num(Rational(5)).view());
    writer.write(store.num(Rational(-2)).view());
    writer.write(store.num(Rational(10)).view());
  }

  std::optional<Atom> result =
      stream_core::reduce(path, store, [](AtomStore& s, Atom lhs, Atom rhs) {
        return s.add(std::array<Atom, 2>{lhs, rhs});
      });

  REQUIRE(result.has_value());
  // 3 + 5 - 2 + 10 = 16. AtomStore::add() itself only flattens (splices
  // nested Add children, doesn't combine them) - constant-folding is
  // normalize()'s job (see normalize.hh), so normalize the raw reduce()
  // result before checking the folded numeric value, same division of
  // labor reduce()'s own combinator contract documents.
  Atom normalized = atom_core::normalize(store, result->view());
  REQUIRE(normalized.view().tag() == atom_core::AtomTag::Num);
  REQUIRE(normalized.view().as_num() == Rational(16));

  std::filesystem::remove(path);
}

TEST_CASE("reduce: empty stream returns std::nullopt", "[stream_core][reduce]") {
  const std::filesystem::path path = temp_path("empty");
  {
    TermWriter writer(path);
  } // write nothing, just create the file

  AtomStore store;
  std::optional<Atom> result =
      stream_core::reduce(path, store, [](AtomStore& s, Atom lhs, Atom rhs) {
        return s.add(std::array<Atom, 2>{lhs, rhs});
      });
  REQUIRE_FALSE(result.has_value());

  std::filesystem::remove(path);
}

TEST_CASE("reduce: single-term stream returns that term unchanged", "[stream_core][reduce]") {
  const std::filesystem::path path = temp_path("single");
  AtomStore store;
  {
    TermWriter writer(path);
    writer.write(store.num(Rational(42)).view());
  }

  std::optional<Atom> result =
      stream_core::reduce(path, store, [](AtomStore& s, Atom lhs, Atom rhs) {
        return s.add(std::array<Atom, 2>{lhs, rhs});
      });
  REQUIRE(result.has_value());
  REQUIRE(result->view().as_num() == Rational(42));

  std::filesystem::remove(path);
}

TEST_CASE("reduce: product of a stream, folded via normalize() into 2 * x^2",
          "[stream_core][reduce]") {
  const std::filesystem::path path = temp_path("product");
  AtomStore store;
  symbol_table::Symbol x = symbol_table::get_symbol("stream_core_reduce_tests", "x");
  {
    TermWriter writer(path);
    writer.write(store.var(x).view());
    writer.write(store.num(Rational(2)).view());
    writer.write(store.var(x).view());
  }

  std::optional<Atom> result =
      stream_core::reduce(path, store, [](AtomStore& s, Atom lhs, Atom rhs) {
        return s.mul(std::array<Atom, 2>{lhs, rhs});
      });

  REQUIRE(result.has_value());
  // x * 2 * x: AtomStore::mul() only flattens (doesn't combine like
  // bases), so normalize() is what turns this into 2 * x^2 (see
  // normalize.hh's documented Mul rule) - verified via the printed form
  // after normalizing, not the raw reduce() output.
  Atom normalized = atom_core::normalize(store, result->view());
  REQUIRE(atom_core::print(normalized.view()) == "2 * x^2");

  std::filesystem::remove(path);
}
