#include <cstdint>
#include <cstdlib>
#include <limits>
#include <stdexcept>

#include <gmp.h>
#include <numerica_core/big_int.hh>

namespace numerica_core {

namespace {

// GMP's mpz_set_si/mpz_set_ui/mpz_get_si family operate on the platform C
// `long` type, not int64_t - on LP64 (Linux/macOS) long is 64 bits, so an
// int64_t round-trips exactly, but on Windows' LLP64 model `long` is only
// 32 bits, silently truncating any value >= 2^32 (found by poly_core's
// multi-prime CRT GCD test: kMultivariateGcdPrimes' second prime, 2^61-1,
// got truncated to its low 32 bits on Windows, corrupting every BigInt
// built from it). mpz_import/mpz_export operate on raw bytes instead of
// `long`, independent of its width on any platform - used here for both
// directions instead.
void set_u64(mpz_t value, std::uint64_t magnitude) {
  mpz_import(value, 1, 1, sizeof(magnitude), 0, 0, &magnitude);
}

} // namespace

struct BigInt::Impl {
  mpz_t value;

  Impl() { mpz_init(value); }
  explicit Impl(int64_t v) {
    mpz_init(value);
    const bool negative = v < 0;
    // Computing the magnitude via unsigned arithmetic (rather than -v)
    // avoids UB/overflow for v == INT64_MIN, whose magnitude (2^63) has
    // no positive int64_t representation.
    const std::uint64_t magnitude =
        negative ? (~static_cast<std::uint64_t>(v) + 1) : static_cast<std::uint64_t>(v);
    set_u64(value, magnitude);
    if (negative) {
      mpz_neg(value, value);
    }
  }
  Impl(const Impl& other) {
    mpz_init(value);
    mpz_set(value, other.value);
  }
  ~Impl() { mpz_clear(value); }
};

namespace {

// Returns the value if it fits in int64_t, otherwise nullopt-like sentinel
// via the bool return.
bool fits_in_int64(const mpz_t value, int64_t* out) {
  if (mpz_sizeinbase(value, 2) > 64) {
    return false;
  }
  std::uint64_t magnitude = 0;
  std::size_t words_written = 0;
  mpz_export(&magnitude, &words_written, 1, sizeof(magnitude), 0, 0, value);
  const bool negative = mpz_sgn(value) < 0;
  constexpr std::uint64_t kInt64MinMagnitude = static_cast<std::uint64_t>(1) << 63;
  if (negative) {
    if (magnitude > kInt64MinMagnitude) {
      return false;
    }
    *out = magnitude == kInt64MinMagnitude ? std::numeric_limits<int64_t>::min()
                                           : -static_cast<int64_t>(magnitude);
  } else {
    if (magnitude > static_cast<std::uint64_t>(std::numeric_limits<int64_t>::max())) {
      return false;
    }
    *out = static_cast<int64_t>(magnitude);
  }
  return true;
}

} // namespace

BigInt::BigInt() noexcept = default;

BigInt::BigInt(int64_t value) noexcept : small_value_(value) {}

BigInt::BigInt(const std::string& decimal_string) {
  impl_ = std::make_unique<Impl>();
  if (mpz_set_str(impl_->value, decimal_string.c_str(), 10) != 0) {
    throw std::invalid_argument("BigInt: invalid base-10 string '" + decimal_string + "'");
  }
  is_small_ = false;
  int64_t small = 0;
  if (fits_in_int64(impl_->value, &small)) {
    is_small_ = true;
    small_value_ = small;
    impl_.reset();
  }
}

BigInt::BigInt(const BigInt& other) : is_small_(other.is_small_), small_value_(other.small_value_) {
  if (!is_small_) {
    impl_ = std::make_unique<Impl>(*other.impl_);
  }
}

BigInt::BigInt(BigInt&& other) noexcept
  : is_small_(other.is_small_), small_value_(other.small_value_), impl_(std::move(other.impl_)) {
  other.is_small_ = true;
  other.small_value_ = 0;
}

BigInt& BigInt::operator=(const BigInt& other) {
  if (this != &other) {
    is_small_ = other.is_small_;
    small_value_ = other.small_value_;
    impl_ = is_small_ ? nullptr : std::make_unique<Impl>(*other.impl_);
  }
  return *this;
}

BigInt& BigInt::operator=(BigInt&& other) noexcept {
  if (this != &other) {
    is_small_ = other.is_small_;
    small_value_ = other.small_value_;
    impl_ = std::move(other.impl_);
    other.is_small_ = true;
    other.small_value_ = 0;
  }
  return *this;
}

BigInt::~BigInt() = default;

bool BigInt::is_small() const noexcept {
  return is_small_;
}

void BigInt::promote_to_big() {
  if (!is_small_) {
    return;
  }
  impl_ = std::make_unique<Impl>(small_value_);
  is_small_ = false;
}

const BigInt::Impl& BigInt::big() const {
  // Callers must have promoted (or constructed as big) before calling this.
  return *impl_;
}

std::string BigInt::to_string() const {
  if (is_small_) {
    return std::to_string(small_value_);
  }
  char* c_str = mpz_get_str(nullptr, 10, big().value);
  std::string result(c_str);
  // NOLINTNEXTLINE(cppcoreguidelines-no-malloc) - GMP's own allocator contract
  std::free(c_str);
  return result;
}

double BigInt::to_double() const {
  if (is_small_) {
    return static_cast<double>(small_value_);
  }
  return mpz_get_d(big().value);
}

namespace {

// Detects int64_t add/sub/mul overflow without invoking UB, per operation.
bool add_overflows(int64_t a, int64_t b) {
  return (b > 0 && a > std::numeric_limits<int64_t>::max() - b) ||
         (b < 0 && a < std::numeric_limits<int64_t>::min() - b);
}

bool sub_overflows(int64_t a, int64_t b) {
  return (b < 0 && a > std::numeric_limits<int64_t>::max() + b) ||
         (b > 0 && a < std::numeric_limits<int64_t>::min() + b);
}

bool mul_overflows(int64_t a, int64_t b) {
  if (a == 0 || b == 0) {
    return false;
  }
#if defined(__SIZEOF_INT128__) && !defined(_MSC_VER)
  // Signed a * b can itself overflow int64_t, which is UB - a Release build's
  // optimizer is then free to assume it never happens and eliminate the
  // overflow check entirely. Widen to a 128-bit intermediate instead.
  //
  // !defined(_MSC_VER): found by poly_core's multi-prime CRT GCD test
  // failing only on Windows (MSVC) - this MSVC toolset apparently defines
  // __SIZEOF_INT128__ too (unlike every prior/real-world MSVC release,
  // which never supported __int128 at all), but without a documented,
  // verifiable specification for its __int128 semantics to audit against,
  // trusting it here is a liability, not a win: force the portable
  // fallback below - already verified correct by direct arithmetic
  // reasoning (see its own comment) - on MSVC unconditionally, regardless
  // of what this macro claims.
  const __int128 product = static_cast<__int128>(a) * static_cast<__int128>(b);
  return product < std::numeric_limits<int64_t>::min() ||
         product > std::numeric_limits<int64_t>::max();
#else
  // Portable fallback avoiding any signed-overflowing multiply: bound-check
  // via division before multiplying.
  if (a == std::numeric_limits<int64_t>::min()) {
    return b != 1;
  }
  if (b == std::numeric_limits<int64_t>::min()) {
    return a != 1;
  }
  const int64_t abs_a = a < 0 ? -a : a;
  const int64_t abs_b = b < 0 ? -b : b;
  return abs_a > std::numeric_limits<int64_t>::max() / abs_b;
#endif
}

} // namespace

BigInt BigInt::operator+(const BigInt& other) const {
  if (is_small_ && other.is_small_ && !add_overflows(small_value_, other.small_value_)) {
    return BigInt(small_value_ + other.small_value_);
  }
  BigInt lhs = *this;
  BigInt rhs = other;
  lhs.promote_to_big();
  rhs.promote_to_big();
  BigInt result;
  result.promote_to_big();
  mpz_add(result.impl_->value, lhs.impl_->value, rhs.impl_->value);
  int64_t small = 0;
  if (fits_in_int64(result.impl_->value, &small)) {
    result.is_small_ = true;
    result.small_value_ = small;
    result.impl_.reset();
  }
  return result;
}

BigInt BigInt::operator-(const BigInt& other) const {
  if (is_small_ && other.is_small_ && !sub_overflows(small_value_, other.small_value_)) {
    return BigInt(small_value_ - other.small_value_);
  }
  BigInt lhs = *this;
  BigInt rhs = other;
  lhs.promote_to_big();
  rhs.promote_to_big();
  BigInt result;
  result.promote_to_big();
  mpz_sub(result.impl_->value, lhs.impl_->value, rhs.impl_->value);
  int64_t small = 0;
  if (fits_in_int64(result.impl_->value, &small)) {
    result.is_small_ = true;
    result.small_value_ = small;
    result.impl_.reset();
  }
  return result;
}

BigInt BigInt::operator*(const BigInt& other) const {
  if (is_small_ && other.is_small_ && !mul_overflows(small_value_, other.small_value_)) {
    return BigInt(small_value_ * other.small_value_);
  }
  BigInt lhs = *this;
  BigInt rhs = other;
  lhs.promote_to_big();
  rhs.promote_to_big();
  BigInt result;
  result.promote_to_big();
  mpz_mul(result.impl_->value, lhs.impl_->value, rhs.impl_->value);
  int64_t small = 0;
  if (fits_in_int64(result.impl_->value, &small)) {
    result.is_small_ = true;
    result.small_value_ = small;
    result.impl_.reset();
  }
  return result;
}

BigInt BigInt::operator/(const BigInt& other) const {
  if (other == BigInt(0)) {
    throw std::domain_error("BigInt: division by zero");
  }
  if (is_small_ && other.is_small_ &&
      !(small_value_ == std::numeric_limits<int64_t>::min() && other.small_value_ == -1)) {
    return BigInt(small_value_ / other.small_value_);
  }
  BigInt lhs = *this;
  BigInt rhs = other;
  lhs.promote_to_big();
  rhs.promote_to_big();
  BigInt result;
  result.promote_to_big();
  mpz_tdiv_q(result.impl_->value, lhs.impl_->value, rhs.impl_->value);
  int64_t small = 0;
  if (fits_in_int64(result.impl_->value, &small)) {
    result.is_small_ = true;
    result.small_value_ = small;
    result.impl_.reset();
  }
  return result;
}

BigInt BigInt::operator%(const BigInt& other) const {
  if (other == BigInt(0)) {
    throw std::domain_error("BigInt: modulo by zero");
  }
  if (is_small_ && other.is_small_ &&
      !(small_value_ == std::numeric_limits<int64_t>::min() && other.small_value_ == -1)) {
    return BigInt(small_value_ % other.small_value_);
  }
  BigInt lhs = *this;
  BigInt rhs = other;
  lhs.promote_to_big();
  rhs.promote_to_big();
  BigInt result;
  result.promote_to_big();
  mpz_tdiv_r(result.impl_->value, lhs.impl_->value, rhs.impl_->value);
  int64_t small = 0;
  if (fits_in_int64(result.impl_->value, &small)) {
    result.is_small_ = true;
    result.small_value_ = small;
    result.impl_.reset();
  }
  return result;
}

BigInt BigInt::operator-() const {
  if (is_small_ && small_value_ != std::numeric_limits<int64_t>::min()) {
    return BigInt(-small_value_);
  }
  BigInt operand = *this;
  operand.promote_to_big();
  BigInt result;
  result.promote_to_big();
  mpz_neg(result.impl_->value, operand.impl_->value);
  int64_t small = 0;
  if (fits_in_int64(result.impl_->value, &small)) {
    result.is_small_ = true;
    result.small_value_ = small;
    result.impl_.reset();
  }
  return result;
}

bool BigInt::operator==(const BigInt& other) const {
  return (*this <=> other) == 0;
}

std::strong_ordering BigInt::operator<=>(const BigInt& other) const {
  if (is_small_ && other.is_small_) {
    return small_value_ <=> other.small_value_;
  }
  BigInt lhs = *this;
  BigInt rhs = other;
  lhs.promote_to_big();
  rhs.promote_to_big();
  const int cmp = mpz_cmp(lhs.impl_->value, rhs.impl_->value);
  if (cmp < 0) {
    return std::strong_ordering::less;
  }
  if (cmp > 0) {
    return std::strong_ordering::greater;
  }
  return std::strong_ordering::equal;
}

BigInt BigInt::gcd(const BigInt& a, const BigInt& b) {
  BigInt lhs = a;
  BigInt rhs = b;
  lhs.promote_to_big();
  rhs.promote_to_big();
  BigInt result;
  result.promote_to_big();
  mpz_gcd(result.impl_->value, lhs.impl_->value, rhs.impl_->value);
  int64_t small = 0;
  if (fits_in_int64(result.impl_->value, &small)) {
    result.is_small_ = true;
    result.small_value_ = small;
    result.impl_.reset();
  }
  return result;
}

std::tuple<BigInt, BigInt, BigInt> BigInt::extended_gcd(const BigInt& a, const BigInt& b) {
  BigInt lhs = a;
  BigInt rhs = b;
  lhs.promote_to_big();
  rhs.promote_to_big();
  BigInt g, x, y;
  g.promote_to_big();
  x.promote_to_big();
  y.promote_to_big();
  mpz_gcdext(g.impl_->value, x.impl_->value, y.impl_->value, lhs.impl_->value, rhs.impl_->value);

  auto shrink = [](BigInt& v) {
    int64_t small = 0;
    if (fits_in_int64(v.impl_->value, &small)) {
      v.is_small_ = true;
      v.small_value_ = small;
      v.impl_.reset();
    }
  };
  shrink(g);
  shrink(x);
  shrink(y);
  return {g, x, y};
}

} // namespace numerica_core
