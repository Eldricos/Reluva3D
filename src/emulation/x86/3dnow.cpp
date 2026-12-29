// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AMD's 3DNow!, from its 3DNow! Technology Manual (21928G) and the
// Athlon's additions (22466D): two floats in each MMX register, rounded
// to nearest, with no infinities, NaNs or denormals, no flags and no
// exceptions. A zero exponent is a zero, a result below 2^-126 is held to
// zero and one from 2^128 to the largest float, each with the sign the
// manual's tables give. The exponent all ones, which AMD leaves
// undefined, is read here as the largest float of its sign.

#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu_profile.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <string>

namespace reluva::x86 {

namespace {

constexpr uint32_t kSign = 0x80000000u;
constexpr uint32_t kLargest = 0x7f7fffffu; // the largest float, 2^127 (2 - 2^-23)

uint32_t exponentOf(uint32_t b) {
    return (b >> 23) & 0xff;
}

bool isZero(uint32_t b) {
    return exponentOf(b) == 0;
}

// An operand as 3DNow! takes it.
uint32_t operand(uint32_t b) {
    if (exponentOf(b) == 0)
        return b & kSign;
    if (exponentOf(b) == 0xff)
        return (b & kSign) | kLargest;
    return b;
}

float toFloat(uint32_t b) {
    return std::bit_cast<float>(operand(b));
}

uint32_t bits(float f) {
    return std::bit_cast<uint32_t>(f);
}

// A result rounded to nearest, held to the range: zero, or the largest
// float, with `sign`.
uint32_t held(float r, uint32_t sign) {
    const uint32_t b = bits(r);
    if (exponentOf(b) == 0)
        return sign;
    if (exponentOf(b) == 0xff)
        return sign | kLargest;
    return b;
}

// PFADD's Table 7: a zero gives the other operand as it is, two zeros a
// zero signed by both; a result held takes the larger operand's sign, or
// a's for equal magnitudes, as an exact cancellation does too.
uint32_t add(uint32_t a, uint32_t b) {
    if (isZero(a) && isZero(b))
        return a & b & kSign;
    if (isZero(b))
        return operand(a);
    if (isZero(a))
        return operand(b);
    const uint32_t x = operand(a);
    const uint32_t y = operand(b);
    const uint32_t larger = (y & ~kSign) > (x & ~kSign) ? y : x;
    return held(std::bit_cast<float>(x) + std::bit_cast<float>(y), larger & kSign);
}

// PFSUB as a + (-b), which its Table 19 matches but for a zero minus a
// number: the table says source 2, taken as its negation *(inferred)*.
uint32_t subtract(uint32_t a, uint32_t b) {
    return add(a, b ^ kSign);
}

// PFMUL's Table 13, which PFRCPIT2's Table 16 repeats: the sign of both.
uint32_t multiply(uint32_t a, uint32_t b) {
    const uint32_t sign = (a ^ b) & kSign;
    if (isZero(a) || isZero(b))
        return sign;
    return held(toFloat(a) * toFloat(b), sign);
}

// PFRCPIT1 and PFRSQIT1's steps of the manual's Newton-Raphson
// recurrences, Z(2 - bZ) and Z(3 - bZ^2)/2, whose other half is
// PFRCPIT2's product: 2 - ab and (3 - ab)/2, positive (Tables 15 and 17)
// *(inferred: AMD gives only the recurrences and the signs)*. The product
// of two floats is exact in a double, and so is 2 or 3 less it near 1.
uint32_t newtonStep(uint32_t a, uint32_t b, bool root) {
    if (isZero(a) || isZero(b))
        return (a ^ b) & kSign;
    const double p = double(toFloat(a)) * double(toFloat(b));
    const double r = root ? (3.0 - p) / 2 : 2.0 - p;
    return held(float(r < 0 ? -r : r), 0);
}

// PFRCP and PFRSQRT: the float nearest, where AMD's are its tables' to 14
// and 15 bits; a zero gives the largest float, both with the operand's sign.
uint32_t estimate(uint32_t b, bool root) {
    const uint32_t sign = b & kSign;
    if (isZero(b))
        return sign | kLargest;
    const float x = std::bit_cast<float>(operand(b) & ~kSign);
    const float r = root ? float(1.0 / std::sqrt(double(x))) : 1.0f / x;
    return held(r, sign) | sign;
}

// PF2ID and PF2IW: truncated, saturated at ±2^31 or ±2^15.
uint32_t toInteger(uint32_t b, int bits) {
    const float x = toFloat(b);
    const int64_t limit = int64_t(1) << bits;
    if (x >= float(limit))
        return uint32_t(limit - 1);
    if (x <= -float(limit))
        return uint32_t(-limit);
    return uint32_t(int32_t(x));
}

// PI2FD: truncated, as the manual says the conversions are.
uint32_t fromInteger(int32_t v) {
    const double exact = v;
    const float nearest = float(exact);
    const double back = nearest;
    if (back < 0 ? back < exact : back > exact)
        return bits(nearest) - 1; // one step nearer zero
    return bits(nearest);
}

bool less(uint32_t a, uint32_t b) {
    return toFloat(a) < toFloat(b);
}

// PFMIN and PFMAX's Tables 11 and 12: source 1 where it's strictly the
// one, else source 2, and a zero chosen +0.
uint32_t pick(uint32_t a, uint32_t b, bool max) {
    const uint32_t r = (max ? less(b, a) : less(a, b)) ? operand(a) : operand(b);
    return isZero(r) ? 0 : r;
}

uint32_t lo(uint64_t v) {
    return uint32_t(v);
}

uint32_t hi(uint64_t v) {
    return uint32_t(v >> 32);
}

uint64_t join(uint32_t low, uint32_t high) {
    return low | uint64_t(high) << 32;
}

template<typename F>
uint64_t pairs(uint64_t a, uint64_t b, F f) {
    return join(f(lo(a), lo(b)), f(hi(a), hi(b)));
}

bool isExtension(uint8_t suffix) {
    return suffix == 0x0c || suffix == 0x1c || suffix == 0x8a || suffix == 0x8e || suffix == 0xbb;
}

} // namespace

void Cpu::amd3dNow(uint8_t op) {
    const uint32_t extended = cpuProfile ? cpuProfile->extendedFeatures() : 0;
    if (!(extended & kCpuid3dNow))
        undefined("instruction 0f " + std::to_string(op) + " (3DNow!): the processor hasn't it");
    if (op == 0x0e) { // FEMMS: as EMMS, the registers' values left
        fpu.tags = 0xff;
        return;
    }
    decodeModrm();
    if (op == 0x0d) { // PREFETCH and PREFETCHW, the reserved forms as PREFETCH: hints
        if (!_d.memoryOperand)
            undefined("undefined instruction 0f 0d with a register operand");
        return;
    }
    const uint8_t suffix = uint8_t(fetch8());
    if (isExtension(suffix) && !(extended & kCpuid3dNowExt))
        undefined("3DNow! instruction " + std::to_string(suffix) + " (the Athlon's): the processor hasn't it");
    const int r = _d.regField;
    auto source = [&]() { return _d.memoryOperand ? loadQword(_d.address) : mmRead(_d.rm); };
    uint64_t s;
    switch (suffix) {
    case 0x0c:
    case 0x0d:
    case 0x1c:
    case 0x1d:
    case 0x8a:
    case 0x8e:
    case 0x90:
    case 0x94:
    case 0x96:
    case 0x97:
    case 0x9a:
    case 0x9e:
    case 0xa0:
    case 0xa4:
    case 0xa6:
    case 0xa7:
    case 0xaa:
    case 0xae:
    case 0xb0:
    case 0xb4:
    case 0xb6:
    case 0xb7:
    case 0xbb:
    case 0xbf:
        s = source();
        break;
    default:
        undefined("undefined 3DNow! instruction 0f 0f /" + std::to_string(suffix));
    }
    fpu.top = 0;
    fpu.tags = 0;
    const uint64_t d = mmRead(r);
    uint64_t result = 0;
    switch (suffix) {
    case 0x0c: // PI2FW: each doubleword's low word
        result = join(bits(float(int16_t(lo(s)))), bits(float(int16_t(hi(s)))));
        break;
    case 0x0d: // PI2FD
        result = join(fromInteger(int32_t(lo(s))), fromInteger(int32_t(hi(s))));
        break;
    case 0x1c: // PF2IW, sign-extended
        result = pairs(s, 0, [](uint32_t x, uint32_t) { return toInteger(x, 15); });
        break;
    case 0x1d: // PF2ID
        result = pairs(s, 0, [](uint32_t x, uint32_t) { return toInteger(x, 31); });
        break;
    case 0x8a: // PFNACC
        result = join(subtract(lo(d), hi(d)), subtract(lo(s), hi(s)));
        break;
    case 0x8e: // PFPNACC
        result = join(subtract(lo(d), hi(d)), add(lo(s), hi(s)));
        break;
    case 0x90: // PFCMPGE
        result = pairs(d, s, [](uint32_t a, uint32_t b) { return less(a, b) ? 0u : ~0u; });
        break;
    case 0xa0: // PFCMPGT
        result = pairs(d, s, [](uint32_t a, uint32_t b) { return less(b, a) ? ~0u : 0u; });
        break;
    case 0xb0: // PFCMPEQ: +0 and -0 equal
        result = pairs(d, s, [](uint32_t a, uint32_t b) { return toFloat(a) == toFloat(b) ? ~0u : 0u; });
        break;
    case 0x94: // PFMIN
        result = pairs(d, s, [](uint32_t a, uint32_t b) { return pick(a, b, false); });
        break;
    case 0xa4: // PFMAX
        result = pairs(d, s, [](uint32_t a, uint32_t b) { return pick(a, b, true); });
        break;
    case 0x96:   // PFRCP
    case 0x97: { // PFRSQRT; both of the low float, in both halves
        const uint32_t e = estimate(lo(s), suffix == 0x97);
        result = join(e, e);
        break;
    }
    case 0x9a: // PFSUB
        result = pairs(d, s, subtract);
        break;
    case 0xaa: // PFSUBR
        result = pairs(s, d, subtract);
        break;
    case 0x9e: // PFADD
        result = pairs(d, s, add);
        break;
    case 0xae: // PFACC
        result = join(add(lo(d), hi(d)), add(lo(s), hi(s)));
        break;
    case 0xa6: // PFRCPIT1
        result = pairs(d, s, [](uint32_t a, uint32_t b) { return newtonStep(a, b, false); });
        break;
    case 0xa7: // PFRSQIT1
        result = pairs(d, s, [](uint32_t a, uint32_t b) { return newtonStep(a, b, true); });
        break;
    case 0xb4: // PFMUL
    case 0xb6: // PFRCPIT2
        result = pairs(d, s, multiply);
        break;
    case 0xb7: // PMULHRW: each word's product, rounded at bit 15, its high word
        for (int i = 0; i < 64; i += 16) {
            const int32_t p = int32_t(int16_t(d >> i)) * int16_t(s >> i) + 0x8000;
            result |= uint64_t(uint16_t(p >> 16)) << i;
        }
        break;
    case 0xbb: // PSWAPD
        result = join(hi(s), lo(s));
        break;
    case 0xbf: // PAVGUSB
        for (int i = 0; i < 64; i += 8)
            result |= uint64_t((((d >> i) & 0xff) + ((s >> i) & 0xff) + 1) >> 1) << i;
        break;
    default:
        break;
    }
    mmWrite(r, result);
}

} // namespace reluva::x86
