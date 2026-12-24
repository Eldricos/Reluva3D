// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The maths functions (common/maths.h): the same to the last bit on every
// system, compiler and processor, by checksums of their results. One set of
// checksums stands for all of them: if one differs on a single system, the
// functions are broken there, and it isn't to be updated.
//
//   reluva-tests common.unit.maths
//
// tests/common/maths/ builds this suite alone, for CI to run everywhere.

#include "common/maths.h"
#include "tests/support/test.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

using namespace reluva;

namespace {

// Marsaglia's xorshift64: integers only, so the arguments are the same everywhere.
class Numbers {
public:
    uint64_t next() {
        _s ^= _s << 13;
        _s ^= _s >> 7;
        _s ^= _s << 17;
        return _s;
    }
    // From -`range` to `range`, a power of two: every step exact.
    double within(double range) { return double(int64_t(next()) >> 11) * (range / 4503599627370496.0); }

private:
    uint64_t _s = 88172645463325252ull;
};

template<typename T>
using Bits = std::conditional_t<std::is_same_v<T, float>, uint32_t, uint64_t>;

// FNV-1a over the results' bits. NaNs count as one: which one an invalid
// operation gives is the processor's choice (x86's is negative, ARM's not).
template<typename T>
class Sum {
public:
    void add(T v) {
        const uint64_t bits = std::isnan(v) ? 0x7ff8 : std::bit_cast<Bits<T>>(v);
        for (int i = 0; i < 64; i += 8) {
            _h ^= (bits >> i) & 0xff;
            _h *= 0x100000001b3ull;
        }
    }
    uint64_t value() const { return _h; }

private:
    uint64_t _h = 0xcbf29ce484222325ull;
};

// Where functions have their special cases.
template<typename T>
std::vector<T> edges() {
    using L = std::numeric_limits<T>;
    std::vector<T> out;
    for (const T v : {T(0), T(0.5), T(1), T(2), T(10), T(1.5707963267948966), T(3.141592653589793), L::min(),
                      L::denorm_min(), L::max(), L::epsilon(), L::infinity(), L::quiet_NaN()}) {
        out.push_back(v);
        out.push_back(-v);
        out.push_back(std::nextafter(v, T(0)));
        out.push_back(std::nextafter(v, L::infinity()));
    }
    return out;
}

constexpr int kEach = 100000; // the arguments drawn from each range

// Game-sized arguments, small ones, large ones and any bits at all.
template<typename T, typename F>
uint64_t sumOf(F f) {
    Numbers n;
    Sum<T> sum;
    for (const T v : edges<T>())
        sum.add(f(v));
    for (int i = 0; i < kEach; ++i) {
        sum.add(f(T(n.within(1))));
        sum.add(f(T(n.within(128))));
        sum.add(f(T(n.within(1099511627776.0))));
        sum.add(f(std::bit_cast<T>(Bits<T>(n.next()))));
    }
    return sum.value();
}

template<typename T, typename F>
uint64_t sumOf2(F f) {
    Numbers n;
    Sum<T> sum;
    const std::vector<T> special = edges<T>();
    for (const T a : special)
        for (const T b : special)
            sum.add(f(a, b));
    for (int i = 0; i < kEach; ++i) {
        const T a = T(n.within(1));
        const T b = T(n.within(128));
        const T c = std::bit_cast<T>(Bits<T>(n.next()));
        const T d = std::bit_cast<T>(Bits<T>(n.next()));
        sum.add(f(a, b));
        sum.add(f(std::fabs(b), a));
        sum.add(f(std::fabs(b), T(n.within(16))));
        sum.add(f(c, d));
    }
    return sum.value();
}

void check(const char *name, uint64_t asDouble, uint64_t asFloat, uint64_t wantDouble, uint64_t wantFloat) {
    std::printf("  %-6s 0x%016llx 0x%016llx\n", name, static_cast<unsigned long long>(asDouble),
                static_cast<unsigned long long>(asFloat));
    if (asDouble != wantDouble)
        test::fail(std::string(name) + " of doubles isn't what it is on other systems");
    if (asFloat != wantFloat)
        test::fail(std::string(name) + " of floats isn't what it is on other systems");
}

template<typename F>
void one(const char *name, F f, uint64_t wantDouble, uint64_t wantFloat) {
    check(name, sumOf<double>(f), sumOf<float>(f), wantDouble, wantFloat);
}

template<typename F>
void two(const char *name, F f, uint64_t wantDouble, uint64_t wantFloat) {
    check(name, sumOf2<double>(f), sumOf2<float>(f), wantDouble, wantFloat);
}

void testSameEverywhere() {
    one("acos", [](auto x) { return maths::acos(x); }, 0xf74879eee728f611, 0x48f7a1186851ecc8);
    one("asin", [](auto x) { return maths::asin(x); }, 0x6f0a93d222ff6e66, 0x5006727e385c7cf3);
    one("atan", [](auto x) { return maths::atan(x); }, 0x13729c4b1c7434c7, 0x14cfc9ac990c83b3);
    one("cos", [](auto x) { return maths::cos(x); }, 0x8770e1c8dbc36c4f, 0x3d950892b5ef93d6);
    one("cosh", [](auto x) { return maths::cosh(x); }, 0x2cc3755735f2e336, 0x70faaa285269f938);
    one("exp", [](auto x) { return maths::exp(x); }, 0x52c30b4131fa90e4, 0xf69eae40da60eee0);
    one("exp2", [](auto x) { return maths::exp2(x); }, 0x17b7800f43b55eea, 0xe6aae34277a16054);
    one("log", [](auto x) { return maths::log(x); }, 0xd97fee74e6cecbcf, 0xe0550832435a1ad0);
    one("log10", [](auto x) { return maths::log10(x); }, 0xbf154bd1b35d1122, 0x18769e5971477d26);
    one("log1p", [](auto x) { return maths::log1p(x); }, 0x38deb00bba7dc6ea, 0x2bd2137131e01fd8);
    one("log2", [](auto x) { return maths::log2(x); }, 0x745e9d59fae931b1, 0x92a48f243e63e7d5);
    one("sin", [](auto x) { return maths::sin(x); }, 0xc71402a867a12cff, 0x4a278eda37bed719);
    one("sinh", [](auto x) { return maths::sinh(x); }, 0xc8fdc3b630cc3093, 0xef12d2ccf837d453);
    one("tan", [](auto x) { return maths::tan(x); }, 0x8eaecd43e6bc25fa, 0x38f74929f5f2e890);
    one("tanh", [](auto x) { return maths::tanh(x); }, 0x2dcea24a28579f3f, 0x421649bb86893aec);
    two("atan2", [](auto x, auto y) { return maths::atan2(x, y); }, 0x29875a7f3aeedab0, 0x88d91c8951a581a3);
    two("hypot", [](auto x, auto y) { return maths::hypot(x, y); }, 0x2aa5fa4ed4fdfb02, 0x544b178fa5d59fb6);
    two("pow", [](auto x, auto y) { return maths::pow(x, y); }, 0x2a5ff63eeef16149, 0x85b13fb8dbe69ccf);
}

// What the code outside this library relies on being exact everywhere
// too: IEEE 754's operations, and <cmath>'s that C defines exactly.
void testExactOnes() {
    Numbers n;
    Sum<double> sum;
    for (int i = 0; i < kEach; ++i) {
        const double a = n.within(1024);
        const double b = n.within(16);
        sum.add(a * b + a / b - b);
        sum.add(std::sqrt(std::fabs(a)));
        sum.add(std::fmod(a, b));
        sum.add(std::remainder(a, b));
        sum.add(std::nearbyint(a));
        sum.add(std::ldexp(a, i % 64));
        sum.add(double(float(a) * float(b) + float(a)));
    }
    std::printf("  exact  0x%016llx\n", static_cast<unsigned long long>(sum.value()));
    CHECK(sum.value() == 0x82588c23c778968b);
}

// Close to the system's own library: the right function, not only a steady one.
void testAccuracy() {
    Numbers n;
    double worst = 0;
    double worstFloat = 0;
    const auto near = [&worst](double got, double want) {
        worst = std::max(worst, std::fabs(got - want) / std::max(std::fabs(want), 1e-300));
    };
    const auto nearFloat = [&worstFloat](float got, double want) {
        worstFloat = std::max(worstFloat, std::fabs(double(got) - want) / std::max(std::fabs(want), 1e-30));
    };
    // NOLINTBEGIN(reluva-maths): the system's own functions are what it compares with
    const auto both = [&near, &nearFloat](auto ours, auto system, double x) {
        near(ours(x), system(x));
        nearFloat(ours(float(x)), system(double(float(x))));
    };
    for (int i = 0; i < kEach / 10; ++i) {
        const double unit = n.within(1);
        const double any = n.within(64);
        const double positive = std::fabs(any) + 1.0 / 1024;
        both([](auto x) { return maths::acos(x); }, [](double x) { return std::acos(x); }, unit);
        both([](auto x) { return maths::asin(x); }, [](double x) { return std::asin(x); }, unit);
        both([](auto x) { return maths::atan(x); }, [](double x) { return std::atan(x); }, any);
        both([](auto x) { return maths::cos(x); }, [](double x) { return std::cos(x); }, any);
        both([](auto x) { return maths::cosh(x); }, [](double x) { return std::cosh(x); }, any);
        both([](auto x) { return maths::exp(x); }, [](double x) { return std::exp(x); }, any);
        both([](auto x) { return maths::exp2(x); }, [](double x) { return std::exp2(x); }, any);
        both([](auto x) { return maths::log(x); }, [](double x) { return std::log(x); }, positive);
        both([](auto x) { return maths::log10(x); }, [](double x) { return std::log10(x); }, positive);
        both([](auto x) { return maths::log1p(x); }, [](double x) { return std::log1p(x); }, positive);
        both([](auto x) { return maths::log2(x); }, [](double x) { return std::log2(x); }, positive);
        both([](auto x) { return maths::sin(x); }, [](double x) { return std::sin(x); }, any);
        both([](auto x) { return maths::sinh(x); }, [](double x) { return std::sinh(x); }, any);
        both([](auto x) { return maths::tan(x); }, [](double x) { return std::tan(x); }, any);
        both([](auto x) { return maths::tanh(x); }, [](double x) { return std::tanh(x); }, any);
        near(maths::atan2(any, unit), std::atan2(any, unit));
        near(maths::hypot(any, unit), std::hypot(any, unit));
        near(maths::pow(positive, unit), std::pow(positive, unit));
        nearFloat(maths::hypot(float(any), float(unit), 3.0f),
                  std::hypot(double(float(any)), double(float(unit)), 3.0));
    }
    // NOLINTEND(reluva-maths)
    std::printf("  worst: %.3g of a double, %.3g of a float\n", worst, worstFloat);
    CHECK(worst < 1e-15);
    CHECK(worstFloat < 3e-7);
}

// The types <cmath> gives, so that a call moved here computes as before.
void testTypes() {
    static_assert(std::is_same_v<decltype(maths::sin(1.0f)), float>);
    static_assert(std::is_same_v<decltype(maths::sin(1.0)), double>);
    static_assert(std::is_same_v<decltype(maths::sin(1)), double>);
    static_assert(std::is_same_v<decltype(maths::pow(2.0f, 2.0f)), float>);
    static_assert(std::is_same_v<decltype(maths::pow(2.0f, 2)), double>);
    static_assert(std::is_same_v<decltype(maths::atan2(1.0f, 1.0)), double>);
    static_assert(std::is_same_v<decltype(maths::hypot(1.0f, 1.0f, 1.0f)), float>);
    CHECK(maths::pow(2, 10) == 1024);
    CHECK(maths::log2(8) == 3);
    CHECK(maths::hypot(2.0f, 3.0f, 6.0f) == 7);
    CHECK(maths::hypot(2.0, 3.0, 6.0) == 7);
    CHECK(maths::sin(0.0) == 0);
    CHECK(maths::exp(0.0) == 1);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.maths", {
                                    {"types", [](const std::filesystem::path &) { testTypes(); }},
                                    {"accuracy", [](const std::filesystem::path &) { testAccuracy(); }},
                                    {"exact operations", [](const std::filesystem::path &) { testExactOnes(); }},
                                    {"same everywhere", [](const std::filesystem::path &) { testSameEverywhere(); }},
                                });
