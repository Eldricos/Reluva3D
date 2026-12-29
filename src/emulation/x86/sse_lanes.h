// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// SSE's and SSE2's arithmetic on one lane, under MXCSR: the floats' and the
// doubles', with the flags each lane raises. For sse.cpp, and its tests.

#include <cstdint>

namespace reluva::x86 {

/** MXCSR's flags (each one's mask is 7 bits above it), and its modes. */
///@{
inline constexpr uint32_t kMxcsrIe = 1u << 0; // invalid operation
inline constexpr uint32_t kMxcsrDe = 1u << 1; // a denormal operand
inline constexpr uint32_t kMxcsrZe = 1u << 2; // division by zero
inline constexpr uint32_t kMxcsrOe = 1u << 3; // overflow
inline constexpr uint32_t kMxcsrUe = 1u << 4; // underflow
inline constexpr uint32_t kMxcsrPe = 1u << 5; // precision: the result isn't exact
inline constexpr uint32_t kMxcsrDaz = 1u << 6;
inline constexpr uint32_t kMxcsrFz = 1u << 15;
///@}

/**
 * One instruction's lanes: each operation takes and gives a float's bits
 * (uint32_t) or a double's (uint64_t), and gathers the flags its lanes
 * raise in `flags`, for the instruction to put in MXCSR, or fault by,
 * once all its lanes are done.
 */
struct SseLanes {
    uint32_t mxcsr;
    uint32_t flags = 0;

    /** A source operand: a denormal is zero under DAZ, else noted (DE). */
    ///@{
    uint32_t in(uint32_t b);
    uint64_t in(uint64_t b);
    ///@}
    uint32_t add(uint32_t a, uint32_t b, bool subtract);
    uint64_t add(uint64_t a, uint64_t b, bool subtract);
    uint32_t multiply(uint32_t a, uint32_t b);
    uint64_t multiply(uint64_t a, uint64_t b);
    uint32_t divide(uint32_t a, uint32_t b);
    uint64_t divide(uint64_t a, uint64_t b);
    uint32_t squareRoot(uint32_t b);
    uint64_t squareRoot(uint64_t b);
    /** MINPS, MAXPS and their like: the source (b) when either is a NaN, or both zeros. */
    ///@{
    uint32_t minMax(uint32_t a, uint32_t b, bool max);
    uint64_t minMax(uint64_t a, uint64_t b, bool max);
    ///@}
    /** CMPPS's predicates, 0 to 7: eq, lt, le, unord, neq, nlt, nle, ord. */
    ///@{
    bool compare(uint32_t a, uint32_t b, int predicate);
    bool compare(uint64_t a, uint64_t b, int predicate);
    ///@}
    /**
     * COMISS and UCOMISS, and their doubles': ZF, PF and CF as EFLAGS has
     * them (all three if unordered); `signalsQuiet` for COMIS*.
     */
    ///@{
    uint32_t orderFlags(uint32_t a, uint32_t b, bool signalsQuiet);
    uint32_t orderFlags(uint64_t a, uint64_t b, bool signalsQuiet);
    ///@}
    /** To a 32-bit integer by MXCSR's rounding, or truncated; 0x80000000 out of range. */
    ///@{
    uint32_t toInteger(uint32_t b, bool truncate);
    uint32_t toInteger(uint64_t b, bool truncate);
    ///@}
    /** A 32-bit integer as a float, rounded by MXCSR. */
    uint32_t floatFromInteger(uint32_t v);
    /** CVTSD2SS: a double rounded to a float; CVTSS2SD: a float made a double, exactly. */
    ///@{
    uint32_t toFloat(uint64_t b);
    uint64_t toDouble(uint32_t b);
    ///@}

private:
    int mode() const { return int(mxcsr >> 13) & 3; }
    template<typename T>
    bool nanResult(T a, T b, T &out);
    template<typename T>
    T invalid();
    uint32_t directed(uint32_t f, int s) const;
    template<typename Above>
    uint32_t roundFloat(double approx, Above above);
    uint64_t roundDouble(double hi, double lo, int scale);
    uint64_t overflowDouble(bool negative);
};

/**
 * RCPPS and RSQRTPS: no flags; a denormal is taken as zero, and a tiny
 * result is zero (SDM vol. 2). The processor's are approximations to 12
 * bits from tables Intel doesn't give; these are the float nearest.
 */
uint32_t sseReciprocal(uint32_t b, bool root);

} // namespace reluva::x86
