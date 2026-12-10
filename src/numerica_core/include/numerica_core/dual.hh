#pragma once

#include <concepts>
#include <utility>

/// @file
/// @brief Forward-mode automatic differentiation number types.
namespace numerica_core {

/// @brief Constrains Dual<F>/HyperDual<F, Order> to scalar types providing
/// the arithmetic and transcendental operations forward-mode AD needs.
/// Both F64 and Float (numerica_core/float_types.hh) satisfy this.
template <typename F>
concept DualScalar = requires(const F& a, const F& b) {
  { a + b } -> std::same_as<F>;
  { a - b } -> std::same_as<F>;
  { a * b } -> std::same_as<F>;
  { a / b } -> std::same_as<F>;
  { F::exp(a) } -> std::same_as<F>;
  { F::log(a) } -> std::same_as<F>;
} && std::constructible_from<F, double>;

/// @brief `DualScalar` plus `sin`/`cos`, needed by `HyperDual<F,
/// Order>::sin()`/`cos()` (and hence `calculus_core`'s series expansion of
/// trig functions). Kept separate from `DualScalar` rather than folded
/// into it, so a scalar type without `sin`/`cos` can still be used for
/// every other `Dual`/`HyperDual` operation.
template <typename F>
concept TrigDualScalar = DualScalar<F> && requires(const F& a) {
  { F::sin(a) } -> std::same_as<F>;
  { F::cos(a) } -> std::same_as<F>;
};

/// @brief A dual number a + b*epsilon (epsilon^2 == 0), carrying a value and
/// its first derivative through arithmetic via the chain rule.
template <DualScalar F> class Dual {
public:
  /// @param value The value component.
  /// @param derivative The derivative component.
  Dual(F value, F derivative) noexcept
    : value_(std::move(value)), derivative_(std::move(derivative)) {}

  /// @brief An independent variable: derivative 1 with respect to itself.
  /// @param value The value to differentiate with respect to.
  /// @return A Dual with the given value and derivative 1.
  [[nodiscard]] static Dual variable(F value) { return Dual(std::move(value), F(1.0)); }

  /// @brief A constant: derivative 0.
  /// @param value The constant's value.
  /// @return A Dual with the given value and derivative 0.
  [[nodiscard]] static Dual constant(F value) { return Dual(std::move(value), F(0.0)); }

  /// @return The value component.
  [[nodiscard]] const F& value() const noexcept { return value_; }
  /// @return The derivative component.
  [[nodiscard]] const F& derivative() const noexcept { return derivative_; }

  /// @param other The right-hand operand.
  /// @return The sum of this value and @p other, via the sum rule.
  [[nodiscard]] Dual operator+(const Dual& other) const {
    return Dual(value_ + other.value_, derivative_ + other.derivative_);
  }

  /// @param other The right-hand operand.
  /// @return The difference of this value and @p other, via the difference rule.
  [[nodiscard]] Dual operator-(const Dual& other) const {
    return Dual(value_ - other.value_, derivative_ - other.derivative_);
  }

  /// @param other The right-hand operand.
  /// @return The product of this value and @p other, via the product rule.
  [[nodiscard]] Dual operator*(const Dual& other) const {
    return Dual(value_ * other.value_, derivative_ * other.value_ + value_ * other.derivative_);
  }

  /// @param other The right-hand operand.
  /// @return The quotient of this value and @p other, via the quotient rule.
  [[nodiscard]] Dual operator/(const Dual& other) const {
    return Dual(value_ / other.value_,
                (derivative_ * other.value_ - value_ * other.derivative_) /
                    (other.value_ * other.value_));
  }

  /// @return The negation of this value.
  [[nodiscard]] Dual operator-() const { return Dual(-value_, -derivative_); }

  /// @param x The argument.
  /// @return exp(x), with the derivative propagated via `d/dx exp(x) = exp(x)`.
  [[nodiscard]] static Dual exp(const Dual& x) {
    const F exp_value = F::exp(x.value_);
    return Dual(exp_value, exp_value * x.derivative_);
  }

  /// @param x The argument.
  /// @return log(x), with the derivative propagated via `d/dx log(x) = 1/x`.
  [[nodiscard]] static Dual log(const Dual& x) {
    return Dual(F::log(x.value_), x.derivative_ / x.value_);
  }

private:
  F value_;
  F derivative_;
};

} // namespace numerica_core
