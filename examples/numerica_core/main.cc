#include <iostream>

#include <numerica_core/big_int.hh>
#include <numerica_core/rational.hh>

int main() {
  // 30! overflows a 64-bit integer (which tops out around 20!) but BigInt
  // handles it exactly via its GMP-backed arbitrary-precision path.
  numerica_core::BigInt factorial(1);
  for (int64_t i = 2; i <= 30; ++i) {
    factorial = factorial * numerica_core::BigInt(i);
  }
  std::cout << "30! = " << factorial.to_string() << '\n';

  // Exact rational arithmetic: 1/2 + 1/3 + 1/6 == 1, with no floating-point
  // rounding error.
  const numerica_core::Rational sum = numerica_core::Rational(numerica_core::BigInt(1), 2) +
                                      numerica_core::Rational(numerica_core::BigInt(1), 3) +
                                      numerica_core::Rational(numerica_core::BigInt(1), 6);
  std::cout << "1/2 + 1/3 + 1/6 = " << sum.to_string() << '\n';

  return 0;
}
