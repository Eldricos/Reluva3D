// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cmath>
#include <musl_maths.h>
#include <type_traits>

/**
 * The maths functions whose results <cmath> leaves to each system's
 * library, here the same to the last bit on every one: musl's, built in
 * (third_party/musl). Use these, never std::sin and the like
 * (tools/check-maths.py); docs/common/maths.md says why.
 *
 * As <cmath>'s do, they take and give float or double, and double for
 * integers or a float with a double. What IEEE 754 or C gives exactly
 * (std::sqrt, floor, fmod, remainder, ldexp...) is <cmath>'s still.
 */
namespace reluva::maths {

/** Whether these are all numbers, and no long double: its size differs between systems. */
template<typename... T>
inline constexpr bool kNumbers = ((std::is_arithmetic_v<T> && !std::is_same_v<T, long double>) && ...);

/** The type <cmath> computes in for these arguments: float if all are, else double. */
template<typename... T>
using Result = std::enable_if_t<kNumbers<T...>, std::conditional_t<(std::is_same_v<T, float> && ...), float, double>>;

/** The angle whose cosine is `x`, 0 to pi. */
template<typename T>
inline Result<T> acos(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_acosf(x);
    else
        return reluva_musl_acos(double(x));
}

/** The angle whose sine is `x`, -pi/2 to pi/2. */
template<typename T>
inline Result<T> asin(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_asinf(x);
    else
        return reluva_musl_asin(double(x));
}

/** The angle whose tangent is `x`, -pi/2 to pi/2. */
template<typename T>
inline Result<T> atan(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_atanf(x);
    else
        return reluva_musl_atan(double(x));
}

/** The cosine of `x`, in radians. */
template<typename T>
inline Result<T> cos(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_cosf(x);
    else
        return reluva_musl_cos(double(x));
}

/** The hyperbolic cosine of `x`. */
template<typename T>
inline Result<T> cosh(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_coshf(x);
    else
        return reluva_musl_cosh(double(x));
}

/** e to the power `x`. */
template<typename T>
inline Result<T> exp(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_expf(x);
    else
        return reluva_musl_exp(double(x));
}

/** 2 to the power `x`. */
template<typename T>
inline Result<T> exp2(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_exp2f(x);
    else
        return reluva_musl_exp2(double(x));
}

/** The natural logarithm of `x`. */
template<typename T>
inline Result<T> log(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_logf(x);
    else
        return reluva_musl_log(double(x));
}

/** The logarithm of `x` to base 10. */
template<typename T>
inline Result<T> log10(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_log10f(x);
    else
        return reluva_musl_log10(double(x));
}

/** The natural logarithm of 1 + `x`, accurate near 0. */
template<typename T>
inline Result<T> log1p(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_log1pf(x);
    else
        return reluva_musl_log1p(double(x));
}

/** The logarithm of `x` to base 2. */
template<typename T>
inline Result<T> log2(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_log2f(x);
    else
        return reluva_musl_log2(double(x));
}

/** The sine of `x`, in radians. */
template<typename T>
inline Result<T> sin(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_sinf(x);
    else
        return reluva_musl_sin(double(x));
}

/** The hyperbolic sine of `x`. */
template<typename T>
inline Result<T> sinh(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_sinhf(x);
    else
        return reluva_musl_sinh(double(x));
}

/** The tangent of `x`, in radians. */
template<typename T>
inline Result<T> tan(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_tanf(x);
    else
        return reluva_musl_tan(double(x));
}

/** The hyperbolic tangent of `x`. */
template<typename T>
inline Result<T> tanh(T x) {
    if constexpr (std::is_same_v<T, float>)
        return reluva_musl_tanhf(x);
    else
        return reluva_musl_tanh(double(x));
}

/** The angle of the point (`x`, `y`), -pi to pi. */
template<typename T, typename U>
inline Result<T, U> atan2(T y, U x) {
    if constexpr (std::is_same_v<Result<T, U>, float>)
        return reluva_musl_atan2f(y, x);
    else
        return reluva_musl_atan2(double(y), double(x));
}

/** The length of (`x`, `y`), without overflowing on the way. */
template<typename T, typename U>
inline Result<T, U> hypot(T x, U y) {
    if constexpr (std::is_same_v<Result<T, U>, float>)
        return reluva_musl_hypotf(x, y);
    else
        return reluva_musl_hypot(double(x), double(y));
}

/** `x` to the power `y`. */
template<typename T, typename U>
inline Result<T, U> pow(T x, U y) {
    if constexpr (std::is_same_v<Result<T, U>, float>)
        return reluva_musl_powf(x, y);
    else
        return reluva_musl_pow(double(x), double(y));
}

/** The length of (`x`, `y`, `z`): in doubles for floats, which can't overflow there. */
template<typename T, typename U, typename V>
inline Result<T, U, V> hypot(T x, U y, V z) {
    if constexpr (std::is_same_v<Result<T, U, V>, float>)
        return float(std::sqrt(double(x) * double(x) + double(y) * double(y) + double(z) * double(z)));
    else
        return maths::hypot(maths::hypot(double(x), double(y)), double(z));
}

} // namespace reluva::maths
