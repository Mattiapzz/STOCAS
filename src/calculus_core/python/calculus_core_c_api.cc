#include "calculus_core_c_api.hh"

#include <array>
#include <stdexcept>

#include <atom_core/atom.hh>
#include <calculus_core/derivative.hh>
#include <calculus_core/series.hh>
#include <numerica_core/float_types.hh>
#include <symbol_table/symbol.hh>

namespace {

using atom_core::Atom;
using atom_core::AtomStore;
using atom_core::AtomView;

constexpr unsigned kMaxSeriesOrder = 16;

template <typename Fn> CalculusCoreStatus catch_all(Fn&& fn) {
  try {
    fn();
    return kCalculusCoreOk;
  } catch (const std::domain_error&) {
    return kCalculusCoreErrorDomain;
  } catch (const std::invalid_argument&) {
    return kCalculusCoreErrorInvalidArgument;
  } catch (...) {
    return kCalculusCoreErrorUnknown;
  }
}

// AtomCoreAtom::store is, by atom_core_c_api.cc's own convention, a
// type-erased pointer to the real atom_core::AtomStore (not to the opaque
// AtomCoreAtomStore wrapper) - see this header's file comment. The
// const_cast is safe: the pointed-to object is never actually const, the
// C struct field is just typed conservatively.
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

unsigned calculus_core_max_series_order(void) {
  return kMaxSeriesOrder;
}

CalculusCoreStatus calculus_core_derivative(AtomCoreAtom expr,
                                            const char* variable_namespace,
                                            const char* variable_name,
                                            AtomCoreAtom* out_atom) {
  if (variable_namespace == nullptr || variable_name == nullptr || out_atom == nullptr) {
    return kCalculusCoreErrorNullArgument;
  }
  return catch_all([&] {
    AtomStore& store = unwrap_store(expr);
    symbol_table::Symbol variable = symbol_table::get_symbol(variable_namespace, variable_name);
    Atom result = calculus_core::derivative(store, to_view(expr), variable);
    *out_atom = from_view(store, result.view());
  });
}

CalculusCoreStatus calculus_core_taylor_series(AtomCoreAtom expr,
                                               const char* variable_namespace,
                                               const char* variable_name,
                                               double point,
                                               unsigned order,
                                               double* out_coefficients) {
  if (variable_namespace == nullptr || variable_name == nullptr || out_coefficients == nullptr) {
    return kCalculusCoreErrorNullArgument;
  }
  return catch_all([&] {
    if (order > kMaxSeriesOrder) {
      throw std::invalid_argument(
          "calculus_core_taylor_series: requested order exceeds calculus_core_max_series_order()");
    }
    symbol_table::Symbol variable = symbol_table::get_symbol(variable_namespace, variable_name);
    const calculus_core::Series<numerica_core::F64, kMaxSeriesOrder> series =
        calculus_core::taylor_series<numerica_core::F64, kMaxSeriesOrder>(
            to_view(expr), variable, numerica_core::F64(point));
    for (unsigned k = 0; k <= order; ++k) {
      out_coefficients[k] = series.coefficient(k).to_double();
    }
  });
}
}
