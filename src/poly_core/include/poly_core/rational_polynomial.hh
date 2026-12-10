#pragma once

#include <utility>
#include <vector>

#include <algebra_core/rings.hh>
#include <poly_core/polynomial.hh>
#include <symbol_table/symbol.hh>

/// @file
/// @brief `RationalPolynomial` (M4-T4): a ratio of two
/// `MultivariatePolynomial<algebra_core::RationalField>`s, automatically
/// reduced to lowest terms via poly_core::rational_multivariate_gcd
/// (M4-T2) - reusing the project's own reconstruction-based GCD rather than
/// introducing a second GCD path. `RationalPolynomialField` wraps it as a
/// ring-struct satisfying algebra_core::Field (and, trivially,
/// EuclideanDomain - every field is one), per algebra_core's established
/// pattern (see algebra_core/rings.hh's `FiniteFieldRing<T>`).
namespace poly_core {

/// @brief A multivariate polynomial over `algebra_core::RationalField`, used
/// as the numerator/denominator representation inside `RationalPolynomial`.
using RationalPoly = MultivariatePolynomial<algebra_core::RationalField>;

/// @brief A rational function `numerator() / denominator()` over ℚ, always
/// kept in lowest terms: `gcd(numerator(), denominator()) == 1` and
/// `denominator()` is monic (leading coefficient 1). Two `RationalPolynomial`s
/// are equal iff their canonical (reduced) forms are structurally equal -
/// meaningful because reduction is deterministic (poly_core's GCD pipeline
/// uses no randomness, unlike factorization.hh's Cantor-Zassenhaus step).
class RationalPolynomial {
public:
  /// @brief Builds and reduces @p numerator / @p denominator to lowest
  /// terms.
  /// @param field The rational field used for coefficient arithmetic.
  /// @param numerator The numerator polynomial.
  /// @param denominator The denominator polynomial.
  /// @throws std::invalid_argument if @p numerator and @p denominator don't
  ///         share the same variable list.
  /// @throws std::domain_error if @p denominator is the zero polynomial.
  RationalPolynomial(const algebra_core::RationalField& field,
                     RationalPoly numerator,
                     RationalPoly denominator);

  /// @brief Builds `numerator / 1`.
  /// @param field The rational field used for coefficient arithmetic.
  /// @param numerator The polynomial to embed as a rational function.
  /// @return The rational function `numerator / 1`.
  [[nodiscard]] static RationalPolynomial from_polynomial(const algebra_core::RationalField& field,
                                                          RationalPoly numerator);

  /// @return The numerator of the reduced rational function.
  [[nodiscard]] const RationalPoly& numerator() const noexcept { return numerator_; }
  /// @return The denominator of the reduced rational function (monic).
  [[nodiscard]] const RationalPoly& denominator() const noexcept { return denominator_; }
  /// @return The variable list shared by numerator() and denominator().
  [[nodiscard]] const std::vector<symbol_table::Symbol>& variables() const noexcept {
    return numerator_.variables();
  }

  /// @return Whether this rational function is the zero function.
  [[nodiscard]] bool is_zero() const noexcept { return numerator_.is_zero(); }

  /// @brief Structural equality of the canonical (reduced) forms.
  /// @param other The rational function to compare against.
  /// @return True iff @p other has the same reduced numerator/denominator.
  [[nodiscard]] bool operator==(const RationalPolynomial& other) const;

  /// @brief Adds two rational functions, reducing the result to lowest terms.
  /// @param other The rational function to add.
  /// @return The sum `*this + other`.
  [[nodiscard]] RationalPolynomial operator+(const RationalPolynomial& other) const;
  /// @brief Subtracts two rational functions, reducing the result to lowest
  /// terms.
  /// @param other The rational function to subtract.
  /// @return The difference `*this - other`.
  [[nodiscard]] RationalPolynomial operator-(const RationalPolynomial& other) const;
  /// @brief Multiplies two rational functions, reducing the result to
  /// lowest terms.
  /// @param other The rational function to multiply by.
  /// @return The product `*this * other`.
  [[nodiscard]] RationalPolynomial operator*(const RationalPolynomial& other) const;

  /// @brief Divides two rational functions, reducing the result to lowest
  /// terms.
  /// @param other The rational function to divide by.
  /// @return The quotient `*this / other`.
  /// @throws std::domain_error if @p other is zero.
  [[nodiscard]] RationalPolynomial operator/(const RationalPolynomial& other) const;

  /// @brief Negates the numerator, leaving the denominator unchanged.
  /// @return The additive inverse `-(*this)`.
  [[nodiscard]] RationalPolynomial operator-() const;

private:
  const algebra_core::RationalField* field_;
  RationalPoly numerator_;
  RationalPoly denominator_;

  // Used internally where the mathematics guarantees the invariant already
  // holds (denominator == 1, or negating the numerator of an already-
  // reduced value) - skips a redundant GCD computation rather than being a
  // trust-me shortcut.
  struct AlreadyReduced {};
  RationalPolynomial(const algebra_core::RationalField& field,
                     RationalPoly numerator,
                     RationalPoly denominator,
                     AlreadyReduced) noexcept
    : field_(&field), numerator_(std::move(numerator)), denominator_(std::move(denominator)) {}
};

/// @brief Ring-struct wrapper making `RationalPolynomial` satisfy
/// `algebra_core::Field` (and, trivially, `EuclideanDomain`).
class RationalPolynomialField {
public:
  /// @brief The element type this ring-struct operates on.
  using Element = RationalPolynomial;

  /// @param field The rational field used for coefficient arithmetic.
  /// @param variables The ordered variable list every Element is defined over.
  RationalPolynomialField(const algebra_core::RationalField& field,
                          std::vector<symbol_table::Symbol> variables);

  /// @return The additive identity (the zero rational function).
  [[nodiscard]] Element zero() const;
  /// @return The multiplicative identity (`1`, as a rational function).
  [[nodiscard]] Element one() const;
  /// @param a The left-hand operand.
  /// @param b The right-hand operand.
  /// @return `a + b`.
  [[nodiscard]] Element add(const Element& a, const Element& b) const { return a + b; }
  /// @param a The left-hand operand.
  /// @param b The right-hand operand.
  /// @return `a - b`.
  [[nodiscard]] Element sub(const Element& a, const Element& b) const { return a - b; }
  /// @param a The left-hand operand.
  /// @param b The right-hand operand.
  /// @return `a * b`.
  [[nodiscard]] Element mul(const Element& a, const Element& b) const { return a * b; }
  /// @param a The value to negate.
  /// @return `-a`.
  [[nodiscard]] Element neg(const Element& a) const { return -a; }

  /// @param a The value to invert.
  /// @return The multiplicative inverse of @p a.
  /// @throws std::domain_error if @p a is zero.
  [[nodiscard]] Element inv(const Element& a) const;

  /// @brief Every field is trivially a Euclidean domain: division is
  /// always exact, so the remainder is always zero - same rationale as
  /// `FiniteFieldRing<T>::div_rem`.
  /// @param a The dividend.
  /// @param b The divisor.
  /// @return `{a / b, zero()}`.
  /// @throws std::domain_error if @p b is zero.
  [[nodiscard]] std::pair<Element, Element> div_rem(const Element& a, const Element& b) const {
    return {mul(a, inv(b)), zero()};
  }

private:
  const algebra_core::RationalField* field_;
  std::vector<symbol_table::Symbol> variables_;
};

} // namespace poly_core
