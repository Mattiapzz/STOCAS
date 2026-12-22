#include <cstdint>
#include <limits>
#include <stdexcept>

#include <numerica_core/big_int.hh>

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>

using numerica_core::BigInt;

TEST_CASE("BigInt small-int fast path", "[numerica_core][big_int]") {
  const BigInt a(3);
  const BigInt b(4);
  REQUIRE(a.is_small());
  REQUIRE(b.is_small());
  REQUIRE((a + b).to_string() == "7");
  REQUIRE((a - b).to_string() == "-1");
  REQUIRE((a * b).to_string() == "12");
  REQUIRE((b / a).to_string() == "1");
  REQUIRE((b % a).to_string() == "1");
  REQUIRE(a < b);
  REQUIRE(a != b);
}

TEST_CASE("BigInt round-trips a value beyond 32 bits exactly through promotion/demotion "
          "(regression: GMP long-width truncation on LLP64)",
          "[numerica_core][big_int]") {
  // GMP's mpz_set_ui/mpz_set_si/mpz_get_si family operate on the platform
  // C `long` type, not a fixed 64-bit width - on LP64 (Linux/macOS) that's
  // 64 bits, so int64_t round-trips exactly, but on Windows' LLP64 model
  // `long` is only 32 bits, silently truncating any magnitude >= 2^32.
  // This exact scenario (multiplying poly_core::kMultivariateGcdPrimes'
  // two primes together during CRT combination, overflowing int64_t and
  // forcing both operands through promote_to_big()) corrupted
  // poly_core's multi-prime CRT GCD test on Windows only - this is the
  // direct, minimal reproduction at the numerica_core level.
  const BigInt first_prime(2147483647LL);           // 2^31 - 1
  const BigInt second_prime(2305843009213693951LL); // 2^61 - 1
  REQUIRE(first_prime.is_small());
  REQUIRE(second_prime.is_small());
  REQUIRE(second_prime.to_string() == "2305843009213693951");

  // The multiply overflows int64_t, forcing both operands to promote to
  // the GMP-backed representation (Impl(int64_t) - exactly the
  // constructor that used to truncate on LLP64).
  const BigInt product = first_prime * second_prime;
  REQUIRE(product.to_string() == "4951760154835678088235319297");

  // Squaring the large prime with itself independently exercises the
  // same promotion for an operand equal to itself, and produces a result
  // too large to ever demote back to "small".
  const BigInt squared = second_prime * second_prime;
  REQUIRE_FALSE(squared.is_small());
  REQUIRE(squared.to_string() == "5316911983139663487003542222693990401");

  // Round-trip back down to "small" via the string constructor's
  // demotion path (exercises fits_in_int64() - the get-side of the same
  // bug), including the negative and INT64_MIN edge cases.
  const BigInt from_string("2305843009213693951");
  REQUIRE(from_string.is_small());
  REQUIRE(from_string.to_string() == "2305843009213693951");

  // A plain `BigInt(0) - second_prime` doesn't overflow int64_t, so it
  // takes the pure-int64_t fast path and never touches Impl - multiplying
  // the (correctly computed, still "small") negative result by
  // second_prime forces promotion of a *negative* small_value_, which
  // exercises Impl(int64_t v)'s negative branch specifically.
  const BigInt negated_small = BigInt(0) - second_prime;
  REQUIRE(negated_small.is_small());
  REQUIRE(negated_small.to_string() == "-2305843009213693951");
  const BigInt negated_promoted = negated_small * second_prime;
  REQUIRE(negated_promoted.to_string() == "-5316911983139663487003542222693990401");

  // INT64_MIN specifically, since its magnitude (2^63) has no positive
  // int64_t representation - the constructor's magnitude computation must
  // use unsigned arithmetic to avoid UB here. Multiplying by 2 forces
  // overflow (and therefore promotion), since INT64_MIN * 2 doesn't fit
  // int64_t.
  const BigInt int64_min(std::numeric_limits<int64_t>::min());
  const BigInt int64_min_doubled = int64_min * BigInt(2);
  REQUIRE_FALSE(int64_min_doubled.is_small());
  REQUIRE(int64_min_doubled.to_string() == "-18446744073709551616");
}

