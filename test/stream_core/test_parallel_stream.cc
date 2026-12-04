#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <atom_core/atom.hh>
#include <atom_core/printer.hh>
#include <numerica_core/rational.hh>
#include <stream_core/parallel_stream.hh>
#include <stream_core/term_streamer.hh>
#include <symbol_table/symbol.hh>

#include <catch2/catch_test_macros.hpp>

/// @file
/// @brief M7-T2 tests for stream_core::parallel_map - this module's TSan
/// exit criterion (run under the blocking `linux-tsan` CI leg): parallel
/// map output matches single-threaded processing (set-equal, since output
/// order isn't guaranteed - see parallel_stream.hh), and the memory-budget
/// bound (`peak_queue_size <= max_in_flight`) is both respected and
/// actually exercised, not vacuously satisfied.
using atom_core::Atom;
using atom_core::AtomStore;
using atom_core::AtomView;
using numerica_core::Rational;
using stream_core::ParallelMapStats;
using stream_core::TermReader;
using stream_core::TermWriter;

namespace {
std::filesystem::path temp_path(const char* label) {
  static int counter = 0;
  return std::filesystem::temp_directory_path() / (std::string("stocas_parallel_stream_") + label +
                                                   "_" + std::to_string(counter++) + ".bin");
}

// Doubles a numeric leaf, leaves anything else unchanged - simple,
// deterministic, easy to verify.
Atom double_num(AtomStore& store, AtomView term) {
  if (term.tag() == atom_core::AtomTag::Num) {
    return store.num(term.as_num() * Rational(2));
  }
  return store.as_atom(term);
}

std::vector<std::string> read_all_printed(const std::filesystem::path& path) {
  std::vector<std::string> result;
  AtomStore store;
  TermReader reader(path);
  while (std::optional<Atom> term = reader.next(store)) {
    result.push_back(atom_core::print(term->view()));
  }
  return result;
}
} // namespace

TEST_CASE("parallel_map matches single-threaded processing (order-independent)",
          "[stream_core][parallel_stream]") {
  const std::filesystem::path input_path = temp_path("input");
  const std::filesystem::path single_output = temp_path("single_output");
  const std::filesystem::path parallel_output = temp_path("parallel_output");

  {
    AtomStore write_store;
    TermWriter writer(input_path);
    for (int i = 0; i < 40; ++i) {
      writer.write(write_store.num(Rational(i)).view());
    }
  }

  ParallelMapStats single_stats = stream_core::parallel_map(input_path,
                                                            single_output,
                                                            double_num,
                                                            /*num_threads=*/1,
                                                            /*max_in_flight=*/4);
  ParallelMapStats parallel_stats = stream_core::parallel_map(input_path,
                                                              parallel_output,
                                                              double_num,
                                                              /*num_threads=*/4,
                                                              /*max_in_flight=*/4);

  REQUIRE(single_stats.terms_processed == 40);
  REQUIRE(parallel_stats.terms_processed == 40);

  std::vector<std::string> single_results = read_all_printed(single_output);
  std::vector<std::string> parallel_results = read_all_printed(parallel_output);
  REQUIRE(single_results.size() == parallel_results.size());

  std::multiset<std::string> single_set(single_results.begin(), single_results.end());
  std::multiset<std::string> parallel_set(parallel_results.begin(), parallel_results.end());
  REQUIRE(single_set == parallel_set);

  std::filesystem::remove(input_path);
  std::filesystem::remove(single_output);
  std::filesystem::remove(parallel_output);
}

TEST_CASE("parallel_map's queue never exceeds max_in_flight, and actually fills it",
          "[stream_core][parallel_stream]") {
  const std::filesystem::path input_path = temp_path("budget_input");
  const std::filesystem::path output_path = temp_path("budget_output");
  constexpr std::size_t kMaxInFlight = 4;

  {
    AtomStore write_store;
    TermWriter writer(input_path);
    for (int i = 0; i < 30; ++i) {
      writer.write(write_store.num(Rational(i)).view());
    }
  }

  // A single slow worker against a near-instant reader forces the queue to
  // fill up to its cap and stay there - a deterministic way to exercise
  // the bound, not just avoid violating it by accident.
  auto slow_identity = [](AtomStore& store, AtomView term) -> Atom {
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    return store.as_atom(term);
  };

  ParallelMapStats stats = stream_core::parallel_map(
      input_path, output_path, slow_identity, /*num_threads=*/1, kMaxInFlight);

  REQUIRE(stats.terms_processed == 30);
  REQUIRE(stats.peak_queue_size <= kMaxInFlight);
  REQUIRE(stats.peak_queue_size == kMaxInFlight);

  std::filesystem::remove(input_path);
  std::filesystem::remove(output_path);
}

TEST_CASE("parallel_map rejects zero num_threads/max_in_flight", "[stream_core][parallel_stream]") {
  const std::filesystem::path input_path = temp_path("invalid_input");
  const std::filesystem::path output_path = temp_path("invalid_output");
  {
    AtomStore write_store;
    TermWriter writer(input_path);
    writer.write(write_store.num(Rational(1)).view());
  }

  REQUIRE_THROWS_AS(stream_core::parallel_map(input_path, output_path, double_num, 0, 4),
                    std::invalid_argument);
  REQUIRE_THROWS_AS(stream_core::parallel_map(input_path, output_path, double_num, 4, 0),
                    std::invalid_argument);

  std::filesystem::remove(input_path);
}
