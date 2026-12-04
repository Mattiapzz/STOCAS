#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>

#include <atom_core/atom.hh>

/// @file
/// @brief Parallel map over a term stream (M7-T2), the module's TSan exit
/// criterion. `parallel_map()` reads terms from a `TermReader`-backed file,
/// applies a caller-supplied transform across a thread pool, and writes
/// the results to a `TermWriter`-backed file.
///
/// Design (same "private store per task, never shared across threads"
/// principle as `pattern_core::parallel_replace_all`, generalized from
/// static partitioning of an in-memory vector to a true bounded streaming
/// pipeline): a single reader (the calling thread) deserializes one term
/// at a time, each into its own freshly-allocated `AtomStore`, and pushes
/// `(store, term)` into a bounded-capacity queue; `num_threads` worker
/// threads pop items, call `transform` (building the result into that same
/// per-item store - no store is ever touched by more than one thread), and
/// write the result through a single, mutex-guarded `TermWriter`. No two
/// threads ever share an `AtomStore`; the only state genuinely shared
/// across threads (the queue and the writer) is protected by its own
/// mutex - race-free by construction, proven by the blocking `linux-tsan`
/// CI leg, not just "didn't crash".
///
/// The queue's bounded capacity (`max_in_flight`) is the actual memory-
/// budget mechanism this task calls for: the reader blocks (backpressure)
/// once `max_in_flight` terms are queued-or-being-processed, so processing
/// a stream of any length never holds more than `max_in_flight +
/// num_threads` terms' worth of arena memory at once, not all of them.
///
/// Output order is **not** guaranteed to match input order when
/// `num_threads > 1` (workers finish in whatever order they finish) - a
/// deliberate, documented scope choice (an order-preserving design needs a
/// reorder buffer keyed by sequence number, real added complexity for a
/// property most "map over a big stream of independent terms" use cases
/// don't need); run with `num_threads == 1` if order must be preserved.
namespace stream_core {

/// @brief Transforms @p term (a view into @p store) into a new atom,
/// built into that same @p store.
using MapFunction =
    std::function<atom_core::Atom(atom_core::AtomStore& store, atom_core::AtomView term)>;

/// @brief Diagnostics returned by `parallel_map()`.
struct ParallelMapStats {
  /// @brief Total terms read from the input and written to the output.
  std::size_t terms_processed = 0;
  /// @brief The largest number of items simultaneously queued (waiting for
  /// a worker) observed during the run - always `<= max_in_flight`; proves
  /// the memory-budget bound was both respected and actually exercised,
  /// not just vacuously satisfied by an input too small to fill the queue.
  std::size_t peak_queue_size = 0;
};

/// @brief Applies @p transform to every term in @p input_path, writing the
/// results to @p output_path.
/// @param input_path A file written by `TermWriter`.
/// @param output_path The file to write results to (truncated if it
///        already exists).
/// @param transform The per-term transform.
/// @param num_threads Worker thread count; must be nonzero.
/// @param max_in_flight Maximum queued-or-in-progress item count (the
///        memory-budget bound); must be nonzero.
/// @return Run diagnostics.
/// @throws std::invalid_argument if @p num_threads or @p max_in_flight is zero.
[[nodiscard]] ParallelMapStats parallel_map(const std::filesystem::path& input_path,
                                            const std::filesystem::path& output_path,
                                            const MapFunction& transform,
                                            std::size_t num_threads,
                                            std::size_t max_in_flight);

} // namespace stream_core
