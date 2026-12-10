#include "eval_core/polynomial_compile.hh"

#include <atom_core/atom.hh>
#include <poly_core/atom_conversion.hh>

namespace eval_core {

Program compile(const poly_core::MultivariatePolynomial<algebra_core::RationalField>& polynomial,
                std::vector<symbol_table::Symbol> variables) {
  atom_core::AtomStore store;
  atom_core::Atom expr = poly_core::polynomial_to_atom(polynomial, store);
  return compile(expr.view(), std::move(variables));
}

} // namespace eval_core
