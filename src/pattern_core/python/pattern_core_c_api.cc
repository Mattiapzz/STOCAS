#include "pattern_core_c_api.hh"

#include <optional>
#include <stdexcept>

#include <atom_core/atom.hh>
#include <pattern_core/matcher.hh>
#include <pattern_core/rewrite.hh>
#include <pattern_core/wildcard.hh>
#include <symbol_table/symbol.hh>

namespace {

using atom_core::Atom;
using atom_core::AtomStore;
using atom_core::AtomView;

template <typename Fn> PatternCoreStatus catch_all(Fn&& fn) {
  try {
    fn();
    return kPatternCoreOk;
  } catch (const std::runtime_error&) {
    return kPatternCoreErrorNonConvergent;
  } catch (const std::invalid_argument&) {
    return kPatternCoreErrorInvalidArgument;
  } catch (...) {
    return kPatternCoreErrorUnknown;
  }
}

// AtomCoreAtom::store is, by atom_core_c_api.cc's own convention, a
// type-erased pointer to the real atom_core::AtomStore - see
// calculus_core_c_api.hh's file comment for the full rationale.
AtomStore& unwrap_store(AtomCoreAtom atom) {
  return *const_cast<AtomStore*>(static_cast<const AtomStore*>(atom.store));
}

AtomView to_view(AtomCoreAtom atom) {
  return unwrap_store(atom).view_at(atom.index);
}

AtomCoreAtom from_view(AtomStore& store, AtomView view) {
  return AtomCoreAtom{&store, view.arena_index()};
}

} // namespace

extern "C" {

PatternCoreStatus pattern_core_wildcard_kind(const char* namespace_name,
                                             const char* name,
                                             int* out_is_wildcard,
                                             int* out_kind) {
  if (namespace_name == nullptr || name == nullptr || out_is_wildcard == nullptr ||
      out_kind == nullptr) {
    return kPatternCoreErrorNullArgument;
  }
  return catch_all([&] {
    const symbol_table::Symbol symbol = symbol_table::get_symbol(namespace_name, name);
    const std::optional<pattern_core::WildcardKind> kind = pattern_core::wildcard_kind(symbol);
    *out_is_wildcard = kind.has_value() ? 1 : 0;
    *out_kind = kind.has_value() ? static_cast<int>(*kind) : 0;
  });
}

PatternCoreStatus pattern_core_match(AtomCoreAtom pattern, AtomCoreAtom target, int* out_matched) {
  if (out_matched == nullptr) {
    return kPatternCoreErrorNullArgument;
  }
  return catch_all([&] {
    const std::optional<pattern_core::MatchBindings> result =
        pattern_core::match(to_view(pattern), to_view(target));
    *out_matched = result.has_value() ? 1 : 0;
  });
}

PatternCoreStatus pattern_core_replace_all(AtomCoreAtom pattern,
                                           AtomCoreAtom replacement,
                                           AtomCoreAtom target,
                                           AtomCoreAtom* out_atom) {
  if (out_atom == nullptr) {
    return kPatternCoreErrorNullArgument;
  }
  return catch_all([&] {
    AtomStore& store = unwrap_store(target);
    const pattern_core::Rule rule{to_view(pattern), to_view(replacement), nullptr};
    Atom result = pattern_core::replace_all(store, rule, to_view(target));
    *out_atom = from_view(store, result.view());
  });
}

PatternCoreStatus pattern_core_replace_all_multiple(AtomCoreAtom pattern,
                                                    AtomCoreAtom replacement,
                                                    AtomCoreAtom target,
                                                    size_t max_iterations,
                                                    AtomCoreAtom* out_atom) {
  if (out_atom == nullptr) {
    return kPatternCoreErrorNullArgument;
  }
  return catch_all([&] {
    AtomStore& store = unwrap_store(target);
    const pattern_core::Rule rule{to_view(pattern), to_view(replacement), nullptr};
    Atom result = pattern_core::replace_all_multiple(store, rule, to_view(target), max_iterations);
    *out_atom = from_view(store, result.view());
  });
}
}
