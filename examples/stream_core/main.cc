#include <array>
#include <filesystem>
#include <iostream>

#include <atom_core/atom.hh>
#include <atom_core/printer.hh>
#include <numerica_core/rational.hh>
#include <stream_core/term_streamer.hh>
#include <symbol_table/symbol.hh>

int main() {
  atom_core::AtomStore store;
  symbol_table::Symbol x = symbol_table::get_symbol("stream_core_example", "x");

  // Build a couple of terms: x^2 + 3 and x/2.
  atom_core::Atom term1 = store.add(
      std::array<atom_core::Atom, 2>{store.pow(store.var(x), store.num(numerica_core::Rational(2))),
                                     store.num(numerica_core::Rational(3))});
  atom_core::Atom term2 = store.mul(
      std::array<atom_core::Atom, 2>{store.var(x), store.num(numerica_core::Rational(1, 2))});

  const std::filesystem::path path =
      std::filesystem::temp_directory_path() / "stream_core_example.terms";

  {
    stream_core::TermWriter writer(path);
    writer.write(term1.view());
    writer.write(term2.view());
  }

  atom_core::AtomStore read_store;
  stream_core::TermReader reader(path);
  std::optional<atom_core::Atom> read1 = reader.next(read_store);
  std::optional<atom_core::Atom> read2 = reader.next(read_store);
  std::optional<atom_core::Atom> read3 = reader.next(read_store);

  std::cout << "wrote:      " << atom_core::print(term1.view()) << ", "
            << atom_core::print(term2.view()) << '\n';
  std::cout << "read back:  " << (read1 ? atom_core::print(read1->view()) : "<none>") << ", "
            << (read2 ? atom_core::print(read2->view()) : "<none>") << '\n';
  std::cout << "end of stream reached: " << (!read3.has_value() ? "yes" : "no") << '\n';

  std::filesystem::remove(path);
  return 0;
}
