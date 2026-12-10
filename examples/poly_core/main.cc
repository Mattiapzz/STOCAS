#include <iostream>
#include <vector>

#include <algebra_core/rings.hh>
#include <atom_core/atom.hh>
#include <atom_core/parser.hh>
#include <atom_core/printer.hh>
#include <poly_core/atom_conversion.hh>
#include <poly_core/rational_polynomial.hh>
#include <symbol_table/symbol.hh>

int main() {
  atom_core::AtomStore store;
  const algebra_core::RationalField field;
  const std::vector<symbol_table::Symbol> variables{
      symbol_table::get_symbol("poly_core_example", "x")};

  // 1/x + 1/(x+1), combined over a common denominator and reduced.
  const atom_core::Atom lhs = atom_core::parse("1/x", store, "poly_core_example");
  const atom_core::Atom rhs = atom_core::parse("1/(x+1)", store, "poly_core_example");

  const poly_core::RationalPolynomial lhs_poly =
      poly_core::atom_to_rational_polynomial(lhs.view(), field, variables);
  const poly_core::RationalPolynomial rhs_poly =
      poly_core::atom_to_rational_polynomial(rhs.view(), field, variables);

  const poly_core::RationalPolynomial sum = lhs_poly + rhs_poly;
  const atom_core::Atom sum_atom = poly_core::rational_polynomial_to_atom(sum, store);

  std::cout << atom_core::print(lhs.view()) << " + " << atom_core::print(rhs.view()) << " = "
            << atom_core::print(sum_atom.view()) << '\n';
  return 0;
}
