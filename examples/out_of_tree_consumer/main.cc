#include <iostream>

#include <algebra_core/rings.hh>
#include <atom_core/atom.hh>
#include <atom_core/normalize.hh>
#include <atom_core/parser.hh>
#include <atom_core/printer.hh>
#include <numerica_core/rational.hh>
#include <tensor_core/matrix.hh>

// M10-T3: out-of-tree consumer build test. Deliberately NOT built as part
// of the main in-tree configure (see examples/CMakeLists.txt's comment) -
// this project only ever builds against an INSTALLED copy of stocas,
// found via find_package(stocas), to prove the install()/export targets
// actually work for a downstream project, not just the in-tree build
// (CLAUDE.md §6). Exercises five modules (numerica_core, algebra_core,
// symbol_table, atom_core, tensor_core) to catch a linking gap in any of
// them, not just one.
int main() {
  using algebra_core::RationalField;
  using numerica_core::Rational;
  using tensor_core::Matrix;

  // atom_core + symbol_table (+ numerica_core, through Rational literals):
  // 3*x + 2*x - 5*x is identically zero via normalize()'s documented
  // like-term combination (a Pow-over-Add expansion - e.g. (x+1)^2 -
  // (x^2+2x+1) - is out of scope for normalize(), see its own file
  // comment; that's poly_core's job, not exercised here).
  atom_core::AtomStore store;
  atom_core::Atom expr = atom_core::parse("3*x + 2*x - 5*x", store, "out_of_tree_consumer");
  atom_core::Atom simplified = atom_core::normalize(store, expr.view());
  const std::string printed = atom_core::print(simplified.view());
  if (printed != "0") {
    std::cerr << "FAIL: expected \"0\", got \"" << printed << "\"\n";
    return 1;
  }

  // tensor_core + algebra_core (+ numerica_core, for Rational/GMP/MPFR
  // linking): solve [[2,1],[1,1]] * x = [5,3], expecting x = [2,1].
  const RationalField field;
  Matrix<RationalField> a(field, {{Rational(2), Rational(1)}, {Rational(1), Rational(1)}});
  Matrix<RationalField> rhs(field, {{Rational(5)}, {Rational(3)}});
  Matrix<RationalField> solution = a.solve(rhs);
  if (!(solution(0, 0) == Rational(2)) || !(solution(1, 0) == Rational(1))) {
    std::cerr << "FAIL: unexpected linear-solve result\n";
    return 1;
  }

  std::cout << "out_of_tree_consumer: all checks passed\n";
  return 0;
}
