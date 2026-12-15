#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <atom_core/atom.hh>
#include <atom_core/parser.hh>
#include <numerica_core/rational.hh>
#include <stream_core/term_streamer.hh>
#include <symbol_table/symbol.hh>

#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief M7-T1 round-trip tests for stream_core::TermWriter/TermReader:
/// single-term and multi-term round-trips (into a *fresh* AtomStore, not
/// the one the term was originally built in, so this genuinely exercises
/// serialization rather than same-store identity), symbol namespace
/// fidelity across the wire, and the reader's error paths on a corrupt or
/// truncated stream.
using atom_core::Atom;
using atom_core::AtomStore;
using numerica_core::Rational;
using stream_core::kMaxFieldLength;
using stream_core::TermReader;
using stream_core::TermWriter;

namespace {
constexpr const char* kNs = "stream_core_tests";

std::filesystem::path temp_path() {
  static int counter = 0;
  return std::filesystem::temp_directory_path() /
         ("stocas_stream_core_test_" + std::to_string(counter++) + ".bin");
}
} // namespace

TEST_CASE("TermWriter/TermReader: single-term round-trip into a fresh store",
          "[stream_core][term_streamer]") {
  const std::filesystem::path path = temp_path();
  AtomStore write_store;
  Atom original = atom_core::parse("x^2 + 2*x*y - 7/3 + f(x, sin(y))", write_store, kNs);

  {
    TermWriter writer(path);
    writer.write(original.view());
  }

  AtomStore read_store;
  {
    // reader must close its file handle (destructor) before remove()
    // below - Windows, unlike POSIX, refuses to delete a file still held
    // open by any handle.
    TermReader reader(path);
    std::optional<Atom> roundtripped = reader.next(read_store);
    REQUIRE(roundtripped.has_value());
    REQUIRE(roundtripped->view() == original.view());
    REQUIRE_FALSE(reader.next(read_store).has_value());
  }

  std::filesystem::remove(path);
}

TEST_CASE("TermWriter/TermReader: multiple terms round-trip in order",
          "[stream_core][term_streamer]") {
  const std::filesystem::path path = temp_path();
  AtomStore write_store;
  std::vector<Atom> originals = {
      atom_core::parse("1", write_store, kNs),
      atom_core::parse("x + y", write_store, kNs),
      atom_core::parse("(x + 1)^10", write_store, kNs),
  };

  {
    TermWriter writer(path);
    for (const Atom& term : originals) {
      writer.write(term.view());
    }
  }

  AtomStore read_store;
  {
    // See the single-term test's comment: reader must close before remove().
    TermReader reader(path);
    for (const Atom& expected : originals) {
      std::optional<Atom> actual = reader.next(read_store);
      REQUIRE(actual.has_value());
      REQUIRE(actual->view() == expected.view());
    }
    REQUIRE_FALSE(reader.next(read_store).has_value());
  }

  std::filesystem::remove(path);
}

TEST_CASE("TermWriter/TermReader: symbols from different namespaces keep their identity",
          "[stream_core][term_streamer]") {
  const std::filesystem::path path = temp_path();
  AtomStore write_store;
  symbol_table::Symbol a_x = symbol_table::get_symbol("stream_core_tests_a", "x");
  symbol_table::Symbol b_x = symbol_table::get_symbol("stream_core_tests_b", "x");
  REQUIRE_FALSE(a_x == b_x); // same bare name, different namespace - distinct symbols

  Atom term = write_store.add(std::vector<Atom>{write_store.var(a_x), write_store.var(b_x)});

  {
    TermWriter writer(path);
    writer.write(term.view());
  }

  AtomStore read_store;
  {
    // See the single-term test's comment: reader must close before remove().
    TermReader reader(path);
    std::optional<Atom> roundtripped = reader.next(read_store);
    REQUIRE(roundtripped.has_value());
    REQUIRE(roundtripped->view().child(0).as_var() == a_x);
    REQUIRE(roundtripped->view().child(1).as_var() == b_x);
  }

  std::filesystem::remove(path);
}

TEST_CASE("TermWriter/TermReader: open errors", "[stream_core][term_streamer]") {
  REQUIRE_THROWS_AS(
      TermReader(std::filesystem::temp_directory_path() / "stocas_does_not_exist.bin"),
      std::invalid_argument);
  REQUIRE_THROWS_AS(TermWriter(std::filesystem::path("/nonexistent_dir_xyz/out.bin")),
                    std::invalid_argument);
}

TEST_CASE("TermReader::next rejects a truncated or corrupt stream",
          "[stream_core][term_streamer]") {
  SECTION("truncated mid-field") {
    const std::filesystem::path path = temp_path();
    {
      std::ofstream out(path, std::ios::binary);
      const char byte = 1; // Var tag, followed by nothing (no length prefix at all)
      out.write(&byte, 1);
    }
    AtomStore store;
    {
      // See test_term_streamer.cc's round-trip tests: reader must close
      // before remove() - Windows refuses to delete an open file.
      TermReader reader(path);
      REQUIRE_THROWS_AS(reader.next(store), std::invalid_argument);
    }
    std::filesystem::remove(path);
  }

  SECTION("length prefix exceeds kMaxFieldLength") {
    const std::filesystem::path path = temp_path();
    {
      std::ofstream out(path, std::ios::binary);
      const char tag = 1; // Var
      out.write(&tag, 1);
      const std::uint32_t huge_length = kMaxFieldLength + 1;
      std::array<char, 4> bytes{static_cast<char>(huge_length & 0xFF),
                                static_cast<char>((huge_length >> 8) & 0xFF),
                                static_cast<char>((huge_length >> 16) & 0xFF),
                                static_cast<char>((huge_length >> 24) & 0xFF)};
      out.write(bytes.data(), bytes.size());
    }
    AtomStore store;
    {
      TermReader reader(path);
      REQUIRE_THROWS_AS(reader.next(store), std::invalid_argument);
    }
    std::filesystem::remove(path);
  }

  SECTION("unknown tag byte") {
    const std::filesystem::path path = temp_path();
    {
      std::ofstream out(path, std::ios::binary);
      const char bad_tag = 99;
      out.write(&bad_tag, 1);
    }
    AtomStore store;
    {
      TermReader reader(path);
      REQUIRE_THROWS_AS(reader.next(store), std::invalid_argument);
    }
    std::filesystem::remove(path);
  }
}
