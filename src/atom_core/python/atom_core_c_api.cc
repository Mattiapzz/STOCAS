#include "atom_core_c_api.hh"

#include <cstring>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

#include <atom_core/atom.hh>
#include <atom_core/normalize.hh>
#include <atom_core/parser.hh>
#include <atom_core/printer.hh>
#include <numerica_core/big_int.hh>
#include <numerica_core/rational.hh>
#include <symbol_table/symbol.hh>

struct AtomCoreAtomStore {
  atom_core::AtomStore impl;
};

namespace {

using atom_core::Atom;
using atom_core::AtomStore;
using atom_core::AtomTag;
using atom_core::AtomView;
using numerica_core::Rational;

// Not exported: the exception boundary translation helper (CLAUDE.md §11 -
// internal .cc-only functions don't require Doxygen). Maps every documented
// exception type this API can throw to a distinct status code.
template <typename Fn> AtomCoreStatus catch_all(Fn&& fn) {
  try {
    fn();
    return kAtomCoreOk;
  } catch (const std::out_of_range&) {
    return kAtomCoreErrorOutOfRange;
  } catch (const std::invalid_argument&) {
    return kAtomCoreErrorInvalidArgument;
  } catch (const std::logic_error&) {
    return kAtomCoreErrorLogic;
  } catch (...) {
    return kAtomCoreErrorUnknown;
  }
}

void copy_to_buffer(const std::string& text,
                    char* buffer,
                    unsigned buffer_size,
                    unsigned* out_written) {
  const unsigned to_copy = static_cast<unsigned>(text.size()) < buffer_size
                               ? static_cast<unsigned>(text.size())
                               : (buffer_size > 0 ? buffer_size - 1 : 0);
  if (buffer_size > 0) {
    std::memcpy(buffer, text.data(), to_copy);
    buffer[to_copy] = '\0';
  }
  *out_written = to_copy;
}

AtomView to_view(AtomCoreAtom atom) {
  return static_cast<const AtomStore*>(atom.store)->view_at(atom.index);
}

AtomCoreAtom from_view(const AtomCoreAtomStore* store, AtomView view) {
  return AtomCoreAtom{&store->impl, view.arena_index()};
}

// Reconstructs an owning Atom for a builder call, verifying @p atom
// actually belongs to @p store first - a Python caller mixing atoms from
// two different AtomCoreAtomStores is exactly the kind of misuse a C++
// caller's compiler/review would catch but a Python one won't, so this is
// checked explicitly here rather than trusted like the read-only accessors
// below (which have no "the right store" to check against).
Atom to_atom_checked(const AtomCoreAtomStore* store, AtomCoreAtom atom) {
  if (atom.store != &store->impl) {
    throw std::invalid_argument("atom_core C API: atom does not belong to the given store");
  }
  return store->impl.as_atom(store->impl.view_at(atom.index));
}

std::vector<Atom>
to_atoms_checked(const AtomCoreAtomStore* store, const AtomCoreAtom* atoms, size_t count) {
  std::vector<Atom> result;
  result.reserve(count);
  for (size_t i = 0; i < count; ++i) {
    result.push_back(to_atom_checked(store, atoms[i]));
  }
  return result;
}

} // namespace

extern "C" {

AtomCoreStatus atom_core_atom_store_create(AtomCoreAtomStore** out_store) {
  if (out_store == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] { *out_store = new AtomCoreAtomStore(); });
}

void atom_core_atom_store_free(AtomCoreAtomStore* store) {
  delete store;
}

AtomCoreStatus atom_core_node_count(const AtomCoreAtomStore* store, size_t* out_count) {
  if (store == nullptr || out_count == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] { *out_count = store->impl.node_count(); });
}

AtomCoreStatus
atom_core_num_from_int64(AtomCoreAtomStore* store, int64_t value, AtomCoreAtom* out_atom) {
  if (store == nullptr || out_atom == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] { *out_atom = from_view(store, store->impl.num(Rational(value)).view()); });
}

AtomCoreStatus atom_core_num_from_fraction(AtomCoreAtomStore* store,
                                           int64_t numerator,
                                           int64_t denominator,
                                           AtomCoreAtom* out_atom) {
  if (store == nullptr || out_atom == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    const Rational value{numerica_core::BigInt(numerator), numerica_core::BigInt(denominator)};
    *out_atom = from_view(store, store->impl.num(value).view());
  });
}

AtomCoreStatus atom_core_var(AtomCoreAtomStore* store,
                             const char* namespace_name,
                             const char* name,
                             AtomCoreAtom* out_atom) {
  if (store == nullptr || namespace_name == nullptr || name == nullptr || out_atom == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    symbol_table::Symbol symbol = symbol_table::get_symbol(namespace_name, name);
    *out_atom = from_view(store, store->impl.var(symbol).view());
  });
}

AtomCoreStatus atom_core_add(AtomCoreAtomStore* store,
                             const AtomCoreAtom* terms,
                             size_t count,
                             AtomCoreAtom* out_atom) {
  if (store == nullptr || (terms == nullptr && count > 0) || out_atom == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    std::vector<Atom> args = to_atoms_checked(store, terms, count);
    *out_atom = from_view(store, store->impl.add(args).view());
  });
}

