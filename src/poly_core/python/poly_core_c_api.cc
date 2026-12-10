#include "poly_core_c_api.hh"

#include <functional>
#include <stdexcept>
#include <vector>

#include <algebra_core/rings.hh>
#include <atom_core/atom.hh>
#include <poly_core/atom_conversion.hh>
#include <poly_core/multivariate_gcd.hh>
#include <poly_core/rational_polynomial.hh>
#include <symbol_table/symbol.hh>

namespace {

using atom_core::Atom;
using atom_core::AtomStore;
using atom_core::AtomView;
using poly_core::RationalPoly;
using poly_core::RationalPolynomial;

template <typename Fn> PolyCoreStatus catch_all(Fn&& fn) {
  try {
    fn();
    return kPolyCoreOk;
  } catch (const std::domain_error&) {
    return kPolyCoreErrorDomain;
  } catch (const std::invalid_argument&) {
    return kPolyCoreErrorInvalidArgument;
  } catch (...) {
    return kPolyCoreErrorUnknown;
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

std::vector<symbol_table::Symbol> resolve_variables(const char* variables_namespace,
                                                    const char* const* variable_names,
                                                    size_t variable_count) {
  std::vector<symbol_table::Symbol> variables;
  variables.reserve(variable_count);
  for (size_t i = 0; i < variable_count; ++i) {
    variables.push_back(symbol_table::get_symbol(variables_namespace, variable_names[i]));
  }
  return variables;
}

RationalPolynomial to_rational_polynomial(AtomCoreAtom atom,
                                          const algebra_core::RationalField& field,
                                          const std::vector<symbol_table::Symbol>& variables) {
  return poly_core::atom_to_rational_polynomial(to_view(atom), field, variables);
}

PolyCoreStatus binary_op(AtomCoreAtom lhs,
                         AtomCoreAtom rhs,
                         const char* variables_namespace,
                         const char* const* variable_names,
                         size_t variable_count,
                         AtomCoreAtom* out_atom,
                         const std::function<RationalPolynomial(const RationalPolynomial&,
                                                                const RationalPolynomial&)>& op) {
  if (variables_namespace == nullptr || out_atom == nullptr ||
      (variable_names == nullptr && variable_count > 0)) {
    return kPolyCoreErrorNullArgument;
  }
  return catch_all([&] {
    if (lhs.store != rhs.store) {
      throw std::invalid_argument("poly_core: lhs and rhs must belong to the same AtomStore");
    }
    AtomStore& store = unwrap_store(lhs);
    const algebra_core::RationalField field;
    const std::vector<symbol_table::Symbol> variables =
        resolve_variables(variables_namespace, variable_names, variable_count);
    const RationalPolynomial lhs_poly = to_rational_polynomial(lhs, field, variables);
    const RationalPolynomial rhs_poly = to_rational_polynomial(rhs, field, variables);
    const RationalPolynomial result = op(lhs_poly, rhs_poly);
    *out_atom = from_view(store, poly_core::rational_polynomial_to_atom(result, store).view());
  });
}

} // namespace

extern "C" {

PolyCoreStatus poly_core_simplify_rational(AtomCoreAtom expr,
                                           const char* variables_namespace,
                                           const char* const* variable_names,
                                           size_t variable_count,
                                           AtomCoreAtom* out_atom) {
  if (variables_namespace == nullptr || out_atom == nullptr ||
      (variable_names == nullptr && variable_count > 0)) {
    return kPolyCoreErrorNullArgument;
  }
  return catch_all([&] {
    AtomStore& store = unwrap_store(expr);
    const algebra_core::RationalField field;
    const std::vector<symbol_table::Symbol> variables =
        resolve_variables(variables_namespace, variable_names, variable_count);
    const RationalPolynomial poly = to_rational_polynomial(expr, field, variables);
    *out_atom = from_view(store, poly_core::rational_polynomial_to_atom(poly, store).view());
  });
}

PolyCoreStatus poly_core_rational_add(AtomCoreAtom lhs,
                                      AtomCoreAtom rhs,
                                      const char* variables_namespace,
                                      const char* const* variable_names,
                                      size_t variable_count,
                                      AtomCoreAtom* out_atom) {
  return binary_op(lhs,
                   rhs,
                   variables_namespace,
                   variable_names,
                   variable_count,
                   out_atom,
                   [](const RationalPolynomial& a, const RationalPolynomial& b) { return a + b; });
}

PolyCoreStatus poly_core_rational_sub(AtomCoreAtom lhs,
                                      AtomCoreAtom rhs,
                                      const char* variables_namespace,
                                      const char* const* variable_names,
                                      size_t variable_count,
                                      AtomCoreAtom* out_atom) {
  return binary_op(lhs,
                   rhs,
                   variables_namespace,
                   variable_names,
                   variable_count,
                   out_atom,
                   [](const RationalPolynomial& a, const RationalPolynomial& b) { return a - b; });
}

PolyCoreStatus poly_core_rational_mul(AtomCoreAtom lhs,
                                      AtomCoreAtom rhs,
                                      const char* variables_namespace,
                                      const char* const* variable_names,
                                      size_t variable_count,
                                      AtomCoreAtom* out_atom) {
  return binary_op(lhs,
                   rhs,
                   variables_namespace,
                   variable_names,
                   variable_count,
                   out_atom,
                   [](const RationalPolynomial& a, const RationalPolynomial& b) { return a * b; });
}

PolyCoreStatus poly_core_rational_div(AtomCoreAtom lhs,
                                      AtomCoreAtom rhs,
                                      const char* variables_namespace,
                                      const char* const* variable_names,
                                      size_t variable_count,
                                      AtomCoreAtom* out_atom) {
  return binary_op(lhs,
                   rhs,
                   variables_namespace,
                   variable_names,
                   variable_count,
                   out_atom,
                   [](const RationalPolynomial& a, const RationalPolynomial& b) { return a / b; });
}

PolyCoreStatus poly_core_gcd(AtomCoreAtom lhs,
                             AtomCoreAtom rhs,
                             const char* variables_namespace,
                             const char* const* variable_names,
                             size_t variable_count,
                             AtomCoreAtom* out_atom) {
  if (variables_namespace == nullptr || out_atom == nullptr ||
      (variable_names == nullptr && variable_count > 0)) {
    return kPolyCoreErrorNullArgument;
  }
  return catch_all([&] {
    if (lhs.store != rhs.store) {
      throw std::invalid_argument("poly_core: lhs and rhs must belong to the same AtomStore");
    }
    AtomStore& store = unwrap_store(lhs);
    const algebra_core::RationalField field;
    const std::vector<symbol_table::Symbol> variables =
        resolve_variables(variables_namespace, variable_names, variable_count);
    const RationalPolynomial lhs_poly = to_rational_polynomial(lhs, field, variables);
    const RationalPolynomial rhs_poly = to_rational_polynomial(rhs, field, variables);

    const RationalPoly one = RationalPoly::constant(field, variables, numerica_core::Rational(1));
    if (!(lhs_poly.denominator() == one) || !(rhs_poly.denominator() == one)) {
      throw std::invalid_argument(
          "poly_core_gcd: lhs and rhs must be plain polynomials (denominator 1), not general "
          "rational functions");
    }

    const RationalPoly gcd =
        poly_core::rational_multivariate_gcd(field, lhs_poly.numerator(), rhs_poly.numerator());
    *out_atom = from_view(store, poly_core::polynomial_to_atom(gcd, store).view());
  });
}
}
