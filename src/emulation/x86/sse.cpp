// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SSE, the Pentium III's, from Intel's instruction set reference and its
// SDM volume 1 (chapters 10 and 11): the single-precision instructions on
// the XMM registers, MXCSR, and FXSAVE and FXRSTOR. Results are worked out
// in doubles, whose sums, products, quotients and square roots of floats
// round to the float a float operation gives; the rounding modes, the
// flags, flush to zero, denormals as zero and x86's NaN rules are written
// out here, so a result is the same on any host.

#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu_profile.h"

#include <cmath>
#include <cstring>
#include <string>

namespace reluva::x86 {

namespace {

// MXCSR's flags (each one's mask is 7 bits above it), and its modes.
constexpr uint32_t kIe = 1u << 0; // invalid operation
constexpr uint32_t kDe = 1u << 1; // a denormal operand
constexpr uint32_t kZe = 1u << 2; // division by zero
constexpr uint32_t kOe = 1u << 3; // overflow
constexpr uint32_t kUe = 1u << 4; // underflow
constexpr uint32_t kPe = 1u << 5; // precision: the result isn't exact
constexpr uint32_t kDaz = 1u << 6;
constexpr uint32_t kFz = 1u << 15;
// What the Pentium III's MXCSR has: no DAZ, which came with later steppings
// of the Pentium 4 (SDM vol. 1, 11.6.6). FXSAVE stores 0 for it.
constexpr uint32_t kMxcsrMask = 0xffbf;

constexpr uint32_t kSign = 0x80000000u;
constexpr uint32_t kQuiet = 0x00400000u;
constexpr uint32_t kInfinity = 0x7f800000u;
constexpr uint32_t kDefaultNan = 0xffc00000u;        // the "QNaN floating-point indefinite"
constexpr uint32_t kIntegerIndefinite = 0x80000000u; // what a conversion out of range gives

using Xmm = std::array<uint32_t, 4>;

float asFloat(uint32_t b) {
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

uint32_t bitsOf(float f) {
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

bool isNan(uint32_t b) {
    return (b & ~kSign) > kInfinity;
}

bool isSignaling(uint32_t b) {
    return isNan(b) && !(b & kQuiet);
}

bool isInfinite(uint32_t b) {
    return (b & ~kSign) == kInfinity;
}

bool isZero(uint32_t b) {
    return !(b & ~kSign);
}

bool isDenormal(uint32_t b) {
    return !(b & kInfinity) && (b & 0x7fffffu);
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

// The arithmetic of one instruction's lanes under MXCSR, with the flags its
// lanes raise.
struct Lanes {
    uint32_t mxcsr;
    uint32_t flags = 0;

    int mode() const { return int(mxcsr >> 13) & 3; }

    // A source operand: a denormal is zero under DAZ, else noted (DE).
    uint32_t in(uint32_t b) {
        if (isDenormal(b)) {
            if (mxcsr & kDaz)
                return b & kSign;
            flags |= kDe;
        }
        return b;
    }

    // An operation's result with a NaN operand: the NaN quieted, the first
    // source's (the destination's) if both are (SDM vol. 1, table 4-7);
    // IE for a signaling one. A NaN goes before any other exception.
    bool nanResult(uint32_t a, uint32_t b, uint32_t &out) {
        if (!isNan(a) && !isNan(b))
            return false;
        if (isSignaling(a) || isSignaling(b))
            flags |= kIe;
        out = (isNan(a) ? a : b) | kQuiet;
        return true;
    }

    uint32_t invalid() {
        flags |= kIe;
        return kDefaultNan;
    }

    // f moved one float by the mode, for an exact value `s` above (1) or
    // below (-1) it.
    uint32_t directed(uint32_t f, int s) const {
        const int m = mode();
        const bool negative = f & kSign;
        if (s < 0 && (m == 1 || (m == 3 && !negative)))
            return nextDown(f);
        if (s > 0 && (m == 2 || (m == 3 && negative)))
            return nextUp(f);
        return f;
    }

    // The float for an exact result of which `approx` is the double
    // nearest, `above(f)` saying whether the exact result is above (1),
    // below (-1) or at (0) the float f. The flags are a result's: PE,
    // OE, UE (tininess after rounding, as x86 detects it) and flush to
    // zero.
    template<typename Above>
    uint32_t round(double approx, Above above) {
        uint32_t f = bitsOf(float(approx)); // nearest: rounding twice gives the same
        const int s = above(double(asFloat(f)));
        f = directed(f, s);
        if (s)
            flags |= kPe;
        const uint32_t magnitude = f & ~kSign;
        if (magnitude == kInfinity || (magnitude == 0x7f7fffffu && std::fabs(approx) >= 0x1p128))
            flags |= kOe | kPe;
        bool tiny = magnitude < 0x00800000u && (magnitude || s);
        if (magnitude == 0x00800000u && std::fabs(approx) < 0x1p-126) {
            // Rounded to the smallest normal: tiny if, rounded with an
            // exponent unbounded, it would be below it.
            const uint32_t scaled = bitsOf(float(approx * 0x1p64));
            const uint32_t unbounded = directed(scaled, above(double(asFloat(scaled)) * 0x1p-64));
            tiny = (unbounded & ~kSign) < 0x1f800000u; // 2^-62
        }
        if (tiny) {
            const bool masked = mxcsr & (kUe << 7);
            if (masked && (mxcsr & kFz)) {
                flags |= kUe | kPe;
                return f & kSign;
            }
            if (s || !masked)
                flags |= kUe;
        }
        return f;
    }

    uint32_t add(uint32_t a, uint32_t b, bool subtract) {
        uint32_t r;
        if (nanResult(a, b, r))
            return r;
        if (subtract)
            b ^= kSign;
        a = in(a);
        b = in(b);
        if (isInfinite(a) || isInfinite(b)) {
            if (isInfinite(a) && isInfinite(b) && ((a ^ b) & kSign))
                return invalid();
            return isInfinite(a) ? a : b;
        }
        const double x = asFloat(a);
        const double y = asFloat(b);
        const double sum = x + y;
        // What the double sum lost, exactly (Knuth's two-sum).
        const double part = sum - x;
        const double lost = (x - (sum - part)) + (y - part);
        if (sum == 0 && lost == 0) // an exact zero: -0 only from two, or rounding down
            return ((a & b) & kSign) || (((a ^ b) & kSign) && mode() == 1) ? kSign : 0;
        return round(sum, [&](double f) { return signOf((sum - f) + lost); });
    }

    uint32_t multiply(uint32_t a, uint32_t b) {
        uint32_t r;
        if (nanResult(a, b, r))
            return r;
        a = in(a);
        b = in(b);
        const uint32_t sign = (a ^ b) & kSign;
        if (isInfinite(a) || isInfinite(b))
            return isZero(a) || isZero(b) ? invalid() : sign | kInfinity;
        if (isZero(a) || isZero(b))
            return sign;
        const double product = double(asFloat(a)) * double(asFloat(b)); // exact: 48 bits
        return round(product, [&](double f) { return signOf(product - f); });
    }

    uint32_t divide(uint32_t a, uint32_t b) {
        uint32_t r;
        if (nanResult(a, b, r))
            return r;
        const uint32_t sign = (a ^ b) & kSign;
        if (isZero(b) && !isInfinite(a)) { // before a denormal dividend's DE
            if (isZero(a) || (isDenormal(a) && (mxcsr & kDaz)))
                return invalid();
            flags |= kZe;
            return sign | kInfinity;
        }
        a = in(a);
        b = in(b);
        if (isInfinite(a))
            return isInfinite(b) ? invalid() : sign | kInfinity;
        if (isInfinite(b))
            return sign;
        if (isZero(b)) { // a denormal divisor taken as zero
            if (isZero(a))
                return invalid();
            flags |= kZe;
            return sign | kInfinity;
        }
        if (isZero(a))
            return sign;
        const double x = asFloat(a);
        const double y = asFloat(b);
        // f * y is exact, so the remainder's sign is the quotient's side of f.
        return round(x / y, [&](double f) { return signOf(x - f * y) * signOf(y); });
    }

    uint32_t squareRoot(uint32_t b) {
        uint32_t r;
        if (nanResult(b, b, r))
            return r;
        if ((b & kSign) && !isZero(b) && !(isDenormal(b) && (mxcsr & kDaz)))
            return invalid(); // before a denormal's DE
        b = in(b);
        if (isZero(b))
            return b;
        if (isInfinite(b))
            return b;
        const double x = asFloat(b);
        return round(std::sqrt(x), [&](double f) { return signOf(x - f * f); });
    }

    // MINPS and MAXPS: the source (b) when either is a NaN, IE even for a
    // quiet one (and a denormal taken as zero under DAZ, but no DE), and
    // when both are zeros.
    uint32_t minMax(uint32_t a, uint32_t b, bool max) {
        if (isNan(a) || isNan(b)) {
            flags |= kIe;
            return isDenormal(b) && (mxcsr & kDaz) ? b & kSign : b;
        }
        a = in(a);
        b = in(b);
        const float x = asFloat(a);
        const float y = asFloat(b);
        return (max ? x > y : x < y) ? a : b;
    }

    // CMPPS's predicates: eq, lt, le, unord, neq, nlt, nle, ord. The
    // ordered ones' lt and le (and their negations) raise IE for a quiet
    // NaN too.
    bool compare(uint32_t a, uint32_t b, int predicate) {
        const bool unordered = isNan(a) || isNan(b);
        const bool signalsQuiet = predicate == 1 || predicate == 2 || predicate == 5 || predicate == 6;
        if (unordered) {
            if (signalsQuiet || isSignaling(a) || isSignaling(b))
                flags |= kIe;
        } else {
            a = in(a);
            b = in(b);
        }
        const float x = asFloat(a);
        const float y = asFloat(b);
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

    // To a 32-bit integer by the mode, or truncated; DE isn't raised.
    uint32_t toInteger(uint32_t b, bool truncate) {
        if (isNan(b) || isInfinite(b)) {
            flags |= kIe;
            return kIntegerIndefinite;
        }
        if (isDenormal(b) && (mxcsr & kDaz))
            b &= kSign;
        const double v = asFloat(b);
        const double r = truncate ? std::trunc(v) : roundToInteger(v, mode());
        if (r >= 0x1p31 || r < -0x1p31) {
            flags |= kIe;
            return kIntegerIndefinite;
        }
        if (r != v)
            flags |= kPe;
        return uint32_t(int32_t(r));
    }

    uint32_t fromInteger(uint32_t v) {
        const double exact = double(int32_t(v));
        return round(exact, [&](double f) { return signOf(exact - f); });
    }
};

// RCPPS and RSQRTPS: no flags; a denormal is taken as zero, and a tiny
// result is zero (SDM vol. 2). The processor's are approximations to 12
// bits from tables Intel doesn't give; these are the float nearest.
uint32_t reciprocal(uint32_t b, bool root) {
    if (isNan(b))
        return b | kQuiet;
    if (isDenormal(b))
        b &= kSign;
    if (isZero(b))
        return (b & kSign) | kInfinity;
    if (root && (b & kSign))
        return kDefaultNan;
    if (isInfinite(b))
        return b & kSign;
    const double v = asFloat(b);
    const uint32_t r = bitsOf(float(root ? 1.0 / std::sqrt(v) : 1.0 / v));
    return isDenormal(r) ? r & kSign : r;
}

// The instructions with an F3 form, on a single float.
bool hasScalarForm(uint8_t op) {
    return op == 0x10 || op == 0x11 || (op >= 0x2a && op <= 0x2d) || (op >= 0x51 && op <= 0x53) || op == 0x58 ||
           op == 0x59 || (op >= 0x5c && op <= 0x5f) || op == 0xc2;
}

std::string opcodeText(uint8_t op) {
    static const char kDigits[] = "0123456789abcdef";
    return std::string("0f ") + kDigits[op >> 4] + kDigits[op & 15];
}

} // namespace

bool Cpu::runsSse() const {
    return osSavesSse && cpuProfile && (cpuProfile->features() & kCpuidSse);
}

bool Cpu::runsFxsr() const {
    return cpuProfile && (cpuProfile->features() & kCpuidFxsr);
}

std::array<uint32_t, 4> Cpu::loadXmm(uint32_t a) {
    return {load(a, 4), load(a + 4, 4), load(a + 8, 4), load(a + 12, 4)};
}

void Cpu::storeXmm(uint32_t a, const std::array<uint32_t, 4> &v) {
    at(a, 16, true); // all of it there, or nothing written
    for (uint32_t i = 0; i < 4; ++i)
        store(a + 4 * i, v[i], 4);
}

void Cpu::fxsaveArea(const Context &c, uint8_t *p) const {
    std::memset(p, 0, 512);
    const uint16_t status = uint16_t((c.fpu.status & ~(7u << 11)) | (c.fpu.top << 11));
    std::memcpy(p, &c.fpu.control, 2);
    std::memcpy(p + 2, &status, 2);
    p[4] = uint8_t(~c.fpu.tags); // the abridged tags: a bit set for each register in use
    // The instruction and operand pointers are left 0, as FSAVE's are.
    // MXCSR_MASK, at 28, is 0: the default, kMxcsrMask, of processors
    // without DAZ (SDM vol. 1, 11.6.6).
    if (osSavesSse)
        std::memcpy(p + 24, &c.sse.mxcsr, 4);
    for (int i = 0; i < 8; ++i)
        extendedImage(c.fpu, i, p + 32 + 16 * i);
    if (osSavesSse) // without, whether they're saved is the processor's choice; here they aren't
        for (size_t i = 0; i < 8; ++i)
            std::memcpy(p + 160 + 16 * i, c.sse.xmm[i].data(), 16);
}

void Cpu::fxsave(uint32_t a) {
    if (a & 15)
        protectionFault("FXSAVE to an address not 16-aligned");
    fxsaveArea(context(), atWrite(a, 512));
}

void Cpu::fxrstor(uint32_t a) {
    if (a & 15)
        protectionFault("FXRSTOR from an address not 16-aligned");
    const uint8_t *p = at(a, 512);
    uint32_t mxcsr;
    std::memcpy(&mxcsr, p + 24, 4);
    if (osSavesSse && (mxcsr & ~kMxcsrMask))
        protectionFault("FXRSTOR of an MXCSR with reserved bits set");
    loadFxsaveArea(p);
}

void Cpu::loadFxsaveArea(const uint8_t *p) {
    uint32_t mxcsr;
    std::memcpy(&mxcsr, p + 24, 4);
    uint16_t status;
    std::memcpy(&fpu.control, p, 2);
    std::memcpy(&status, p + 2, 2);
    fpu.status = uint16_t(status & ~(7u << 11));
    fpu.top = uint8_t((status >> 11) & 7);
    fpu.tags = uint8_t(~p[4]);
    for (int i = 0; i < 8; ++i)
        loadExtendedImage(i, p + 32 + 16 * i);
    if (osSavesSse) {
        sse.mxcsr = mxcsr & kMxcsrMask;
        for (size_t i = 0; i < 8; ++i)
            std::memcpy(sse.xmm[i].data(), p + 160 + 16 * i, 16);
    }
}

void Cpu::sseInstruction(uint8_t op) {
    // The prefix that picks the form: none, or F3 for the scalar ones. 66
    // and F2 pick SSE2's and SSE3's.
    const bool scalar = _d.rep && !_d.repne;
    if (_d.repne || (_d.opSize16 && !_d.rep) || (op == 0xae && (_d.rep || _d.opSize16)))
        undefined("instruction " + opcodeText(op) + " with a 66 or f2 prefix (SSE2) not implemented");
    decodeModrm();
    const bool fxsr = op == 0xae && _d.memoryOperand && _d.regField < 2;
    if (fxsr ? !runsFxsr() : !runsSse())
        undefined("instruction " + opcodeText(op) + " (SSE): the processor hasn't it" +
                  (cpuProfile && !osSavesSse ? ", or the system doesn't keep it" : ""));
    if (scalar && op != 0x18 && !hasScalarForm(op))
        undefined("instruction f3 " + opcodeText(op) + " (SSE2 or SSE3) not implemented");
    const bool memory = _d.memoryOperand;
    const uint32_t a = _d.address;
    const int r = _d.regField;
    Xmm &dst = sse.xmm[size_t(r)];
    auto needsMemory = [&] {
        if (!memory)
            undefined("undefined instruction " + opcodeText(op) + " with a register operand");
    };
    auto needsRegister = [&] {
        if (memory)
            undefined("undefined instruction " + opcodeText(op) + " with a memory operand");
    };
    // The source operand: 128 bits (16-aligned in memory, but for
    // MOVUPS), or 32 or 64 of memory, or the register's low lanes.
    auto wide = [&](bool aligned = true) -> Xmm {
        if (!memory)
            return sse.xmm[_d.rm];
        if (aligned && (a & 15))
            protectionFault("a 16-byte operand not 16-aligned");
        return loadXmm(a);
    };
    auto single = [&]() { return memory ? load(a, 4) : sse.xmm[_d.rm][0]; };
    auto pair = [&]() -> uint64_t {
        return memory ? loadQword(a) : sse.xmm[_d.rm][0] | uint64_t(sse.xmm[_d.rm][1]) << 32;
    };
    Lanes lanes{sse.mxcsr};
    // MXCSR's flags gathered; an exception it doesn't mask faults before
    // the destination is written.
    auto raise = [&] {
        sse.mxcsr |= lanes.flags;
        if (lanes.flags & ~(sse.mxcsr >> 7) & 0x3f)
            fault("an SSE exception MXCSR doesn't mask", FaultKind::kSimd);
    };
    // The MMX registers' switch from the x87 (mmx.cpp).
    auto toMmx = [&] {
        fpu.top = 0;
        fpu.tags = 0;
    };

    switch (op) {
    case 0x10: // MOVUPS, MOVSS xmm, xmm/m
        if (!scalar)
            dst = wide(false);
        else if (memory)
            dst = {load(a, 4), 0, 0, 0};
        else
            dst[0] = sse.xmm[_d.rm][0];
        return;
    case 0x11: // MOVUPS, MOVSS xmm/m, xmm
        if (scalar) {
            if (memory)
                store(a, dst[0], 4);
            else
                sse.xmm[_d.rm][0] = dst[0];
        } else if (memory)
            storeXmm(a, dst);
        else
            sse.xmm[_d.rm] = dst;
        return;
    case 0x12: // MOVLPS xmm, m64; MOVHLPS xmm, xmm
        if (memory) {
            const uint64_t v = loadQword(a);
            dst[0] = uint32_t(v);
            dst[1] = uint32_t(v >> 32);
        } else {
            const Xmm s = sse.xmm[_d.rm];
            dst[0] = s[2];
            dst[1] = s[3];
        }
        return;
    case 0x13: // MOVLPS m64, xmm
        needsMemory();
        storeQword(a, dst[0] | uint64_t(dst[1]) << 32);
        return;
    case 0x14:   // UNPCKLPS
    case 0x15: { // UNPCKHPS
        const Xmm s = wide();
        const size_t h = op == 0x15 ? 2 : 0;
        dst = {dst[h], s[h], dst[h + 1], s[h + 1]};
        return;
    }
    case 0x16: // MOVHPS xmm, m64; MOVLHPS xmm, xmm
        if (memory) {
            const uint64_t v = loadQword(a);
            dst[2] = uint32_t(v);
            dst[3] = uint32_t(v >> 32);
        } else {
            const Xmm s = sse.xmm[_d.rm];
            dst[2] = s[0];
            dst[3] = s[1];
        }
        return;
    case 0x17: // MOVHPS m64, xmm
        needsMemory();
        storeQword(a, dst[2] | uint64_t(dst[3]) << 32);
        return;
    case 0x18: // PREFETCHh: a hint, and a NOP with a register or another /r
        return;
    case 0x28: // MOVAPS xmm, xmm/m128
        dst = wide();
        return;
    case 0x29: // MOVAPS xmm/m128, xmm
    case 0x2b: // MOVNTPS m128, xmm
        if (op == 0x2b)
            needsMemory();
        if (!memory) {
            sse.xmm[_d.rm] = dst;
            return;
        }
        if (a & 15)
            protectionFault("a 16-byte store not 16-aligned");
        storeXmm(a, dst);
        return;
    case 0x2a: // CVTPI2PS xmm, mm/m64; CVTSI2SS xmm, r/m32
        if (scalar) {
            const uint32_t v = memory ? load(a, 4) : reg[_d.rm];
            const uint32_t f = lanes.fromInteger(v);
            raise();
            dst[0] = f;
        } else {
            if (!memory)
                toMmx();
            const uint64_t v = memory ? loadQword(a) : mmRead(_d.rm);
            const uint32_t f0 = lanes.fromInteger(uint32_t(v));
            const uint32_t f1 = lanes.fromInteger(uint32_t(v >> 32));
            raise();
            dst[0] = f0;
            dst[1] = f1;
        }
        return;
    case 0x2c:   // CVTTPS2PI mm, xmm/m64; CVTTSS2SI r32, xmm/m32
    case 0x2d: { // CVTPS2PI, CVTSS2SI: by the rounding mode
        const bool truncate = op == 0x2c;
        if (scalar) {
            const uint32_t v = lanes.toInteger(single(), truncate);
            raise();
            reg[r] = v;
        } else {
            const uint64_t s = pair();
            const uint32_t lo = lanes.toInteger(uint32_t(s), truncate);
            const uint32_t hi = lanes.toInteger(uint32_t(s >> 32), truncate);
            raise();
            toMmx();
            mmWrite(r & 7, lo | uint64_t(hi) << 32);
        }
        return;
    }
    case 0x2e:   // UCOMISS
    case 0x2f: { // COMISS: IE for a quiet NaN too
        uint32_t x = dst[0];
        uint32_t y = single();
        const bool unordered = isNan(x) || isNan(y);
        if (unordered) {
            if (op == 0x2f || isSignaling(x) || isSignaling(y))
                lanes.flags |= kIe;
        } else {
            x = lanes.in(x);
            y = lanes.in(y);
        }
        raise();
        eflags &= ~(ZF | PF | CF | OF | SF | AF);
        if (unordered)
            eflags |= ZF | PF | CF;
        else if (asFloat(x) < asFloat(y))
            eflags |= CF;
        else if (asFloat(x) == asFloat(y))
            eflags |= ZF;
        return;
    }
    case 0x50: { // MOVMSKPS r32, xmm
        needsRegister();
        const Xmm s = sse.xmm[_d.rm];
        reg[r] = s[0] >> 31 | (s[1] >> 31) << 1 | (s[2] >> 31) << 2 | (s[3] >> 31) << 3;
        return;
    }
    case 0x51:   // SQRTPS, SQRTSS
    case 0x52:   // RSQRTPS, RSQRTSS
    case 0x53:   // RCPPS, RCPSS
    case 0x58:   // ADDPS, ADDSS
    case 0x59:   // MULPS, MULSS
    case 0x5c:   // SUBPS, SUBSS
    case 0x5d:   // MINPS, MINSS
    case 0x5e:   // DIVPS, DIVSS
    case 0x5f: { // MAXPS, MAXSS
        auto calc = [&](uint32_t x, uint32_t y) -> uint32_t {
            switch (op) {
            case 0x51:
                return lanes.squareRoot(y);
            case 0x52:
                return reciprocal(y, true);
            case 0x53:
                return reciprocal(y, false);
            case 0x58:
                return lanes.add(x, y, false);
            case 0x59:
                return lanes.multiply(x, y);
            case 0x5c:
                return lanes.add(x, y, true);
            case 0x5d:
                return lanes.minMax(x, y, false);
            case 0x5e:
                return lanes.divide(x, y);
            default:
                return lanes.minMax(x, y, true);
            }
        };
        Xmm result = dst;
        if (scalar) {
            result[0] = calc(dst[0], single());
        } else {
            const Xmm s = wide();
            for (size_t i = 0; i < 4; ++i)
                result[i] = calc(dst[i], s[i]);
        }
        raise();
        dst = result;
        return;
    }
    case 0x54:   // ANDPS
    case 0x55:   // ANDNPS
    case 0x56:   // ORPS
    case 0x57: { // XORPS
        const Xmm s = wide();
        for (size_t i = 0; i < 4; ++i)
            dst[i] = op == 0x54   ? dst[i] & s[i]
                     : op == 0x55 ? ~dst[i] & s[i]
                     : op == 0x56 ? dst[i] | s[i]
                                  : dst[i] ^ s[i];
        return;
    }
    case 0xae:
        if (!memory) {
            if (r != 7 || _d.rm != 0) // only SFENCE here: LFENCE and MFENCE are SSE2's
                undefined("instruction 0f ae /" + std::to_string(r) + " with a register (SSE2) not implemented");
            return;
        }
        switch (r) {
        case 0:
            fxsave(a);
            return;
        case 1:
            fxrstor(a);
            return;
        case 2: { // LDMXCSR
            const uint32_t v = load(a, 4);
            if (v & ~kMxcsrMask)
                protectionFault("LDMXCSR of reserved bits");
            sse.mxcsr = v;
            return;
        }
        case 3: // STMXCSR
            store(a, sse.mxcsr, 4);
            return;
        default:
            undefined("instruction 0f ae /" + std::to_string(r) + " (SSE2 or later) not implemented");
        }
    case 0xc2: { // CMPPS, CMPSS xmm, xmm/m, imm8
        Xmm result = dst;
        if (scalar) {
            const uint32_t y = single();
            const int predicate = int(fetch8() & 7);
            result[0] = lanes.compare(dst[0], y, predicate) ? ~0u : 0u;
        } else {
            const Xmm s = wide();
            const int predicate = int(fetch8() & 7);
            for (size_t i = 0; i < 4; ++i)
                result[i] = lanes.compare(dst[i], s[i], predicate) ? ~0u : 0u;
        }
        raise();
        dst = result;
        return;
    }
    case 0xc4: { // PINSRW mm, r32/m16, imm8
        const uint32_t v = memory ? load(a, 2) : reg[_d.rm];
        const int word = int(fetch8() & 3) * 16;
        toMmx();
        const uint64_t m = mmRead(r);
        mmWrite(r, (m & ~(0xffffull << word)) | uint64_t(v & 0xffff) << word);
        return;
    }
    case 0xc5: { // PEXTRW r32, mm, imm8
        needsRegister();
        const int word = int(fetch8() & 3) * 16;
        toMmx();
        reg[r] = uint32_t(mmRead(_d.rm) >> word) & 0xffff;
        return;
    }
    default: { // 0xc6, SHUFPS xmm, xmm/m128, imm8
        const Xmm s = wide();
        const unsigned order = fetch8();
        dst = {dst[order & 3], dst[(order >> 2) & 3], s[(order >> 4) & 3], s[order >> 6]};
        return;
    }
    }
}

} // namespace reluva::x86
