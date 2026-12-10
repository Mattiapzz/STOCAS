#include <iostream>

#include <symbol_table/symbol.hh>

int main() {
  const symbol_table::Symbol x = symbol_table::get_symbol("symbol_table_example", "x");
  const symbol_table::Symbol y = symbol_table::get_symbol("symbol_table_example", "y");
  std::cout << symbol_table::symbol_name(x) << " has id " << x.id() << '\n';
  std::cout << symbol_table::symbol_name(y) << " has id " << y.id() << '\n';

  // get_symbol() is idempotent: registering the same namespace+name again
  // returns the same handle, not a new one.
  const symbol_table::Symbol x_again = symbol_table::get_symbol("symbol_table_example", "x");
  std::cout << "re-registering \"x\" returns the same handle: " << std::boolalpha << (x == x_again)
            << '\n';

  return 0;
}
