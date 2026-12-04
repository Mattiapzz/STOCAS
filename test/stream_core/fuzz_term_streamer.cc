// libFuzzer harness for stream_core::TermWriter/TermReader (M7-T1's fuzz
// exit criterion: round-trip serialize/deserialize, zero crashes). Opt-in
// target, built only when STOCAS_ENABLE_FUZZING is ON - mirrors
// atom_core/fuzz_parser.cc (M3-T2) and pattern_core/fuzz_matcher.cc
// (M5-GATE)'s established shape exactly.
//
// Two checks per input, both against the real public API (no test-only
// overload added just for fuzzing):
//  1. Round-trip: build a random Atom from the fuzzer bytes, write it,
//     read it back into a fresh AtomStore, assert structural equality.
//     This is the primary exit criterion and incidentally exercises the
//     reader on arbitrarily-shaped (but well-formed) real input.
//  2. Robustness: feed the raw fuzzer bytes directly as if they were an
//     already-serialized stream file; TermReader::next() is expected to
//     either succeed or throw std::invalid_argument (a malformed/corrupt
//     stream, exactly what kMaxFieldLength etc. exist to reject cleanly) -
//     anything else (a crash, a different exception type, an ASan/UBSan
//     report) propagates and crashes the fuzzer, which is the point.
//
// Same symbol-table growth concern as fuzz_parser.cc/fuzz_matcher.cc:
// registers a small, fixed symbol pool exactly once rather than minting a
// new symbol name per input.
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

#include <atom_core/atom.hh>
#include <numerica_core/rational.hh>
#include <stream_core/term_streamer.hh>
#include <symbol_table/symbol.hh>

namespace {

using atom_core::Atom;
using atom_core::AtomStore;

struct SymbolPool {
  symbol_table::Symbol x = symbol_table::get_symbol("stream_core_fuzz", "x");
  symbol_table::Symbol y = symbol_table::get_symbol("stream_core_fuzz", "y");
  symbol_table::Symbol f = symbol_table::get_symbol("stream_core_fuzz", "f");
};

const SymbolPool& symbol_pool() {
  static const SymbolPool pool;
  return pool;
}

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

Atom build_random_atom(AtomStore& store, ByteCursor& cursor, int depth) {
  const SymbolPool& pool = symbol_pool();
  const std::uint8_t choice = cursor.next() % (depth <= 0 ? 3 : 6);

  switch (choice) {
    case 0:
      return store.num(numerica_core::Rational(static_cast<int>(cursor.next()) - 128));
    case 1:
      return store.var(pool.x);
    case 2:
      return store.var(pool.y);
    default: {
      const int child_count = 1 + (cursor.next() % 3);
      std::vector<Atom> children;
      children.reserve(static_cast<std::size_t>(child_count));
      for (int i = 0; i < child_count; ++i) {
        children.push_back(build_random_atom(store, cursor, depth - 1));
      }
      switch (cursor.next() % 4) {
        case 0:
          return store.add(children);
        case 1:
          return store.mul(children);
        case 2: {
          Atom exponent = children.size() > 1 ? children[1] : store.num(numerica_core::Rational(2));
          return store.pow(children[0], exponent);
        }
        default:
          return store.fun(pool.f, children);
      }
    }
  }
}

std::filesystem::path fuzz_file_path() {
  static const std::filesystem::path path =
      std::filesystem::temp_directory_path() / "stocas_stream_core_fuzz.bin";
  return path;
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const std::filesystem::path path = fuzz_file_path();

  // Check 1: round-trip a random, well-formed Atom.
  {
    ByteCursor cursor(data, size);
    AtomStore write_store;
    Atom original = build_random_atom(write_store, cursor, /*depth=*/5);
    {
      stream_core::TermWriter writer(path);
      writer.write(original.view());
    }
    AtomStore read_store;
    stream_core::TermReader reader(path);
    auto roundtripped = reader.next(read_store);
    if (!roundtripped.has_value() || !(roundtripped->view() == original.view())) {
      __builtin_trap(); // round-trip mismatch - a real bug, not expected input
    }
  }

  // Check 2: the raw fuzzer bytes as a (likely garbage) stream.
  {
    {
      std::ofstream out(path, std::ios::binary);
      out.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
    }
    AtomStore store;
    stream_core::TermReader reader(path);
    try {
      while (reader.next(store).has_value()) {
      }
    } catch (const std::invalid_argument&) {
      // Expected outcome for a corrupt/truncated stream - not a fuzzer finding.
    }
  }

  return 0;
}