TEST_CASE("BigInt promotes above int64_t range", "[numerica_core][big_int]") {
  const BigInt huge("100000000000000000000000000000"); // 10^29, far beyond int64
  REQUIRE_FALSE(huge.is_small());
  REQUIRE(huge.to_string() == "100000000000000000000000000000");

  const BigInt doubled = huge + huge;
  REQUIRE(doubled.to_string() == "200000000000000000000000000000");
}

TEST_CASE("BigInt::to_double converts both the small and promoted representations",
          "[numerica_core][big_int]") {
  REQUIRE(BigInt(42).to_double() == 42.0);
  REQUIRE(BigInt(-7).to_double() == -7.0);
  const BigInt huge("100000000000000000000000000000"); // 10^29
  REQUIRE(huge.to_double() == 1e29);
}

TEST_CASE("BigInt promotes exactly at the int64_t multiply overflow boundary",
          "[numerica_core][big_int]") {
  const BigInt max_i64("9223372036854775807");
  const BigInt result = max_i64 * BigInt(2);
  REQUIRE_FALSE(result.is_small());
  REQUIRE(result.to_string() == "18446744073709551614");
}

TEST_CASE("BigInt division and modulo by zero throw", "[numerica_core][big_int]") {
  const BigInt a(10);
  const BigInt zero(0);
  REQUIRE_THROWS_AS(a / zero, std::domain_error);
  REQUIRE_THROWS_AS(a % zero, std::domain_error);
}

TEST_CASE("BigInt rejects invalid decimal strings", "[numerica_core][big_int]") {
  REQUIRE_THROWS_AS(BigInt("not-a-number"), std::invalid_argument);
}

TEST_CASE("BigInt gcd and extended_gcd", "[numerica_core][big_int]") {
  const BigInt a(48);
  const BigInt b(18);
  REQUIRE(BigInt::gcd(a, b).to_string() == "6");

  auto [g, x, y] = BigInt::extended_gcd(a, b);
  REQUIRE(g.to_string() == "6");
  REQUIRE((a * x + b * y) == g);
}

TEST_CASE("BigInt property: addition is commutative and associative", "[numerica_core][big_int]") {
  auto value = GENERATE(take(20, random(-1000000, 1000000)));
  auto other = GENERATE(take(5, random(-1000000, 1000000)));
  const BigInt a(static_cast<int64_t>(value));
  const BigInt b(static_cast<int64_t>(other));
  const BigInt c(7);

  REQUIRE(a + b == b + a);
  REQUIRE((a + b) + c == a + (b + c));
}

TEST_CASE("BigInt property: multiplication is commutative and associative",
          "[numerica_core][big_int]") {
  auto value = GENERATE(take(20, random(-1000, 1000)));
  auto other = GENERATE(take(5, random(-1000, 1000)));
  const BigInt a(static_cast<int64_t>(value));
  const BigInt b(static_cast<int64_t>(other));
  const BigInt c(3);

  REQUIRE(a * b == b * a);
  REQUIRE((a * b) * c == a * (b * c));
}

// Baseline perf tracking, not a CI gate: run explicitly via
// `numerica_core_tests "[!benchmark]"` (hidden tag excludes it from the
// default ctest run).
TEST_CASE("BigInt multiply/gcd benchmarks at several bit widths",
          "[numerica_core][big_int][!benchmark]") {
  const BigInt small_a(123456789);
  const BigInt small_b(987654321);
  const BigInt big_a("123456789012345678901234567890123456789012345678901234567890");
  const BigInt big_b("987654321098765432109876543210987654321098765432109876543210");

  BENCHMARK("multiply, ~30 bits") {
    return small_a * small_b;
  };
  BENCHMARK("multiply, ~200 bits") {
    return big_a * big_b;
  };
  BENCHMARK("gcd, ~30 bits") {
    return BigInt::gcd(small_a, small_b);
  };
  BENCHMARK("gcd, ~200 bits") {
    return BigInt::gcd(big_a, big_b);
  };
}
