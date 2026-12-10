#include "stream_core/reduce.hh"

#include <stream_core/term_streamer.hh>

namespace stream_core {

std::optional<atom_core::Atom> reduce(const std::filesystem::path& input_path,
                                      atom_core::AtomStore& store,
                                      const ReduceFunction& combine) {
  TermReader reader(input_path);
  std::optional<atom_core::Atom> accumulator = reader.next(store);
  if (!accumulator.has_value()) {
    return std::nullopt;
  }
  while (std::optional<atom_core::Atom> next_term = reader.next(store)) {
    accumulator = combine(store, *accumulator, *next_term);
  }
  return accumulator;
}

} // namespace stream_core
