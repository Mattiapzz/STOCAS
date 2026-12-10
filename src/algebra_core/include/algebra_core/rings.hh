#pragma once

#include <utility>

#include <numerica_core/big_int.hh>
#include <numerica_core/finite_field.hh>
#include <numerica_core/rational.hh>

/// @file
/// @brief Ring-struct types wrapping numerica_core's exact number types,
/// satisfying algebra_core's concepts (concepts.hh).
namespace algebra_core {

/// @brief The ring of integers (numerica_core::BigInt), satisfying
/// EuclideanDomain via truncating division/remainder.
class IntegerRing {
public:
  /// @brief This ring's element type.
  using Element = numerica_core::BigInt;

  /// @return The additive identity, 0.
  [[nodiscard]] Element zero() const;
  /// @return The multiplicative identity, 1.
  [[nodiscard]] Element one() const;
  /// @param a The left operand.
  /// @param b The right operand.
  /// @return `a + b`.
  [[nodiscard]] Element add(const Element& a, const Element& b) const;
  /// @param a The left operand.
  /// @param b The right operand.
  /// @return `a - b`.
  [[nodiscard]] Element sub(const Element& a, const Element& b) const;
  /// @param a The left operand.
  /// @param b The right operand.
  /// @return `a * b`.
  [[nodiscard]] Element mul(const Element& a, const Element& b) const;
  /// @param a The value to negate.
  /// @return `-a`.
  [[nodiscard]] Element neg(const Element& a) const;

  /// @brief Truncating division: `{a / b, a % b}`.
  /// @param a The dividend.
  /// @param b The divisor.
  /// @return `{a / b, a % b}`.
  /// @throws std::domain_error if @p b is zero.
  [[nodiscard]] std::pair<Element, Element> div_rem(const Element& a, const Element& b) const;
};

/// @brief The field of rationals (numerica_core::Rational).
class RationalField {
public:
  /// @brief This field's element type.
  using Element = numerica_core::Rational;

  /// @return The additive identity, 0.
  [[nodiscard]] Element zero() const;
  /// @return The multiplicative identity, 1.
  [[nodiscard]] Element one() const;
  /// @param a The left operand.
  /// @param b The right operand.
  /// @return `a + b`.
  [[nodiscard]] Element add(const Element& a, const Element& b) const;
  /// @param a The left operand.
  /// @param b The right operand.
  /// @return `a - b`.
  [[nodiscard]] Element sub(const Element& a, const Element& b) const;
  /// @param a The left operand.
  /// @param b The right operand.
  /// @return `a * b`.
  [[nodiscard]] Element mul(const Element& a, const Element& b) const;
  /// @param a The value to negate.
  /// @return `-a`.
  [[nodiscard]] Element neg(const Element& a) const;

  /// @brief Multiplicative inverse of @p a.
  /// @param a The value to invert.
  /// @return The multiplicative inverse of @p a.
  /// @throws std::domain_error if @p a is zero.
  [[nodiscard]] Element inv(const Element& a) const;
};

/// @brief The finite field Z/pZ (numerica_core::FiniteField<T>), holding the
/// modulus once at the ring level rather than per-element.
///
/// Template (not declared/defined split across .hh/.cc) since it must be
/// instantiable for any FiniteFieldValueType T, matching the header-only
/// pattern already used by numerica_core::FiniteField itself.
template <numerica_core::FiniteFieldValueType T> class FiniteFieldRing {
public:
  /// @brief This field's element type.
  using Element = numerica_core::FiniteField<T>;

  /// @param modulus The field modulus. Must be prime; not checked here (see
  ///        numerica_core::FiniteField's constructor note).
  explicit FiniteFieldRing(T modulus) : modulus_(modulus) {}

  /// @return The additive identity, 0.
  [[nodiscard]] Element zero() const { return Element(modulus_, 0); }
  /// @return The multiplicative identity, 1.
  [[nodiscard]] Element one() const { return Element(modulus_, 1); }
  /// @param a The left operand.
  /// @param b The right operand.
  /// @return `a + b`.
  [[nodiscard]] Element add(const Element& a, const Element& b) const { return a + b; }
  /// @param a The left operand.
  /// @param b The right operand.
  /// @return `a - b`.
  [[nodiscard]] Element sub(const Element& a, const Element& b) const { return a - b; }
  /// @param a The left operand.
  /// @param b The right operand.
  /// @return `a * b`.
  [[nodiscard]] Element mul(const Element& a, const Element& b) const { return a * b; }
  /// @param a The value to negate.
  /// @return `-a`.
  [[nodiscard]] Element neg(const Element& a) const { return -a; }

  /// @param a The value to invert.
  /// @return The multiplicative inverse of @p a.
  /// @throws std::domain_error if @p a is zero.
  [[nodiscard]] Element inv(const Element& a) const { return a.inv(); }

  /// @brief Every field is trivially a Euclidean domain: division is always
  /// exact, so the remainder is always zero. Lets FiniteFieldRing<T> satisfy
  /// EuclideanDomain too (needed by generic_algorithms.hh's gcd/extended_gcd,
  /// which reduce to a single step - "gcd" is any nonzero associate - for
  /// any field).
  /// @param a The dividend.
  /// @param b The divisor.
  /// @return `{a / b, 0}` (the remainder is always exactly zero in a field).
  /// @throws std::domain_error if @p b is zero.
  [[nodiscard]] std::pair<Element, Element> div_rem(const Element& a, const Element& b) const {
    return {mul(a, inv(b)), zero()};
  }

private:
  T modulus_;
};

} // namespace algebra_core
