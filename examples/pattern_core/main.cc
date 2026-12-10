#include <iostream>

#include <atom_core/atom.hh>
#include <atom_core/parser.hh>
#include <atom_core/printer.hh>
#include <pattern_core/rewrite.hh>

int main() {
  atom_core::AtomStore store;

  // Rule: sin(x_) -> x_ (a trailing underscore marks a Single wildcard,
  // see pattern_core/wildcard.hh), applied to every sin(...) subterm.
  const atom_core::Atom pattern = atom_core::parse("sin(x_)", store, "pattern_core_example");
  const atom_core::Atom replacement = atom_core::parse("x_", store, "pattern_core_example");
  const pattern_core::Rule rule{pattern.view(), replacement.view(), nullptr};

  const atom_core::Atom target = atom_core::parse("sin(a) + sin(b)", store, "pattern_core_example");
  const atom_core::Atom rewritten = pattern_core::replace_all(store, rule, target.view());

  std::cout << "before: " << atom_core::print(target.view()) << '\n';
  std::cout << "after:  " << atom_core::print(rewritten.view()) << '\n';
  return 0;
}
