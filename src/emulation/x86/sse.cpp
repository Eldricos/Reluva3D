// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SSE, the Pentium III's, SSE2, the Pentium 4's, and SSE3's instructions on
// floats and doubles, from Intel's instruction set reference and its SDM
// volume 1 (chapters 10 to 12): the XMM registers, MXCSR, and FXSAVE and
// FXRSTOR. The arithmetic of each lane is sse_lanes.cpp's; SSE2's integer
// instructions on the XMM registers are mmx.cpp's.

#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu_profile.h"
#include "emulation/x86/sse_lanes.h"

#include <cstring>
#include <string>

namespace reluva::x86 {

namespace {

// What the Pentium III's MXCSR has: no DAZ, which came with later steppings
// of the Pentium 4 (SDM vol. 1, 11.6.6). FXSAVE stores 0 for it.
constexpr uint32_t kMxcsrWithoutDaz = 0xffbf;
constexpr uint32_t kMxcsrWithDaz = 0xffff;

using Xmm = std::array<uint32_t, 4>;

uint64_t low(const Xmm &x) {
    return x[0] | uint64_t(x[1]) << 32;
}

uint64_t high(const Xmm &x) {
    return x[2] | uint64_t(x[3]) << 32;
}

Xmm halves(uint64_t lo, uint64_t hi) {
    return {uint32_t(lo), uint32_t(lo >> 32), uint32_t(hi), uint32_t(hi >> 32)};
}

// The instructions with an F3 form on a single float, SSE's own.
bool hasScalarForm(uint8_t op) {
    return op == 0x10 || op == 0x11 || (op >= 0x2a && op <= 0x2d) || (op >= 0x51 && op <= 0x53) || op == 0x58 ||
           op == 0x59 || (op >= 0x5c && op <= 0x5f) || op == 0xc2;
}

// The SSE2 instructions with an F2 form, on a single double, and those of
// SSE2 with an F3 one.
bool hasDoubleScalarForm(uint8_t op) {
    return op == 0x10 || op == 0x11 || op == 0x2a || op == 0x2c || op == 0x2d || op == 0x51 || op == 0x58 ||
           op == 0x59 || (op >= 0x5a && op <= 0x5f && op != 0x5b) || op == 0xc2 || op == 0xe6;
}

bool hasSse2RepForm(uint8_t op) {
    return op == 0x5a || op == 0x5b || op == 0xe6;
}

// The SSE2 instructions on doubles and their like with a 66 form.
bool hasSse2PackedForm(uint8_t op) {
    return (op >= 0x10 && op <= 0x17) || (op >= 0x28 && op <= 0x2f) || op == 0x50 || op == 0x51 ||
           (op >= 0x54 && op <= 0x5f) || op == 0xc2 || (op >= 0xc4 && op <= 0xc6) || op == 0xe6;
}

std::string prefixText(uint8_t form) {
    return form == 0x66 ? "66 " : form == 0xf3 ? "f3 " : form == 0xf2 ? "f2 " : "";
}

std::string opcodeText(uint8_t form, uint8_t op) {
    static const char kDigits[] = "0123456789abcdef";
    return prefixText(form) + "0f " + kDigits[op >> 4] + kDigits[op & 15];
}

} // namespace

bool Cpu::runsSse() const {
    return osSavesSse && cpuProfile && (cpuProfile->features() & kCpuidSse);
}

bool Cpu::runsSse2() const {
    return runsSse() && (cpuProfile->features() & kCpuidSse2);
}

bool Cpu::runsSse3() const {
    return runsSse() && (cpuProfile->moreFeatures() & kCpuidSse3);
}

bool Cpu::runsAmdMmx() const {
    return cpuProfile && (cpuProfile->extendedFeatures() & kCpuidAmdMmx);
}

bool Cpu::runsFxsr() const {
    return cpuProfile && (cpuProfile->features() & kCpuidFxsr);
}

uint32_t Cpu::mxcsrMask() const {
    // The Pentium 4s offered have DAZ, as SSE2's processors after the
    // first steppings do *(inferred)*.
    return cpuProfile && (cpuProfile->features() & kCpuidSse2) ? kMxcsrWithDaz : kMxcsrWithoutDaz;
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
    // MXCSR_MASK, at 28: 0 for the default, of processors without DAZ (SDM
    // vol. 1, 11.6.6), else the bits there are.
    if (runsSse()) {
        std::memcpy(p + 24, &c.sse.mxcsr, 4);
        const uint32_t mask = mxcsrMask() == kMxcsrWithoutDaz ? 0 : mxcsrMask();
        std::memcpy(p + 28, &mask, 4);
    }
    for (int i = 0; i < 8; ++i)
        extendedImage(c.fpu, i, p + 32 + 16 * i);
    // Without the system's OSFXSR the SDM leaves saving them to the
    // processor, and here they aren't; nor without SSE, as on the Athlon.
    if (runsSse())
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
    if (runsSse() && (mxcsr & ~mxcsrMask()))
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
    if (runsSse()) {
        sse.mxcsr = mxcsr & mxcsrMask();
        for (size_t i = 0; i < 8; ++i)
            std::memcpy(sse.xmm[i].data(), p + 160 + 16 * i, 16);
    }
}

void Cpu::sseInstruction(uint8_t op) {
    // The prefix that picks the form: none; F3, mostly a single float; 66,
    // mostly doubles; F2, mostly a single double. F2 and F3 go before 66.
    const uint8_t form = _d.repne ? 0xf2 : _d.rep ? 0xf3 : _d.opSize16 ? 0x66 : 0;
    const bool integer = (op >= 0x60 && op <= 0x7f && op != 0x7c && op != 0x7d) || (op >= 0xd1 && op != 0xe6);
    if (integer && form) {
        xmmInteger(op, form);
        return;
    }
    decodeModrm();
    const bool memory = _d.memoryOperand;
    const uint32_t a = _d.address;
    const int r = _d.regField;
    // Which set the instruction is of: 1 SSE, 2 SSE2, 3 SSE3; 0 none.
    int set = 0;
    bool fxsr = false;
    switch (form) {
    case 0:
        if (op == 0xae) {
            fxsr = memory && r < 2;
            set = memory ? (r == 7 ? 2 : r < 4 ? 1 : 0) : (r >= 5 && _d.rm == 0 ? (r == 7 ? 1 : 2) : 0);
        } else
            set = op == 0x5a || op == 0x5b || op == 0xc3                 ? 2
                  : op == 0x7c || op == 0x7d || op == 0xd0 || op == 0xe6 ? 0
                                                                         : 1;
        break;
    case 0xf3:
        set = hasScalarForm(op) || op == 0x18 ? 1 : hasSse2RepForm(op) ? 2 : op == 0x12 || op == 0x16 ? 3 : 0;
        break;
    case 0x66:
        set = op == 0x18 ? 1 : hasSse2PackedForm(op) ? 2 : op == 0x7c || op == 0x7d || op == 0xd0 ? 3 : 0;
        break;
    default:
        set = op == 0x18                                             ? 1
              : hasDoubleScalarForm(op)                              ? 2
              : op == 0x12 || op == 0x7c || op == 0x7d || op == 0xd0 ? 3
                                                                     : 0;
        break;
    }
    if (!set)
        undefined("undefined instruction " + opcodeText(form, op) +
                  (op == 0xae ? " /" + std::to_string(r) + (memory ? "" : " with a register") : ""));
    // The Athlon's MMX extensions have SSE's prefetches and SFENCE, without
    // SSE (AMD 22466).
    const bool amdMmx = form == 0 && (op == 0x18 || (op == 0xae && !memory && r == 7)) && runsAmdMmx();
    if (!amdMmx && (fxsr ? !runsFxsr() : set == 1 ? !runsSse() : set == 2 ? !runsSse2() : !runsSse3()))
        undefined("instruction " + opcodeText(form, op) + " (" +
                  (fxsr       ? "FXSR"
                   : set == 1 ? "SSE"
                   : set == 2 ? "SSE2"
                              : "SSE3") +
                  "): the processor hasn't it" + (cpuProfile && !osSavesSse ? ", or the system doesn't keep it" : ""));
    if (op == 0xae && memory && r == 7 && !(cpuProfile->features() & kCpuidClfsh))
        undefined("instruction 0f ae /7 (CLFLUSH): the processor hasn't it");
    Xmm &dst = sse.xmm[size_t(r)];
    const Xmm *const rmReg = memory ? nullptr : &sse.xmm[_d.rm];
    auto needsMemory = [&] {
        if (!memory)
            undefined("undefined instruction " + opcodeText(form, op) + " with a register operand");
    };
    auto needsRegister = [&] {
        if (memory)
            undefined("undefined instruction " + opcodeText(form, op) + " with a memory operand");
    };
    // The source operand: 128 bits (16-aligned in memory, but for the
    // unaligned moves), or 32 or 64 of memory, or the register's low lanes.
    auto wide = [&](bool aligned = true) -> Xmm {
        if (!memory)
            return *rmReg;
        if (aligned && (a & 15))
            protectionFault("a 16-byte operand not 16-aligned");
        return loadXmm(a);
    };
    auto single = [&]() { return memory ? load(a, 4) : (*rmReg)[0]; };
    auto pair = [&]() -> uint64_t { return memory ? loadQword(a) : low(*rmReg); };
    SseLanes lanes{sse.mxcsr};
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
    case 0x10: // MOVUPS, MOVUPD, MOVSS, MOVSD xmm, xmm/m
        if (form == 0 || form == 0x66)
            dst = wide(false);
        else if (form == 0xf3 && memory)
            dst = {load(a, 4), 0, 0, 0};
        else if (form == 0xf3)
            dst[0] = (*rmReg)[0];
        else if (memory)
            dst = halves(loadQword(a), 0);
        else
            dst = halves(low(*rmReg), high(dst));
        return;
    case 0x11: // the same, xmm/m, xmm
        if (form == 0xf3) {
            if (memory)
                store(a, dst[0], 4);
            else
                sse.xmm[_d.rm][0] = dst[0];
        } else if (form == 0xf2) {
            if (memory)
                storeQword(a, low(dst));
            else
                sse.xmm[_d.rm] = halves(low(dst), high(sse.xmm[_d.rm]));
        } else if (memory)
            storeXmm(a, dst);
        else
            sse.xmm[_d.rm] = dst;
        return;
    case 0x12:
        if (form == 0xf3) { // MOVSLDUP: the even floats twice
            const Xmm s = wide();
            dst = {s[0], s[0], s[2], s[2]};
        } else if (form == 0xf2) { // MOVDDUP: the low double twice
            const uint64_t v = pair();
            dst = halves(v, v);
        } else if (memory) { // MOVLPS, MOVLPD xmm, m64
            dst = halves(loadQword(a), high(dst));
        } else { // MOVHLPS xmm, xmm; MOVLPD hasn't the form
            if (form == 0x66)
                needsMemory();
            dst = halves(high(*rmReg), high(dst));
        }
        return;
    case 0x13: // MOVLPS, MOVLPD m64, xmm
        needsMemory();
        storeQword(a, low(dst));
        return;
    case 0x14:   // UNPCKLPS, UNPCKLPD
    case 0x15: { // UNPCKHPS, UNPCKHPD
        const Xmm s = wide();
        if (form == 0x66) {
            dst = op == 0x14 ? halves(low(dst), low(s)) : halves(high(dst), high(s));
            return;
        }
        const size_t h = op == 0x15 ? 2 : 0;
        dst = {dst[h], s[h], dst[h + 1], s[h + 1]};
        return;
    }
    case 0x16:
        if (form == 0xf3) { // MOVSHDUP: the odd floats twice
            const Xmm s = wide();
            dst = {s[1], s[1], s[3], s[3]};
        } else if (memory) { // MOVHPS, MOVHPD xmm, m64
            dst = halves(low(dst), loadQword(a));
        } else { // MOVLHPS xmm, xmm
            if (form == 0x66)
                needsMemory();
            dst = halves(low(dst), low(*rmReg));
        }
        return;
    case 0x17: // MOVHPS, MOVHPD m64, xmm
        needsMemory();
        storeQword(a, high(dst));
        return;
    case 0x18: // PREFETCHh: a hint, and a NOP with a register or another /r
        return;
    case 0x28: // MOVAPS, MOVAPD xmm, xmm/m128
        dst = wide();
        return;
    case 0x29: // MOVAPS, MOVAPD xmm/m128, xmm
    case 0x2b: // MOVNTPS, MOVNTPD m128, xmm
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
    case 0x2a:
        if (form == 0xf3) { // CVTSI2SS xmm, r/m32
            const uint32_t f = lanes.floatFromInteger(memory ? load(a, 4) : reg[_d.rm]);
            raise();
            dst[0] = f;
        } else if (form == 0xf2) { // CVTSI2SD xmm, r/m32: exact
            const double v = double(int32_t(memory ? load(a, 4) : reg[_d.rm]));
            uint64_t bits;
            std::memcpy(&bits, &v, 8);
            dst = halves(bits, high(dst));
        } else { // CVTPI2PS, CVTPI2PD xmm, mm/m64
            if (!memory)
                toMmx();
            const uint64_t v = memory ? loadQword(a) : mmRead(_d.rm);
            if (form == 0x66) {
                double d[2] = {double(int32_t(v)), double(int32_t(v >> 32))};
                uint64_t bits[2];
                std::memcpy(bits, d, 16);
                dst = halves(bits[0], bits[1]);
                return;
            }
            const uint32_t f0 = lanes.floatFromInteger(uint32_t(v));
            const uint32_t f1 = lanes.floatFromInteger(uint32_t(v >> 32));
            raise();
            dst[0] = f0;
            dst[1] = f1;
        }
        return;
    case 0x2c:   // CVTTPS2PI, CVTTPD2PI mm, xmm/m; CVTTSS2SI, CVTTSD2SI r32, xmm/m
    case 0x2d: { // CVTPS2PI, CVTPD2PI, CVTSS2SI, CVTSD2SI: by the rounding mode
        const bool truncate = op == 0x2c;
        if (form == 0xf3 || form == 0xf2) {
            const uint32_t v = form == 0xf3 ? lanes.toInteger(single(), truncate) : lanes.toInteger(pair(), truncate);
            raise();
            reg[r] = v;
            return;
        }
        uint32_t lo;
        uint32_t hi;
        if (form == 0x66) {
            const Xmm s = wide();
            lo = lanes.toInteger(low(s), truncate);
            hi = lanes.toInteger(high(s), truncate);
        } else {
            const uint64_t s = pair();
            lo = lanes.toInteger(uint32_t(s), truncate);
            hi = lanes.toInteger(uint32_t(s >> 32), truncate);
        }
        raise();
        toMmx();
        mmWrite(r & 7, lo | uint64_t(hi) << 32);
        return;
    }
    case 0x2e:   // UCOMISS, UCOMISD
    case 0x2f: { // COMISS, COMISD: IE for a quiet NaN too
        const uint32_t flags = form == 0x66 ? lanes.orderFlags(low(dst), pair(), op == 0x2f)
                                            : lanes.orderFlags(dst[0], single(), op == 0x2f);
        raise();
        eflags = (eflags & ~(ZF | PF | CF | OF | SF | AF)) | flags;
        return;
    }
    case 0x50: { // MOVMSKPS, MOVMSKPD r32, xmm
        needsRegister();
        const Xmm s = *rmReg;
        reg[r] = form == 0x66 ? s[1] >> 31 | (s[3] >> 31) << 1
                              : s[0] >> 31 | (s[1] >> 31) << 1 | (s[2] >> 31) << 2 | (s[3] >> 31) << 3;
        return;
    }
    case 0x51:   // SQRT
    case 0x52:   // RSQRTPS, RSQRTSS
    case 0x53:   // RCPPS, RCPSS
    case 0x58:   // ADD
    case 0x59:   // MUL
    case 0x5c:   // SUB
    case 0x5d:   // MIN
    case 0x5e:   // DIV
    case 0x5f: { // MAX
        auto calc = [&](auto x, auto y) -> decltype(x) {
            switch (op) {
            case 0x51:
                return lanes.squareRoot(y);
            case 0x52:
                if constexpr (sizeof x == 4)
                    return sseReciprocal(y, true);
                break;
            case 0x53:
                if constexpr (sizeof x == 4)
                    return sseReciprocal(y, false);
                break;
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
            return x;
        };
        Xmm result = dst;
        if (form == 0xf3) {
            result[0] = calc(dst[0], single());
        } else if (form == 0xf2) {
            result = halves(calc(low(dst), pair()), high(dst));
        } else if (form == 0x66) {
            const Xmm s = wide();
            const uint64_t lo = calc(low(dst), low(s));
            result = halves(lo, calc(high(dst), high(s)));
        } else {
            const Xmm s = wide();
            for (size_t i = 0; i < 4; ++i)
                result[i] = calc(dst[i], s[i]);
        }
        raise();
        dst = result;
        return;
    }
    case 0x54:   // ANDPS, ANDPD
    case 0x55:   // ANDNPS, ANDNPD
    case 0x56:   // ORPS, ORPD
    case 0x57: { // XORPS, XORPD
        const Xmm s = wide();
        for (size_t i = 0; i < 4; ++i)
            dst[i] = op == 0x54   ? dst[i] & s[i]
                     : op == 0x55 ? ~dst[i] & s[i]
                     : op == 0x56 ? dst[i] | s[i]
                                  : dst[i] ^ s[i];
        return;
    }
    case 0x5a: { // between floats and doubles
        Xmm result = dst;
        if (form == 0) { // CVTPS2PD xmm, xmm/m64
            const uint64_t s = pair();
            const uint64_t lo = lanes.toDouble(uint32_t(s));
            result = halves(lo, lanes.toDouble(uint32_t(s >> 32)));
        } else if (form == 0x66) { // CVTPD2PS xmm, xmm/m128
            const Xmm s = wide();
            const uint32_t lo = lanes.toFloat(low(s));
            result = {lo, lanes.toFloat(high(s)), 0, 0};
        } else if (form == 0xf3) { // CVTSS2SD xmm, xmm/m32
            result = halves(lanes.toDouble(single()), high(dst));
        } else { // CVTSD2SS xmm, xmm/m64
            result[0] = lanes.toFloat(pair());
        }
        raise();
        dst = result;
        return;
    }
    case 0x5b: { // CVTDQ2PS; CVTPS2DQ (66), CVTTPS2DQ (f3)
        const Xmm s = wide();
        Xmm result;
        for (size_t i = 0; i < 4; ++i)
            result[i] = form == 0 ? lanes.floatFromInteger(s[i]) : lanes.toInteger(s[i], form == 0xf3);
        raise();
        dst = result;
        return;
    }
    case 0x7c:   // HADDPD (66), HADDPS (f2)
    case 0x7d: { // HSUBPD, HSUBPS
        const bool subtract = op == 0x7d;
        const Xmm s = wide();
        if (form == 0x66) {
            const uint64_t lo = lanes.add(low(dst), high(dst), subtract);
            const uint64_t hi = lanes.add(low(s), high(s), subtract);
            raise();
            dst = halves(lo, hi);
            return;
        }
        Xmm result;
        result[0] = lanes.add(dst[0], dst[1], subtract);
        result[1] = lanes.add(dst[2], dst[3], subtract);
        result[2] = lanes.add(s[0], s[1], subtract);
        result[3] = lanes.add(s[2], s[3], subtract);
        raise();
        dst = result;
        return;
    }
    case 0xae:
        if (!memory) // LFENCE, MFENCE, SFENCE: an order of memory there's no other of
            return;
        switch (r) {
        case 0:
            fxsave(a);
            return;
        case 1:
            fxrstor(a);
            return;
        case 2: { // LDMXCSR
            const uint32_t v = load(a, 4);
            if (v & ~mxcsrMask())
                protectionFault("LDMXCSR of reserved bits");
            sse.mxcsr = v;
            return;
        }
        case 3: // STMXCSR
            store(a, sse.mxcsr, 4);
            return;
        default: // CLFLUSH: no cache to flush, but the byte must be there
            load(a, 1);
            return;
        }
    case 0xc2: { // CMPPS, CMPSS, CMPPD, CMPSD xmm, xmm/m, imm8
        Xmm result = dst;
        auto mask = [](bool b) { return b ? ~0ull : 0ull; };
        if (form == 0xf3) {
            const uint32_t y = single();
            const int predicate = int(fetch8() & 7);
            result[0] = lanes.compare(dst[0], y, predicate) ? ~0u : 0u;
        } else if (form == 0xf2) {
            const uint64_t y = pair();
            const int predicate = int(fetch8() & 7);
            result = halves(mask(lanes.compare(low(dst), y, predicate)), high(dst));
        } else {
            const Xmm s = wide();
            const int predicate = int(fetch8() & 7);
            if (form == 0x66) {
                const uint64_t lo = mask(lanes.compare(low(dst), low(s), predicate));
                result = halves(lo, mask(lanes.compare(high(dst), high(s), predicate)));
            } else
                for (size_t i = 0; i < 4; ++i)
                    result[i] = lanes.compare(dst[i], s[i], predicate) ? ~0u : 0u;
        }
        raise();
        dst = result;
        return;
    }
    case 0xc3: // MOVNTI m32, r32
        needsMemory();
        store(a, reg[r], 4);
        return;
    case 0xc4: { // PINSRW mm, r32/m16, imm8; and xmm (66)
        const uint32_t v = (memory ? load(a, 2) : reg[_d.rm]) & 0xffff;
        if (form == 0x66) {
            const unsigned word = fetch8() & 7;
            uint32_t &lane = dst[word / 2];
            const int shift = int(word & 1) * 16;
            lane = (lane & ~(0xffffu << shift)) | v << shift;
            return;
        }
        const int word = int(fetch8() & 3) * 16;
        toMmx();
        const uint64_t m = mmRead(r);
        mmWrite(r, (m & ~(0xffffull << word)) | uint64_t(v) << word);
        return;
    }
    case 0xc5: { // PEXTRW r32, mm, imm8; and xmm (66)
        needsRegister();
        if (form == 0x66) {
            const unsigned word = fetch8() & 7;
            reg[r] = ((*rmReg)[word / 2] >> ((word & 1) * 16)) & 0xffff;
            return;
        }
        const int word = int(fetch8() & 3) * 16;
        toMmx();
        reg[r] = uint32_t(mmRead(_d.rm) >> word) & 0xffff;
        return;
    }
    case 0xc6: { // SHUFPS, SHUFPD xmm, xmm/m128, imm8
        const Xmm s = wide();
        const unsigned order = fetch8();
        if (form == 0x66) {
            dst = halves(order & 1 ? high(dst) : low(dst), order & 2 ? high(s) : low(s));
            return;
        }
        dst = {dst[order & 3], dst[(order >> 2) & 3], s[(order >> 4) & 3], s[order >> 6]};
        return;
    }
    case 0xd0: { // ADDSUBPD (66), ADDSUBPS (f2): the even lanes subtracted, the odd added
        const Xmm s = wide();
        if (form == 0x66) {
            const uint64_t lo = lanes.add(low(dst), low(s), true);
            const uint64_t hi = lanes.add(high(dst), high(s), false);
            raise();
            dst = halves(lo, hi);
            return;
        }
        Xmm result;
        for (size_t i = 0; i < 4; ++i)
            result[i] = lanes.add(dst[i], s[i], (i & 1) == 0);
        raise();
        dst = result;
        return;
    }
    default: { // 0xe6: CVTTPD2DQ (66), CVTPD2DQ (f2), CVTDQ2PD (f3)
        if (form == 0xf3) {
            const uint64_t s = pair();
            const double d[2] = {double(int32_t(s)), double(int32_t(s >> 32))};
            uint64_t bits[2];
            std::memcpy(bits, d, 16);
            dst = halves(bits[0], bits[1]);
            return;
        }
        const Xmm s = wide();
        const uint32_t lo = lanes.toInteger(low(s), form == 0x66);
        const uint32_t hi = lanes.toInteger(high(s), form == 0x66);
        raise();
        dst = {lo, hi, 0, 0};
        return;
    }
    }
}

} // namespace reluva::x86
