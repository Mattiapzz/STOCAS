#include <array>
#include <iostream>

#include <atom_core/atom.hh>
#include <atom_core/normalize.hh>
#include <atom_core/printer.hh>
#include <calculus_core/derivative.hh>
#include <calculus_core/series.hh>
#include <numerica_core/float_types.hh>
#include <symbol_table/symbol.hh>

// f(x) = sin(x) * exp(x): symbolic differentiation, then a Taylor-series
// expansion around x = 0 via automatic differentiation.
int main() {
  using atom_core::Atom;
  using atom_core::AtomStore;
  using calculus_core::exp_symbol;
  using calculus_core::sin_symbol;
  using numerica_core::F64;

  AtomStore store;
  const symbol_table::Symbol x = symbol_table::get_symbol("calculus_core_example", "x");

  const Atom f =
      store.mul(std::array<Atom, 2>{store.fun(sin_symbol(), std::array<Atom, 1>{store.var(x)}),
                                    store.fun(exp_symbol(), std::array<Atom, 1>{store.var(x)})});
  std::cout << "f(x) = " << atom_core::print(f.view()) << '\n';

  const Atom raw_derivative = calculus_core::derivative(store, f.view(), x);
  const Atom simplified = atom_core::normalize(store, raw_derivative.view());
  std::cout << "f'(x) = " << atom_core::print(simplified.view()) << '\n';

  const calculus_core::Series<F64, 4> series =
      calculus_core::taylor_series<F64, 4>(f.view(), x, F64(0.0));
  std::cout << "Taylor series of f(x) around x = 0, through order 4:\n";
  for (std::size_t k = 0; k <= series.order(); ++k) {
    std::cout << "  coefficient(" << k << ") = " << series.coefficient(k).to_double() << '\n';
  }

  return 0;
}
