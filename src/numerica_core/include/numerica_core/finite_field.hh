#pragma once

#include <concepts>
#include <cstdint>
#include <stdexcept>

/// @file
/// @brief Finite field (Z/pZ) arithmetic parametrized over the modulus type.
namespace numerica_core {

/// @brief Constrains FiniteField's modulus/value representation to the
/// native unsigned integer widths this type supports.
template <typename T>
concept FiniteFieldValueType = std::same_as<T, std::uint32_t> || std::same_as<T, std::uint64_t>;

namespace detail {

/// @brief 64-bit-modulus multiply-mod, using a 128-bit intermediate product.
/// Falls back to a portable schoolbook 64x64->128 split when the compiler
/// doesn't provide a native 128-bit integer (e.g. MSVC).
/// @param a The first factor, < modulus.
/// @param b The second factor, < modulus.
/// @param modulus The field modulus.
/// @return `(a * b) % modulus`.
inline std::uint64_t mul_mod_u64(std::uint64_t a, std::uint64_t b, std::uint64_t modulus) {
// !defined(_MSC_VER): see big_int.cc's mul_overflows() for the full
// rationale - this MSVC toolset apparently defines __SIZEOF_INT128__ too,
// but its __int128 semantics aren't a documented, verifiable contract to
// trust here (found by poly_core's multi-prime CRT GCD test failing only
// on Windows). Force the portable fallback below unconditionally on MSVC.
#if defined(__SIZEOF_INT128__) && !defined(_MSC_VER)
  const unsigned __int128 product = static_cast<unsigned __int128>(a) * b;
  return static_cast<std::uint64_t>(product % modulus);
#else
  // Portable fallback: Russian-peasant multiplication mod modulus, avoiding
  // any 128-bit intermediate at the cost of up to 64 iterations. `x + y`
  // below must not overflow uint64_t for moduli near 2^64 - both operands
  // are already < modulus, so `x >= modulus - y` implies x + y >= modulus
  // without the addition itself ever exceeding UINT64_MAX.
  const auto add_mod = [modulus](std::uint64_t x, std::uint64_t y) -> std::uint64_t {
    if (x >= modulus - y) {
      return x - (modulus - y);
    }
    return x + y;
  };
  std::uint64_t result = 0;
  a %= modulus;
  while (b > 0) {
    if (b & 1U) {
      result = add_mod(result, a);
    }
    a = add_mod(a, a);
    b >>= 1U;
  }
  return result;
#endif
}

} // namespace detail

/// @brief An element of the finite field Z/pZ for a prime modulus p, stored
/// as a canonical residue in [0, p).
///
/// The modulus is carried per-value (not hoisted into a separate ring type
/// yet - that split happens in algebra_core's FiniteFieldRing<T>, M2).
/// Multiply-mod uses hardware division directly for u32 (a 64-bit
/// intermediate divided by a 32-bit modulus is already a single hardware
/// instruction) and a 128-bit-intermediate reduction for u64.
template <FiniteFieldValueType T> class FiniteField {
public:
  /// @brief The underlying unsigned integer representation.
  using ValueType = T;

  /// @brief Constructs the residue of @p value modulo @p modulus.
  /// @param modulus The field modulus. Must be > 1; primality is the
  ///        caller's responsibility (not checked, to keep construction O(1)).
  /// @param value The value to reduce modulo @p modulus.
  FiniteField(T modulus, T value) noexcept : modulus_(modulus), value_(value % modulus) {}

  /// @return The canonical residue, in [0, modulus()).
  [[nodiscard]] T value() const noexcept { return value_; }
  /// @return The field modulus.
  [[nodiscard]] T modulus() const noexcept { return modulus_; }

  /// @param other The right-hand operand.
  /// @return The sum of this value and @p other.
  [[nodiscard]] FiniteField operator+(const FiniteField& other) const {
    T sum = value_ + other.value_;
    if (sum >= modulus_ || sum < value_) { // sum < value_ catches T overflow wraparound
      sum -= modulus_;
    }
    return FiniteField(modulus_, sum);
  }

  /// @param other The right-hand operand.
  /// @return The difference of this value and @p other.
  [[nodiscard]] FiniteField operator-(const FiniteField& other) const {
    T diff = value_ - other.value_;
    if (value_ < other.value_) {
      diff += modulus_;
    }
    return FiniteField(modulus_, diff);
  }

  /// @param other The right-hand operand.
  /// @return The product of this value and @p other.
  [[nodiscard]] FiniteField operator*(const FiniteField& other) const {
    if constexpr (std::same_as<T, std::uint32_t>) {
      const std::uint64_t product = static_cast<std::uint64_t>(value_) * other.value_;
      return FiniteField(modulus_, static_cast<T>(product % modulus_));
    } else {
      return FiniteField(modulus_, detail::mul_mod_u64(value_, other.value_, modulus_));
    }
  }

  /// @return The negation of this value.
  [[nodiscard]] FiniteField operator-() const {
    return FiniteField(modulus_, value_ == 0 ? 0 : modulus_ - value_);
  }

  /// @brief Multiplicative inverse via Fermat's little theorem
  /// (value^(modulus-2) mod modulus). Requires the modulus to be prime;
  /// avoids the signed-overflow trap an extended-Euclid implementation
  /// would hit for moduli near the top of the u64 range.
  /// @return The multiplicative inverse of this value.
  /// @throws std::domain_error if this value is zero (never invertible).
  [[nodiscard]] FiniteField inv() const {
    if (value_ == 0) {
      throw std::domain_error("FiniteField: zero has no multiplicative inverse");
    }
    FiniteField base = *this;
    FiniteField result(modulus_, 1);
    T exponent = modulus_ - 2;
    while (exponent > 0) {
      if (exponent & 1U) {
        result = result * base;
      }
      base = base * base;
      exponent >>= 1U;
    }
    return result;
  }

  /// @param other The value to compare against.
  /// @return true if the two values have the same modulus and residue.
  [[nodiscard]] bool operator==(const FiniteField& other) const {
    return modulus_ == other.modulus_ && value_ == other.value_;
  }

private:
  T modulus_;
  T value_;
};

} // namespace numerica_core
