#pragma once

#include <compare>
#include <cstdint>
#include <memory>
#include <string>
#include <tuple>

/// @file
/// @brief Arbitrary-precision integer type with a small-int fast path.
namespace numerica_core {

/// @brief Arbitrary-precision signed integer.
///
/// Values that fit in an `int64_t` are stored inline with no heap
/// allocation or GMP involvement (the "small-int fast path"). Values
/// outside that range are promoted transparently to a GMP-backed `mpz_t`.
/// This promotion is an implementation detail invisible to callers.
class BigInt {
public:
  /// @brief Constructs a zero-valued BigInt.
  BigInt() noexcept;

  /// @brief Constructs from a native 64-bit integer (small-int fast path).
  /// @param value The integer value.
  BigInt(int64_t value) noexcept; // NOLINT(google-explicit-constructor)

  /// @brief Parses a base-10 string into a BigInt.
  /// @param decimal_string A string of the form `-?[0-9]+`.
  /// @throws std::invalid_argument if @p decimal_string is not a valid
  ///         base-10 integer literal.
  explicit BigInt(const std::string& decimal_string);

  /// @param other The value to copy.
  BigInt(const BigInt& other);
  /// @param other The value to move from.
  BigInt(BigInt&& other) noexcept;
  /// @param other The value to copy.
  /// @return A reference to this object.
  BigInt& operator=(const BigInt& other);
  /// @param other The value to move from.
  /// @return A reference to this object.
  BigInt& operator=(BigInt&& other) noexcept;
  ~BigInt();

  /// @return true if the value fits in the inline int64_t representation
  ///         (i.e. no GMP promotion has occurred).
  [[nodiscard]] bool is_small() const noexcept;

  /// @return The base-10 string representation of this value.
  [[nodiscard]] std::string to_string() const;

  /// @return This value rounded to the nearest representable `double`
  ///         (ties to even), for interop with floating-point code (e.g.
  ///         `calculus_core`'s series-expansion automatic-differentiation
  ///         path) - not exact for values outside a double's ~15-17
  ///         significant decimal digits.
  [[nodiscard]] double to_double() const;

  /// @param other The right-hand operand.
  /// @return The sum of this value and @p other.
  [[nodiscard]] BigInt operator+(const BigInt& other) const;
  /// @param other The right-hand operand.
  /// @return The difference of this value and @p other.
  [[nodiscard]] BigInt operator-(const BigInt& other) const;
  /// @param other The right-hand operand.
  /// @return The product of this value and @p other.
  [[nodiscard]] BigInt operator*(const BigInt& other) const;

  /// @brief Truncating (toward-zero) division.
  /// @param other The divisor.
  /// @return The quotient, truncated toward zero.
  /// @throws std::domain_error if @p other is zero.
  [[nodiscard]] BigInt operator/(const BigInt& other) const;

  /// @brief Remainder of truncating division (same sign as the dividend).
  /// @param other The divisor.
  /// @return The remainder of truncating division.
  /// @throws std::domain_error if @p other is zero.
  [[nodiscard]] BigInt operator%(const BigInt& other) const;

  /// @return The negation of this value.
  [[nodiscard]] BigInt operator-() const;

  /// @param other The value to compare against.
  /// @return true if the two values are equal.
  [[nodiscard]] bool operator==(const BigInt& other) const;
  /// @param other The value to compare against.
  /// @return The ordering between this value and @p other.
  [[nodiscard]] std::strong_ordering operator<=>(const BigInt& other) const;

  /// @param a The first value.
  /// @param b The second value.
  /// @return The greatest common divisor of |a| and |b| (always non-negative).
  [[nodiscard]] static BigInt gcd(const BigInt& a, const BigInt& b);

  /// @brief Extended Euclidean algorithm.
  /// @param a The first value.
  /// @param b The second value.
  /// @return {g, x, y} such that a*x + b*y == g == gcd(a, b).
  [[nodiscard]] static std::tuple<BigInt, BigInt, BigInt> extended_gcd(const BigInt& a,
                                                                       const BigInt& b);

private:
  struct Impl;

  // Small-int fast path: no allocation, no GMP call, when the value fits.
  bool is_small_ = true;
  int64_t small_value_ = 0;

  // Populated only once promoted above the int64_t range.
  std::unique_ptr<Impl> impl_;

  void promote_to_big();
  [[nodiscard]] const Impl& big() const;
};

} // namespace numerica_core
