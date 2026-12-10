#pragma once

#include <compare>
#include <memory>
#include <string>

/// @file
/// @brief Native double (F64) and arbitrary-precision (Float, MPFR-backed)
/// floating-point types behind a common set of operations.
namespace numerica_core {

/// @brief Native double-precision float, wrapped to present the same
/// operation set as Float so both can be used interchangeably by generic
/// code (e.g. ErrorPropagatingFloat<F>).
class F64 {
public:
  /// @brief Constructs a zero-valued F64.
  F64() noexcept : value_(0.0) {}
  /// @brief Constructs from a native double.
  /// @param value The underlying double value.
  F64(double value) noexcept : value_(value) {} // NOLINT(google-explicit-constructor)

  /// @return The underlying double value.
  [[nodiscard]] double value() const noexcept { return value_; }

  /// @brief Native double addition.
  /// @param other The right-hand operand.
  /// @return The sum of this value and @p other.
  [[nodiscard]] F64 operator+(const F64& other) const { return F64(value_ + other.value_); }
  /// @brief Native double subtraction.
  /// @param other The right-hand operand.
  /// @return The difference of this value and @p other.
  [[nodiscard]] F64 operator-(const F64& other) const { return F64(value_ - other.value_); }
  /// @brief Native double multiplication.
  /// @param other The right-hand operand.
  /// @return The product of this value and @p other.
  [[nodiscard]] F64 operator*(const F64& other) const { return F64(value_ * other.value_); }
  /// @brief Native double division.
  /// @param other The right-hand operand.
  /// @return The quotient of this value and @p other.
  [[nodiscard]] F64 operator/(const F64& other) const { return F64(value_ / other.value_); }
  /// @brief Negation.
  /// @return The negation of this value.
  [[nodiscard]] F64 operator-() const { return F64(-value_); }

  /// @brief Equality comparison.
  /// @param other The value to compare against.
  /// @return true if the two values are equal.
  [[nodiscard]] bool operator==(const F64& other) const { return value_ == other.value_; }
  /// @brief Three-way comparison.
  /// @param other The value to compare against.
  /// @return The ordering between this value and @p other.
  [[nodiscard]] auto operator<=>(const F64& other) const { return value_ <=> other.value_; }

  /// @return The underlying value as a double (identity for F64).
  [[nodiscard]] double to_double() const { return value_; }
  /// @return The decimal string representation of this value.
  [[nodiscard]] std::string to_string() const;

  /// @param x The exponent.
  /// @return e raised to the power @p x.
  [[nodiscard]] static F64 exp(const F64& x);
  /// @brief exp(x) - 1, computed without catastrophic cancellation for
  /// small |x| (delegates to std::expm1).
  /// @param x The argument.
  /// @return exp(x) - 1.
  [[nodiscard]] static F64 expm1(const F64& x);
  /// @param x The argument.
  /// @return The natural logarithm of @p x.
  [[nodiscard]] static F64 log(const F64& x);
  /// @param x The argument, in radians.
  /// @return The sine of @p x.
  [[nodiscard]] static F64 sin(const F64& x);
  /// @param x The argument, in radians.
  /// @return The cosine of @p x.
  [[nodiscard]] static F64 cos(const F64& x);

private:
  double value_;
};

/// @brief Arbitrary-precision floating point, backed by MPFR.
class Float {
public:
  /// @brief Default working precision, in bits, used when none is given.
  static constexpr unsigned kDefaultPrecisionBits = 256;

  /// @brief Constructs a zero-valued Float at @p precision_bits.
  /// @param precision_bits The working precision, in bits.
  explicit Float(unsigned precision_bits = kDefaultPrecisionBits);

  /// @brief Constructs from a native double at @p precision_bits.
  /// @param value The initial value.
  /// @param precision_bits The working precision, in bits.
  Float(double value, unsigned precision_bits = kDefaultPrecisionBits);

  /// @brief Copy-constructs, preserving @p other's precision.
  /// @param other The value to copy.
  Float(const Float& other);
  /// @brief Move-constructs, leaving @p other in a valid but unspecified state.
  /// @param other The value to move from.
  Float(Float&& other) noexcept;
  /// @brief Copy-assigns, preserving @p other's precision.
  /// @param other The value to copy.
  /// @return A reference to this object.
  Float& operator=(const Float& other);
  /// @brief Move-assigns, leaving @p other in a valid but unspecified state.
  /// @param other The value to move from.
  /// @return A reference to this object.
  Float& operator=(Float&& other) noexcept;
  /// @brief Releases the underlying MPFR state.
  ~Float();

  /// @return The precision, in bits, this value was constructed with.
  [[nodiscard]] unsigned precision_bits() const noexcept;

  /// @brief Arbitrary-precision addition.
  /// @param other The right-hand operand.
  /// @return The sum of this value and @p other.
  [[nodiscard]] Float operator+(const Float& other) const;
  /// @brief Arbitrary-precision subtraction.
  /// @param other The right-hand operand.
  /// @return The difference of this value and @p other.
  [[nodiscard]] Float operator-(const Float& other) const;
  /// @brief Arbitrary-precision multiplication.
  /// @param other The right-hand operand.
  /// @return The product of this value and @p other.
  [[nodiscard]] Float operator*(const Float& other) const;
  /// @brief Arbitrary-precision division.
  /// @param other The right-hand operand.
  /// @return The quotient of this value and @p other.
  [[nodiscard]] Float operator/(const Float& other) const;
  /// @brief Negation.
  /// @return The negation of this value.
  [[nodiscard]] Float operator-() const;

  /// @brief Equality comparison.
  /// @param other The value to compare against.
  /// @return true if the two values are equal.
  [[nodiscard]] bool operator==(const Float& other) const;
  /// @brief Three-way comparison.
  /// @param other The value to compare against.
  /// @return The ordering between this value and @p other.
  [[nodiscard]] std::strong_ordering operator<=>(const Float& other) const;

  /// @return This value rounded to the nearest representable `double`.
  [[nodiscard]] double to_double() const;
  /// @param significant_digits The minimum number of significant decimal digits.
  /// @return A decimal string with at least @p significant_digits digits.
  [[nodiscard]] std::string to_string(unsigned significant_digits = 20) const;

  /// @param x The exponent.
  /// @return e raised to the power @p x.
  [[nodiscard]] static Float exp(const Float& x);
  /// @brief exp(x) - 1, computed via MPFR's mpfr_expm1 - accurate for small
  /// |x| where naive exp(x) - 1 suffers catastrophic cancellation.
  /// @param x The argument.
  /// @return exp(x) - 1.
  [[nodiscard]] static Float expm1(const Float& x);
  /// @param x The argument.
  /// @return The natural logarithm of @p x.
  [[nodiscard]] static Float log(const Float& x);
  /// @param x The argument, in radians.
  /// @return The sine of @p x.
  [[nodiscard]] static Float sin(const Float& x);
  /// @param x The argument, in radians.
  /// @return The cosine of @p x.
  [[nodiscard]] static Float cos(const Float& x);

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace numerica_core
