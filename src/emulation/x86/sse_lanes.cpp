// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SSE's and SSE2's lanes, from Intel's SDM (vol. 1, chapters 4, 10 and 11,
// and vol. 2's instructions). A float's result is worked out in doubles,
// whose sums, products, quotients and square roots of floats round to the
// float a float operation gives. A double's is the host's double, rounded
// to nearest by IEEE 754, with what it lost exactly (by FMA, or Knuth's
// two-sum), which settles the directed modes and underflow. The rounding
// modes, the flags, flush to zero, denormals as zero and x86's NaN rules
// are written out, so a result is the same on any host.

#include "emulation/x86/sse_lanes.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace reluva::x86 {

namespace {

// A float's or a double's fields, by its bits' type.
template<typename T>
struct Format;

template<>
struct Format<uint32_t> {
    static constexpr uint32_t kSign = 0x80000000u;
    static constexpr uint32_t kQuiet = 0x00400000u;
    static constexpr uint32_t kInfinity = 0x7f800000u;
    static constexpr uint32_t kFraction = 0x007fffffu;
    static constexpr uint32_t kDefaultNan = 0xffc00000u; // the "QNaN floating-point indefinite"
    using Value = float;
};

template<>
struct Format<uint64_t> {
    static constexpr uint64_t kSign = 0x8000000000000000ull;
    static constexpr uint64_t kQuiet = 0x0008000000000000ull;
    static constexpr uint64_t kInfinity = 0x7ff0000000000000ull;
    static constexpr uint64_t kFraction = 0x000fffffffffffffull;
    static constexpr uint64_t kDefaultNan = 0xfff8000000000000ull;
    using Value = double;
};

constexpr uint32_t kSign = Format<uint32_t>::kSign;
constexpr uint32_t kInfinity = Format<uint32_t>::kInfinity;
constexpr uint64_t kSign64 = Format<uint64_t>::kSign;
constexpr uint64_t kInfinity64 = Format<uint64_t>::kInfinity;
constexpr uint32_t kIntegerIndefinite = 0x80000000u; // what a conversion out of range gives

template<typename T>
typename Format<T>::Value valueOf(T b) {
    typename Format<T>::Value v;
    std::memcpy(&v, &b, sizeof b);
    return v;
}

uint32_t bitsOf(float f) {
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

uint64_t bitsOf(double d) {
    uint64_t b;
    std::memcpy(&b, &d, 8);
    return b;
}

template<typename T>
bool isNan(T b) {
    return (b & ~Format<T>::kSign) > Format<T>::kInfinity;
}

template<typename T>
bool isSignaling(T b) {
    return isNan(b) && !(b & Format<T>::kQuiet);
}

template<typename T>
bool isInfinite(T b) {
    return (b & ~Format<T>::kSign) == Format<T>::kInfinity;
}

template<typename T>
bool isZero(T b) {
    return !(b & ~Format<T>::kSign);
}

template<typename T>
bool isDenormal(T b) {
    return !(b & Format<T>::kInfinity) && (b & Format<T>::kFraction);
}

int signOf(double v) {
    return v > 0 ? 1 : v < 0 ? -1 : 0;
}

// The next float toward +infinity; from -infinity the lowest finite one.
uint32_t nextUp(uint32_t b) {
    if (b == kSign) // -0
        return 1;
    if (b == (kSign | kInfinity))
        return 0xff7fffffu;
    return (b & kSign) ? b - 1 : b + 1;
}

uint32_t nextDown(uint32_t b) {
    return nextUp(b ^ kSign) ^ kSign;
}

// An integer by MXCSR's rounding mode (0 nearest, ties to even; 1 down; 2
// up; 3 toward zero).
double roundToInteger(double v, int mode) {
    switch (mode) {
    case 0: {
        const double below = std::floor(v);
        const double over = v - below;
        if (over > 0.5 || (over == 0.5 && std::fmod(below, 2.0) != 0.0))
            return below + 1;
        return below;
    }
    case 1:
        return std::floor(v);
    case 2:
        return std::ceil(v);
    default:
        return std::trunc(v);
    }
}

// How a magnitude is rounded: to nearest, toward zero, or away.
enum class Way : uint8_t { kNearest, kDown, kUp };

// The multiple of g (a power of two) that the exact value hi + lo > 0
// rounds to, hi being the double nearest that value; whether it's
// inexact. A rounded sum of two doubles has the exact sum's sign, and is
// 0 only if that is, which is what the comparisons rest on.
double toGrid(double hi, double lo, double g, Way way, bool &inexact) {
    double base = std::floor(hi / g) * g;
    double d = hi - base;
    if (d + lo < 0) {
        base -= g;
        d += g;
    }
    inexact = d + lo != 0;
    if (!inexact || way == Way::kDown)
        return base;
    if (way == Way::kUp)
        return base + g;
    const double half = (d - g / 2) + lo;
    if (half > 0 || (half == 0 && std::fmod(base / g, 2.0) != 0))
        return base + g;
    return base;
}

// A finite nonzero double scaled to [1, 2), by 2^-exponent.
double scaled(double v, int &exponent) {
    exponent = std::ilogb(v);
    return std::scalbn(v, -exponent);
}

} // namespace

template<typename T>
bool SseLanes::nanResult(T a, T b, T &out) {
    // The NaN quieted, the first source's (the destination's) if both are
    // (SDM vol. 1, table 4-7); IE for a signaling one. A NaN goes before
    // any other exception.
    if (!isNan(a) && !isNan(b))
        return false;
    if (isSignaling(a) || isSignaling(b))
        flags |= kMxcsrIe;
    out = (isNan(a) ? a : b) | Format<T>::kQuiet;
    return true;
}

template<typename T>
T SseLanes::invalid() {
    flags |= kMxcsrIe;
    return Format<T>::kDefaultNan;
}

uint32_t SseLanes::in(uint32_t b) {
    if (isDenormal(b)) {
        if (mxcsr & kMxcsrDaz)
            return b & kSign;
        flags |= kMxcsrDe;
    }
    return b;
}

uint64_t SseLanes::in(uint64_t b) {
    if (isDenormal(b)) {
        if (mxcsr & kMxcsrDaz)
            return b & kSign64;
        flags |= kMxcsrDe;
    }
    return b;
}

// f moved one float by the mode, for an exact value `s` above (1) or below
// (-1) it.
uint32_t SseLanes::directed(uint32_t f, int s) const {
    const int m = mode();
    const bool negative = f & kSign;
    if (s < 0 && (m == 1 || (m == 3 && !negative)))
        return nextDown(f);
    if (s > 0 && (m == 2 || (m == 3 && negative)))
        return nextUp(f);
    return f;
}

// The float for an exact result of which `approx` is the double nearest,
// `above(f)` saying whether the exact result is above (1), below (-1) or at
// (0) the float f. The flags are a result's: PE, OE, UE (tininess after
// rounding, as x86 detects it) and flush to zero.
template<typename Above>
uint32_t SseLanes::roundFloat(double approx, Above above) {
    uint32_t f = bitsOf(float(approx)); // nearest: rounding twice gives the same
    const int s = above(double(valueOf(f)));
    f = directed(f, s);
    if (s)
        flags |= kMxcsrPe;
    const uint32_t magnitude = f & ~kSign;
    if (magnitude == kInfinity || (magnitude == 0x7f7fffffu && std::fabs(approx) >= 0x1p128))
        flags |= kMxcsrOe | kMxcsrPe;
    bool tiny = magnitude < 0x00800000u && (magnitude || s);
    if (magnitude == 0x00800000u && std::fabs(approx) < 0x1p-126) {
        // Rounded to the smallest normal: tiny if, rounded with an exponent
        // unbounded, it would be below it.
        const uint32_t scaledUp = bitsOf(float(approx * 0x1p64));
        const uint32_t unbounded = directed(scaledUp, above(double(valueOf(scaledUp)) * 0x1p-64));
        tiny = (unbounded & ~kSign) < 0x20800000u; // 2^-62, 2^-126 scaled
    }
    if (tiny) {
        const bool masked = mxcsr & (kMxcsrUe << 7);
        if (masked && (mxcsr & kMxcsrFz)) {
            flags |= kMxcsrUe | kMxcsrPe;
            return f & kSign;
        }
        if (s || !masked)
            flags |= kMxcsrUe;
    }
    return f;
}

// A result too large: infinity, or the largest double toward zero.
uint64_t SseLanes::overflowDouble(bool negative) {
    flags |= kMxcsrOe | kMxcsrPe;
    const int m = mode();
    const bool towardZero = m == 3 || (m == 1 && !negative) || (m == 2 && negative);
    return (negative ? kSign64 : 0) | (towardZero ? 0x7fefffffffffffffull : kInfinity64);
}

// The double for the exact result (hi + lo) * 2^scale, hi nonzero, finite
// and the double nearest hi + lo, with a result's flags as roundFloat's.
uint64_t SseLanes::roundDouble(double hi, double lo, int scale) {
    const bool negative = hi < 0;
    if (negative) {
        hi = -hi;
        lo = -lo;
    }
    const int m = mode();
    const Way way = m == 0 ? Way::kNearest : m == 3 || (m == 1) != negative ? Way::kDown : Way::kUp;
    const uint64_t sign = negative ? kSign64 : 0;
    const int e = std::ilogb(hi);
    if (e + scale < -1080) { // far below the smallest denormal, 2^-1074
        flags |= kMxcsrPe;
        const bool masked = mxcsr & (kMxcsrUe << 7);
        flags |= kMxcsrUe;
        if (masked && (mxcsr & kMxcsrFz))
            return sign;
        return sign | (way == Way::kUp ? 1u : 0u);
    }
    // hi's unit in the last place, half that just below a power of two;
    // the denormals' unit, scaled as hi is. An exact denormal hi (scale 0,
    // from a sum) is a multiple of the latter.
    double unit = std::ldexp(1.0, std::max(e - 52, -1074));
    int exponent;
    if (lo < 0 && std::frexp(hi, &exponent) == 0.5)
        unit /= 2;
    const double denormalUnit = std::ldexp(1.0, -1074 - scale);
    bool unboundedInexact = lo != 0;
    const double unbounded = way == Way::kNearest ? hi : toGrid(hi, lo, unit, way, unboundedInexact);
    const int top = std::ilogb(unbounded) + scale;
    if (top > 1023)
        return overflowDouble(negative);
    bool inexact = unboundedInexact;
    double bounded = unbounded;
    if (denormalUnit > unit)
        bounded = toGrid(hi, lo, denormalUnit, way, inexact);
    const double result = std::ldexp(bounded, scale); // exact: it's on the grid
    if (inexact)
        flags |= kMxcsrPe;
    if (std::isinf(result))
        return overflowDouble(negative); // rounded up to 2^1024
    if (top < -1022) {                   // tiny, after rounding
        const bool masked = mxcsr & (kMxcsrUe << 7);
        if (masked && (mxcsr & kMxcsrFz)) {
            flags |= kMxcsrUe | kMxcsrPe;
            return sign;
        }
        if (inexact || !masked)
            flags |= kMxcsrUe;
    }
    return sign | bitsOf(result);
}

uint32_t SseLanes::add(uint32_t a, uint32_t b, bool subtract) {
    uint32_t r;
    if (nanResult(a, b, r))
        return r;
    if (subtract)
        b ^= kSign;
    a = in(a);
    b = in(b);
    if (isInfinite(a) || isInfinite(b)) {
        if (isInfinite(a) && isInfinite(b) && ((a ^ b) & kSign))
            return invalid<uint32_t>();
        return isInfinite(a) ? a : b;
    }
    const double x = valueOf(a);
    const double y = valueOf(b);
    const double sum = x + y;
    // What the double sum lost, exactly (Knuth's two-sum).
    const double part = sum - x;
    const double lost = (x - (sum - part)) + (y - part);
    if (sum == 0 && lost == 0) // an exact zero: -0 only from two, or rounding down
        return ((a & b) & kSign) || (((a ^ b) & kSign) && mode() == 1) ? kSign : 0;
    return roundFloat(sum, [&](double f) { return signOf((sum - f) + lost); });
}

uint64_t SseLanes::add(uint64_t a, uint64_t b, bool subtract) {
    uint64_t r;
    if (nanResult(a, b, r))
        return r;
    if (subtract)
        b ^= kSign64;
    a = in(a);
    b = in(b);
    if (isInfinite(a) || isInfinite(b)) {
        if (isInfinite(a) && isInfinite(b) && ((a ^ b) & kSign64))
            return invalid<uint64_t>();
        return isInfinite(a) ? a : b;
    }
    const double x = valueOf(a);
    const double y = valueOf(b);
    const double sum = x + y;
    if (std::isinf(sum))
        return overflowDouble(sum < 0);
    const double part = sum - x;
    const double lost = (x - (sum - part)) + (y - part);
    if (sum == 0) // exact, as a sum this small always is
        return ((a & b) & kSign64) || (((a ^ b) & kSign64) && mode() == 1) ? kSign64 : 0;
    return roundDouble(sum, lost, 0);
}

uint32_t SseLanes::multiply(uint32_t a, uint32_t b) {
    uint32_t r;
    if (nanResult(a, b, r))
        return r;
    a = in(a);
    b = in(b);
    const uint32_t sign = (a ^ b) & kSign;
    if (isInfinite(a) || isInfinite(b))
        return isZero(a) || isZero(b) ? invalid<uint32_t>() : sign | kInfinity;
    if (isZero(a) || isZero(b))
        return sign;
    const double product = double(valueOf(a)) * double(valueOf(b)); // exact: 48 bits
    return roundFloat(product, [&](double f) { return signOf(product - f); });
}

uint64_t SseLanes::multiply(uint64_t a, uint64_t b) {
    uint64_t r;
    if (nanResult(a, b, r))
        return r;
    a = in(a);
    b = in(b);
    const uint64_t sign = (a ^ b) & kSign64;
    if (isInfinite(a) || isInfinite(b))
        return isZero(a) || isZero(b) ? invalid<uint64_t>() : sign | kInfinity64;
    if (isZero(a) || isZero(b))
        return sign;
    int ea;
    int eb;
    const double x = scaled(valueOf(a), ea);
    const double y = scaled(valueOf(b), eb);
    const double hi = x * y;
    return roundDouble(hi, std::fma(x, y, -hi), ea + eb);
}

uint32_t SseLanes::divide(uint32_t a, uint32_t b) {
    uint32_t r;
    if (nanResult(a, b, r))
        return r;
    const uint32_t sign = (a ^ b) & kSign;
    if (isZero(b) && !isInfinite(a)) { // before a denormal dividend's DE
        if (isZero(a) || (isDenormal(a) && (mxcsr & kMxcsrDaz)))
            return invalid<uint32_t>();
        flags |= kMxcsrZe;
        return sign | kInfinity;
    }
    a = in(a);
    b = in(b);
    if (isInfinite(a))
        return isInfinite(b) ? invalid<uint32_t>() : sign | kInfinity;
    if (isInfinite(b))
        return sign;
    if (isZero(b)) { // a denormal divisor taken as zero
        if (isZero(a))
            return invalid<uint32_t>();
        flags |= kMxcsrZe;
        return sign | kInfinity;
    }
    if (isZero(a))
        return sign;
    const double x = valueOf(a);
    const double y = valueOf(b);
    // f * y is exact, so the remainder's sign is the quotient's side of f.
    return roundFloat(x / y, [&](double f) { return signOf(x - f * y) * signOf(y); });
}

uint64_t SseLanes::divide(uint64_t a, uint64_t b) {
    uint64_t r;
    if (nanResult(a, b, r))
        return r;
    const uint64_t sign = (a ^ b) & kSign64;
    if (isZero(b) && !isInfinite(a)) {
        if (isZero(a) || (isDenormal(a) && (mxcsr & kMxcsrDaz)))
            return invalid<uint64_t>();
        flags |= kMxcsrZe;
        return sign | kInfinity64;
    }
    a = in(a);
    b = in(b);
    if (isInfinite(a))
        return isInfinite(b) ? invalid<uint64_t>() : sign | kInfinity64;
    if (isInfinite(b))
        return sign;
    if (isZero(b)) {
        if (isZero(a))
            return invalid<uint64_t>();
        flags |= kMxcsrZe;
        return sign | kInfinity64;
    }
    if (isZero(a))
        return sign;
    int ea;
    int eb;
    const double x = scaled(valueOf(a), ea);
    const double y = scaled(valueOf(b), eb);
    const double q = x / y;
    // The remainder is exact; over y, its sign and, where it could be a
    // tie, its value are.
    return roundDouble(q, std::fma(-q, y, x) / y, ea - eb);
}

uint32_t SseLanes::squareRoot(uint32_t b) {
    uint32_t r;
    if (nanResult(b, b, r))
        return r;
    if ((b & kSign) && !isZero(b) && !(isDenormal(b) && (mxcsr & kMxcsrDaz)))
        return invalid<uint32_t>(); // before a denormal's DE
    b = in(b);
    if (isZero(b) || isInfinite(b))
        return b;
    const double x = valueOf(b);
    return roundFloat(std::sqrt(x), [&](double f) { return signOf(x - f * f); });
}

uint64_t SseLanes::squareRoot(uint64_t b) {
    uint64_t r;
    if (nanResult(b, b, r))
        return r;
    if ((b & kSign64) && !isZero(b) && !(isDenormal(b) && (mxcsr & kMxcsrDaz)))
        return invalid<uint64_t>();
    b = in(b);
    if (isZero(b) || isInfinite(b))
        return b;
    // Scaled by an even power of two, to [1, 4).
    const int e = std::ilogb(valueOf(b));
    const int half = (e - (e & 1)) / 2;
    const double x = std::scalbn(valueOf(b), -2 * half);
    const double root = std::sqrt(x);
    return roundDouble(root, std::fma(-root, root, x) / (2 * root), half);
}

uint32_t SseLanes::minMax(uint32_t a, uint32_t b, bool max) {
    // IE for a quiet NaN too, and a denormal source taken as zero under DAZ,
    // but no DE.
    if (isNan(a) || isNan(b)) {
        flags |= kMxcsrIe;
        return isDenormal(b) && (mxcsr & kMxcsrDaz) ? b & kSign : b;
    }
    a = in(a);
    b = in(b);
    const float x = valueOf(a);
    const float y = valueOf(b);
    return (max ? x > y : x < y) ? a : b;
}

uint64_t SseLanes::minMax(uint64_t a, uint64_t b, bool max) {
    if (isNan(a) || isNan(b)) {
        flags |= kMxcsrIe;
        return isDenormal(b) && (mxcsr & kMxcsrDaz) ? b & kSign64 : b;
    }
    a = in(a);
    b = in(b);
    const double x = valueOf(a);
    const double y = valueOf(b);
    return (max ? x > y : x < y) ? a : b;
}

namespace {

// The ordered predicates' lt and le, and their negations, raise IE for a
// quiet NaN too.
template<typename T>
bool comparison(SseLanes &lanes, T a, T b, int predicate) {
    const bool unordered = isNan(a) || isNan(b);
    const bool signalsQuiet = predicate == 1 || predicate == 2 || predicate == 5 || predicate == 6;
    if (unordered) {
        if (signalsQuiet || isSignaling(a) || isSignaling(b))
            lanes.flags |= kMxcsrIe;
    } else {
        a = lanes.in(a);
        b = lanes.in(b);
    }
    const auto x = valueOf(a);
    const auto y = valueOf(b);
    switch (predicate) {
    case 0:
        return !unordered && x == y;
    case 1:
        return !unordered && x < y;
    case 2:
        return !unordered && x <= y;
    case 3:
        return unordered;
    case 4:
        return unordered || x != y;
    case 5:
        return unordered || !(x < y);
    case 6:
        return unordered || !(x <= y);
    default:
        return !unordered;
    }
}

constexpr uint32_t kZf = 1u << 6;
constexpr uint32_t kPf = 1u << 2;
constexpr uint32_t kCf = 1u << 0;

template<typename T>
uint32_t ordering(SseLanes &lanes, T a, T b, bool signalsQuiet) {
    if (isNan(a) || isNan(b)) {
        if (signalsQuiet || isSignaling(a) || isSignaling(b))
            lanes.flags |= kMxcsrIe;
        return kZf | kPf | kCf;
    }
    const auto x = valueOf(lanes.in(a));
    const auto y = valueOf(lanes.in(b));
    return x < y ? kCf : x == y ? kZf : 0;
}

// DE isn't raised; a denormal is zero under DAZ.
template<typename T>
uint32_t integerOf(SseLanes &lanes, T b, bool truncate, int mode) {
    if (isNan(b) || isInfinite(b)) {
        lanes.flags |= kMxcsrIe;
        return kIntegerIndefinite;
    }
    if (isDenormal(b) && (lanes.mxcsr & kMxcsrDaz))
        b &= Format<T>::kSign;
    const double v = valueOf(b);
    const double r = truncate ? std::trunc(v) : roundToInteger(v, mode);
    if (r >= 0x1p31 || r < -0x1p31) {
        lanes.flags |= kMxcsrIe;
        return kIntegerIndefinite;
    }
    if (r != v)
        lanes.flags |= kMxcsrPe;
    return uint32_t(int32_t(r));
}

} // namespace

bool SseLanes::compare(uint32_t a, uint32_t b, int predicate) {
    return comparison(*this, a, b, predicate);
}

bool SseLanes::compare(uint64_t a, uint64_t b, int predicate) {
    return comparison(*this, a, b, predicate);
}

uint32_t SseLanes::orderFlags(uint32_t a, uint32_t b, bool signalsQuiet) {
    return ordering(*this, a, b, signalsQuiet);
}

uint32_t SseLanes::orderFlags(uint64_t a, uint64_t b, bool signalsQuiet) {
    return ordering(*this, a, b, signalsQuiet);
}

uint32_t SseLanes::toInteger(uint32_t b, bool truncate) {
    return integerOf(*this, b, truncate, mode());
}

uint32_t SseLanes::toInteger(uint64_t b, bool truncate) {
    return integerOf(*this, b, truncate, mode());
}

uint32_t SseLanes::floatFromInteger(uint32_t v) {
    const double exact = double(int32_t(v));
    return roundFloat(exact, [&](double f) { return signOf(exact - f); });
}

uint32_t SseLanes::toFloat(uint64_t b) {
    if (isNan(b)) {
        if (isSignaling(b))
            flags |= kMxcsrIe;
        // The fraction's top bits kept, as a NaN's payload is.
        return uint32_t(b >> 32 & kSign) | 0x7fc00000u | uint32_t(b >> 29 & 0x003fffffu);
    }
    b = in(b);
    if (isInfinite(b) || isZero(b))
        return uint32_t(b >> 32 & kSign) | (isInfinite(b) ? kInfinity : 0);
    const double v = valueOf(b);
    return roundFloat(v, [&](double f) { return signOf(v - f); });
}

uint64_t SseLanes::toDouble(uint32_t b) {
    if (isNan(b)) {
        if (isSignaling(b))
            flags |= kMxcsrIe;
        return uint64_t(b & kSign) << 32 | 0x7ff8000000000000ull | uint64_t(b & 0x003fffffu) << 29;
    }
    return bitsOf(double(valueOf(in(b))));
}

uint32_t sseReciprocal(uint32_t b, bool root) {
    if (isNan(b))
        return b | Format<uint32_t>::kQuiet;
    if (isDenormal(b))
        b &= kSign;
    if (isZero(b))
        return (b & kSign) | kInfinity;
    if (root && (b & kSign))
        return Format<uint32_t>::kDefaultNan;
    if (isInfinite(b))
        return b & kSign;
    const double v = valueOf(b);
    const uint32_t r = bitsOf(float(root ? 1.0 / std::sqrt(v) : 1.0 / v));
    return isDenormal(r) ? r & kSign : r;
}

} // namespace reluva::x86
