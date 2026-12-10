#include <iostream>
#include <vector>

#include <algebra_core/generic_algorithms.hh>
#include <algebra_core/rings.hh>
#include <numerica_core/big_int.hh>
#include <numerica_core/rational.hh>

int main() {
  // gcd() is written once, generic over any EuclideanDomain - here it runs
  // over IntegerRing (numerica_core::BigInt).
  const algebra_core::IntegerRing int_ring;
  const numerica_core::BigInt gcd_result =
      algebra_core::gcd(int_ring, numerica_core::BigInt(1071), numerica_core::BigInt(462));
  std::cout << "gcd(1071, 462) = " << gcd_result.to_string() << '\n';

  // row_reduce() is written once, generic over any Field - here it solves
  // 2x + y = 5, x + y = 3 by reducing the augmented matrix to RREF, so the
  // solution (x, y) = (2, 1) is read directly off the last column.
  const algebra_core::RationalField rational_field;
  std::vector<std::vector<numerica_core::Rational>> augmented{
      {numerica_core::Rational(2), numerica_core::Rational(1), numerica_core::Rational(5)},
      {numerica_core::Rational(1), numerica_core::Rational(1), numerica_core::Rational(3)}};
  algebra_core::row_reduce(rational_field, augmented);
  std::cout << "2x + y = 5, x + y = 3  =>  x = " << augmented[0][2].to_string()
            << ", y = " << augmented[1][2].to_string() << '\n';

  return 0;
}
