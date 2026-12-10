#include <array>
#include <iostream>

#include <atom_core/atom.hh>
#include <calculus_core/derivative.hh>
#include <eval_core/interpreter.hh>
#include <numerica_core/rational.hh>
#include <symbol_table/symbol.hh>

int main() {
  atom_core::AtomStore store;
  symbol_table::Symbol x = symbol_table::get_symbol("eval_core_example", "x");

  // f(x) = sin(x) + x^2, compiled once and evaluated at several points.
  atom_core::Atom expr = store.add(std::array<atom_core::Atom, 2>{
      store.fun(calculus_core::sin_symbol(), std::array<atom_core::Atom, 1>{store.var(x)}),
      store.pow(store.var(x), store.num(numerica_core::Rational(2)))});

  const eval_core::Program program = eval_core::compile(expr.view(), {x});

  for (const double input : {0.0, 1.0, 2.0}) {
    const double result = eval_core::evaluate(program, std::array<double, 1>{input});
    std::cout << "f(" << input << ") = sin(" << input << ") + " << input << "^2 = " << result
              << '\n';
  }

  return 0;
}
