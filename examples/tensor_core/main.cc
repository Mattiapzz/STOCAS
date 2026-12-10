#include <iostream>

#include <algebra_core/rings.hh>
#include <numerica_core/rational.hh>
#include <tensor_core/matrix.hh>

// Solve the 3x3 linear system
//    x +  y +  z = 6
//   2x -  y +  z = 3
//    x + 2y -  z = 2
// over exact rationals (expected solution: x=1, y=2, z=3).
int main() {
  using algebra_core::RationalField;
  using numerica_core::Rational;
  using tensor_core::Matrix;

  const RationalField field;
  const Matrix<RationalField> coefficients(field,
                                           {{Rational(1), Rational(1), Rational(1)},
                                            {Rational(2), Rational(-1), Rational(1)},
                                            {Rational(1), Rational(2), Rational(-1)}});
  const Matrix<RationalField> rhs(field, {{Rational(6)}, {Rational(3)}, {Rational(2)}});

  const Matrix<RationalField> solution = coefficients.solve(rhs);
  std::cout << "x = " << solution(0, 0).to_string() << '\n';
  std::cout << "y = " << solution(1, 0).to_string() << '\n';
  std::cout << "z = " << solution(2, 0).to_string() << '\n';
  std::cout << "rank(coefficients) = " << coefficients.rank() << '\n';

  return 0;
}
