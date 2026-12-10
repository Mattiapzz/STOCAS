#include <iostream>

#include <atom_core/atom.hh>
#include <atom_core/normalize.hh>
#include <atom_core/parser.hh>
#include <atom_core/printer.hh>

int main() {
  atom_core::AtomStore store;

  const std::string expression = "2*x + 3*x - x^2 + x^2";
  const atom_core::Atom parsed = atom_core::parse(expression, store, "atom_core_example");
  const atom_core::Atom normalized = atom_core::normalize(store, parsed.view());

  std::cout << "parsed:     " << atom_core::print(parsed.view()) << '\n';
  std::cout << "normalized: " << atom_core::print(normalized.view()) << '\n';
  return 0;
}
