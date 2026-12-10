#pragma once

#include <filesystem>
#include <functional>
#include <optional>

#include <atom_core/atom.hh>

/// @file
/// @brief Merge/reduce over a term stream (M7, the subtask roadmap.md's
/// `stream_core` checklist calls for alongside `parallel_map` - "combining
/// mapped streams back into a single expression or a new stream").
/// `reduce()` is `parallel_map()`'s natural complement: `parallel_map()`
/// turns one stream into another, term-by-term, with a bounded memory
/// budget (see `parallel_stream.hh`'s file comment); `reduce()` folds an
/// entire stream (typically one `parallel_map()` just produced) down into
/// one final `Atom` via a caller-supplied associative combinator -
/// finishing the map-reduce pattern those two functions together form.
///
/// Unlike `parallel_map()`, `reduce()` does not run a thread pool (folding
/// is inherently sequential - each step needs the previous step's result)
/// and does not give every term its own private `AtomStore` (the whole
/// point is building one combined result that later terms must reference
/// too, so every term is read into the *same* shared store `combine`
/// builds into).
///
/// Memory: `reduce()` does **not** carry `parallel_map()`'s bounded-memory
/// guarantee - it's entirely up to `combine`. A combinator that
/// constant-folds/simplifies at every step (e.g. summing purely numeric
/// terms) keeps the running accumulator's own size bounded regardless of
/// stream length; a combinator that just nests every term into a literal
/// N-ary tree (e.g. `store.add({lhs, rhs})` with no normalization) grows
/// memory with the stream, same as building that same expression any
/// other way would. This is a property of what `combine` does, not of
/// `reduce()` itself - documented here rather than silently assumed.
namespace stream_core {

/// @brief Combines @p lhs and @p rhs (both already in @p store) into a new
/// atom, built into that same @p store.
using ReduceFunction = std::function<atom_core::Atom(
    atom_core::AtomStore& store, atom_core::Atom lhs, atom_core::Atom rhs)>;

/// @brief Folds every term in @p input_path into a single result via
/// @p combine, left-to-right in stream order: `combine(combine(combine(t0,
/// t1), t2), t3), ...`.
/// @param input_path A file written by `TermWriter` (e.g. `parallel_map()`'s
///        own output).
/// @param store The arena every term is read into and @p combine's result
///        is built in.
/// @param combine The (expected-associative, for a stream-order-independent
///        result) combinator.
/// @return The folded result, or `std::nullopt` if the stream is empty.
[[nodiscard]] std::optional<atom_core::Atom> reduce(const std::filesystem::path& input_path,
                                                    atom_core::AtomStore& store,
                                                    const ReduceFunction& combine);

} // namespace stream_core