AtomCoreStatus atom_core_mul(AtomCoreAtomStore* store,
                             const AtomCoreAtom* factors,
                             size_t count,
                             AtomCoreAtom* out_atom) {
  if (store == nullptr || (factors == nullptr && count > 0) || out_atom == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    std::vector<Atom> args = to_atoms_checked(store, factors, count);
    *out_atom = from_view(store, store->impl.mul(args).view());
  });
}

AtomCoreStatus atom_core_pow(AtomCoreAtomStore* store,
                             AtomCoreAtom base,
                             AtomCoreAtom exponent,
                             AtomCoreAtom* out_atom) {
  if (store == nullptr || out_atom == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    Atom b = to_atom_checked(store, base);
    Atom e = to_atom_checked(store, exponent);
    *out_atom = from_view(store, store->impl.pow(b, e).view());
  });
}

AtomCoreStatus atom_core_fun(AtomCoreAtomStore* store,
                             const char* namespace_name,
                             const char* head_name,
                             const AtomCoreAtom* args,
                             size_t count,
                             AtomCoreAtom* out_atom) {
  if (store == nullptr || namespace_name == nullptr || head_name == nullptr ||
      (args == nullptr && count > 0) || out_atom == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    symbol_table::Symbol head = symbol_table::get_symbol(namespace_name, head_name);
    std::vector<Atom> call_args = to_atoms_checked(store, args, count);
    *out_atom = from_view(store, store->impl.fun(head, call_args).view());
  });
}

AtomCoreStatus atom_core_parse(AtomCoreAtomStore* store,
                               const char* expression,
                               const char* namespace_name,
                               AtomCoreAtom* out_atom) {
  if (store == nullptr || expression == nullptr || namespace_name == nullptr ||
      out_atom == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    Atom parsed = atom_core::parse(expression, store->impl, namespace_name);
    *out_atom = from_view(store, parsed.view());
  });
}

AtomCoreStatus
atom_core_normalize(AtomCoreAtomStore* store, AtomCoreAtom atom, AtomCoreAtom* out_atom) {
  if (store == nullptr || out_atom == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    // normalize() accepts a view from any store (it only reads from it),
    // unlike the strict same-store builders above, so to_view() (not the
    // checked variant) is correct here.
    Atom result = atom_core::normalize(store->impl, to_view(atom));
    *out_atom = from_view(store, result.view());
  });
}

AtomCoreStatus
atom_core_print(AtomCoreAtom atom, char* buffer, unsigned buffer_size, unsigned* out_written) {
  if (buffer == nullptr || out_written == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all(
      [&] { copy_to_buffer(atom_core::print(to_view(atom)), buffer, buffer_size, out_written); });
}

AtomCoreStatus atom_core_tag(AtomCoreAtom atom, int* out_tag) {
  if (out_tag == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] { *out_tag = static_cast<int>(to_view(atom).tag()); });
}

AtomCoreStatus atom_core_child_count(AtomCoreAtom atom, size_t* out_count) {
  if (out_count == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] { *out_count = to_view(atom).child_count(); });
}

AtomCoreStatus atom_core_child(AtomCoreAtom atom, size_t index, AtomCoreAtom* out_child) {
  if (out_child == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    AtomView child = to_view(atom).child(index);
    *out_child = AtomCoreAtom{atom.store, child.arena_index()};
  });
}

AtomCoreStatus atom_core_as_num_string(AtomCoreAtom atom,
                                       char* buffer,
                                       unsigned buffer_size,
                                       unsigned* out_written) {
  if (buffer == nullptr || out_written == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    copy_to_buffer(to_view(atom).as_num().to_string(), buffer, buffer_size, out_written);
  });
}

AtomCoreStatus atom_core_as_num_double(AtomCoreAtom atom, double* out_value) {
  if (out_value == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] { *out_value = to_view(atom).as_num().to_double(); });
}

AtomCoreStatus atom_core_as_var_name(AtomCoreAtom atom,
                                     char* buffer,
                                     unsigned buffer_size,
                                     unsigned* out_written) {
  if (buffer == nullptr || out_written == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    copy_to_buffer(
        symbol_table::symbol_name(to_view(atom).as_var()), buffer, buffer_size, out_written);
  });
}

AtomCoreStatus atom_core_function_head_name(AtomCoreAtom atom,
                                            char* buffer,
                                            unsigned buffer_size,
                                            unsigned* out_written) {
  if (buffer == nullptr || out_written == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] {
    copy_to_buffer(
        symbol_table::symbol_name(to_view(atom).function_head()), buffer, buffer_size, out_written);
  });
}

AtomCoreStatus atom_core_atoms_equal(AtomCoreAtom a, AtomCoreAtom b, int* out_equal) {
  if (out_equal == nullptr) {
    return kAtomCoreErrorNullArgument;
  }
  return catch_all([&] { *out_equal = to_view(a) == to_view(b) ? 1 : 0; });
}
}
