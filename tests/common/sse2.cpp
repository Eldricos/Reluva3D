// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The x86 interpreter's SSE2 and SSE3, hand-encoded, on the Pentium 4s'
// profiles: when each runs, the doubles' rounding modes, flags and NaN
// rules, the conversions, the integer instructions on the XMM registers,
// SSE3's, and the state that's new with them. The expected values are
// worked out from Intel's instruction set reference and SDM volume 1.

#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu_profile.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <vector>

namespace {

using namespace reluva;
using x86::Cpu;
using Xmm = std::array<uint32_t, 4>;

constexpr uint32_t kCode = 0x2000;
constexpr uint32_t kData = 0x3000; // 16-aligned

uint64_t bits(double d) {
    uint64_t b;
    std::memcpy(&b, &d, 8);
    return b;
}

uint32_t bits(float f) {
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

// Two doubles as the four lanes of an XMM register.
Xmm doubles(uint64_t lo, uint64_t hi = 0) {
    return {uint32_t(lo), uint32_t(lo >> 32), uint32_t(hi), uint32_t(hi >> 32)};
}

uint64_t low(const Xmm &x) {
    return x[0] | uint64_t(x[1]) << 32;
}

uint64_t high(const Xmm &x) {
    return x[2] | uint64_t(x[3]) << 32;
}

struct Machine {
    Cpu cpu{16u << 20};
    explicit Machine(const char *profile = "pentium-4-prescott") {
        cpu.setStack(0x100000);
        cpu.cpuProfile = x86::findCpuProfile(profile);
        cpu.osSavesSse = true;
    }
    // Runs `code`, with a RET after it: whether it ran without a fault.
    bool run(std::vector<uint8_t> code) {
        code.push_back(0xc3);
        std::copy(code.begin(), code.end(), cpu.memory().begin() + kCode);
        uint32_t result = 0;
        cpu.forgetCode();
        return !cpu.call(kCode, {}, result);
    }
    // xmm0 = a, xmm1 = b, then the instruction on them: xmm0.
    Xmm binary(std::initializer_list<uint8_t> op, const Xmm &a, const Xmm &b) {
        cpu.sse.xmm[0] = a;
        cpu.sse.xmm[1] = b;
        CHECK(run(op));
        return cpu.sse.xmm[0];
    }
    // The low double of xmm0 op xmm1, under `mxcsr`.
    uint64_t scalar(uint8_t op, uint64_t a, uint64_t b, uint32_t mxcsr = 0x1f80) {
        cpu.sse.mxcsr = mxcsr;
        return low(binary({0xf2, 0x0f, op, 0xc1}, doubles(a), doubles(b)));
    }
    void put(uint32_t a, std::initializer_list<uint32_t> words) {
        for (uint32_t w : words) {
            cpu.write32(a, w);
            a += 4;
        }
    }
};

void push32(std::vector<uint8_t> &code, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        code.push_back(uint8_t(v >> (8 * i)));
}

// The instruction with [disp32] for register r.
std::vector<uint8_t> withMemory(std::initializer_list<uint8_t> head, int r, uint32_t address) {
    std::vector<uint8_t> code(head);
    code.push_back(uint8_t(r << 3 | 5));
    push32(code, address);
    return code;
}

// SSE2 from the Pentium 4, SSE3 from Prescott; and only where the system
// keeps the registers.
void testWhenItRuns() {
    const std::vector<uint8_t> addpd = {0x66, 0x0f, 0x58, 0xc1};
    const std::vector<uint8_t> paddq = {0x66, 0x0f, 0xd4, 0xc1};
    const std::vector<uint8_t> mmxPaddq = {0x0f, 0xd4, 0xc1};
    const std::vector<uint8_t> haddps = {0xf2, 0x0f, 0x7c, 0xc1};
    std::fprintf(stderr, "(faults expected:) ");
    Machine p3("pentium-iii");
    CHECK(!p3.run(addpd) && !p3.run(paddq) && !p3.run(mmxPaddq) && !p3.run(haddps));
    Machine northwood("pentium-4");
    CHECK(northwood.run(addpd) && northwood.run(paddq) && northwood.run(mmxPaddq));
    CHECK(!northwood.run(haddps));
    Machine prescott;
    CHECK(prescott.run(addpd) && prescott.run(haddps));
    CHECK(!prescott.run({0x66, 0x0f, 0x52, 0xc1})); // no RSQRTPD
    CHECK(!prescott.run({0xf3, 0x0f, 0xd0, 0xc1})); // nor an F3 ADDSUB
    prescott.cpu.osSavesSse = false;
    CHECK(!prescott.run(addpd));
    std::fprintf(stderr, "\n");
}

void testDoubles() {
    Machine m;
    const uint64_t one = bits(1.0);
    const uint64_t two = bits(2.0);
    const uint64_t three = bits(3.0);
    // addpd; addsd leaves the upper double.
    Xmm r = m.binary({0x66, 0x0f, 0x58, 0xc1}, doubles(one, two), doubles(two, bits(-0.5)));
    CHECK(low(r) == three && high(r) == bits(1.5));
    r = m.binary({0xf2, 0x0f, 0x58, 0xc1}, doubles(one, three), doubles(two, 9));
    CHECK(low(r) == three && high(r) == three && m.cpu.sse.mxcsr == 0x1f80);
    // 1/3 by each rounding mode, with PE: nearest is ...555, rounded down.
    const uint64_t modes[4] = {0x3fd5555555555555, 0x3fd5555555555555, 0x3fd5555555555556, 0x3fd5555555555555};
    for (uint32_t mode = 0; mode < 4; ++mode) {
        CHECK(m.scalar(0x5e, one, three, 0x1f80 | mode << 13) == modes[mode]);
        CHECK(m.cpu.sse.mxcsr == (0x1f80 | mode << 13 | 0x20));
    }
    // A product by each mode: 1 + 2^-52 squared, 1 + 2^-51 + 2^-104 exactly.
    const uint64_t justOver = 0x3ff0000000000001;
    CHECK(m.scalar(0x59, justOver, justOver) == 0x3ff0000000000002);
    CHECK(m.scalar(0x59, justOver, justOver, 0x5f80) == 0x3ff0000000000003);
    CHECK(m.scalar(0x59, justOver, justOver, 0x7f80) == 0x3ff0000000000002);
    // Overflow: to infinity by nearest, to the largest double toward zero.
    CHECK(m.scalar(0x59, 0x7fe0000000000000, two) == 0x7ff0000000000000 && m.cpu.sse.mxcsr == 0x1fa8);
    CHECK(m.scalar(0x59, 0x7fe0000000000000, two, 0x7f80) == 0x7fefffffffffffff && m.cpu.sse.mxcsr == 0x7fa8);
    // Underflow to a denormal, exactly halved: no UE while masked.
    CHECK(m.scalar(0x59, 0x0010000000000000, bits(0.5)) == 0x0008000000000000 && m.cpu.sse.mxcsr == 0x1f80);
    // Inexact: UE and PE; with flush to zero, 0.
    CHECK(m.scalar(0x59, 0x0010000000000001, bits(0.75)) == 0x000c000000000001 && m.cpu.sse.mxcsr == 0x1fb0);
    CHECK(m.scalar(0x59, 0x8010000000000001, bits(0.75), 0x9f80) == 0x8000000000000000 && m.cpu.sse.mxcsr == 0x9fb0);
    // Tininess after rounding: 2^-1022 times 1 - 2^-53 rounds to 2^-1022,
    // but with no bound on the exponent it would be below it, so UE.
    CHECK(m.scalar(0x59, 0x0010000000000000, 0x3fefffffffffffff) == 0x0010000000000000 && m.cpu.sse.mxcsr == 0x1fb0);
    // A denormal operand: DE; with DAZ, taken as zero.
    CHECK(m.scalar(0x58, 1, 0) == 1 && m.cpu.sse.mxcsr == 0x1f82);
    CHECK(m.scalar(0x58, 1, 0, 0x1fc0) == 0 && m.cpu.sse.mxcsr == 0x1fc0);
    // NaNs: the first source's, quieted, IE for a signaling one; the
    // default NaN for an invalid operation; ZE for division by zero.
    CHECK(m.scalar(0x59, 0x7ff4000000000001, 0xfff8000000000002) == 0x7ffc000000000001 && m.cpu.sse.mxcsr == 0x1f81);
    CHECK(m.scalar(0x59, 0x7ff0000000000000, 0) == 0xfff8000000000000 && m.cpu.sse.mxcsr == 0x1f81);
    CHECK(m.scalar(0x5e, bits(-1.0), 0) == 0xfff0000000000000 && m.cpu.sse.mxcsr == 0x1f84);
    // sqrt; and of a negative, the default NaN.
    CHECK(m.scalar(0x51, 0, bits(2.25)) == bits(1.5) && m.cpu.sse.mxcsr == 0x1f80);
    CHECK(m.scalar(0x51, 0, bits(2.0)) == 0x3ff6a09e667f3bcd && m.cpu.sse.mxcsr == 0x1fa0);
    CHECK(m.scalar(0x51, 0, bits(2.0), 0x5f80) == 0x3ff6a09e667f3bcd);
    CHECK(m.scalar(0x51, 0, bits(-4.0)) == 0xfff8000000000000 && m.cpu.sse.mxcsr == 0x1f81);
    // An exact zero sum is -0 rounding down alone.
    CHECK(m.scalar(0x5c, one, one, 0x3f80) == 0x8000000000000000 && m.scalar(0x5c, one, one) == 0);
    // MIN and MAX: the source for a NaN, IE for a quiet one too.
    CHECK(m.scalar(0x5f, 0x7ff8000000000000, two) == two && m.cpu.sse.mxcsr == 0x1f81);
    // Logic on the bits: andnpd.
    r = m.binary({0x66, 0x0f, 0x55, 0xc1}, doubles(0x8000000000000000), doubles(bits(-2.0), 5));
    CHECK(low(r) == two && high(r) == 5);
}

void testCompares() {
    Machine m;
    const uint64_t one = bits(1.0);
    const uint64_t two = bits(2.0);
    // cmpltpd: 1 < 2, and a quiet NaN, IE for lt.
    Xmm r = m.binary({0x66, 0x0f, 0xc2, 0xc1, 1}, doubles(one, 0x7ff8000000000000), doubles(two, one));
    CHECK(low(r) == ~0ull && high(r) == 0 && m.cpu.sse.mxcsr == 0x1f81);
    // cmpunordsd keeps the upper double.
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0xf2, 0x0f, 0xc2, 0xc1, 3}, doubles(0x7ff8000000000000, 7), doubles(one));
    CHECK(low(r) == ~0ull && high(r) == 7 && m.cpu.sse.mxcsr == 0x1f80);
    // comisd and ucomisd: ZF, PF, CF.
    constexpr uint32_t kZpc = Cpu::ZF | Cpu::PF | Cpu::CF;
    auto flagsOf = [&](uint8_t op, uint64_t a, uint64_t b) {
        m.binary({0x66, 0x0f, op, 0xc1}, doubles(a), doubles(b));
        return m.cpu.eflags & (kZpc | Cpu::OF | Cpu::SF | Cpu::AF);
    };
    CHECK(flagsOf(0x2f, two, one) == 0 && flagsOf(0x2f, one, two) == Cpu::CF && flagsOf(0x2f, one, one) == Cpu::ZF);
    m.cpu.sse.mxcsr = 0x1f80;
    CHECK(flagsOf(0x2e, 0x7ff8000000000000, one) == kZpc && m.cpu.sse.mxcsr == 0x1f80);
    CHECK(flagsOf(0x2f, 0x7ff8000000000000, one) == kZpc && m.cpu.sse.mxcsr == 0x1f81);
}

void testConversions() {
    Machine m;
    // cvtsd2si eax, xmm1 by the mode, cvttsd2si truncated; out of range, the indefinite.
    auto toInteger = [&](uint8_t op, double d) {
        m.cpu.sse.xmm[1] = doubles(bits(d));
        CHECK(m.run({0xf2, 0x0f, op, 0xc1}));
        return m.cpu.reg[Cpu::EAX];
    };
    CHECK(toInteger(0x2d, 2.5) == 2 && toInteger(0x2d, 3.5) == 4 && toInteger(0x2c, -2.7) == uint32_t(-2));
    CHECK(toInteger(0x2d, 2147483647.4) == 0x7fffffffu && m.cpu.sse.mxcsr == 0x1fa0);
    CHECK(toInteger(0x2d, 2147483648.0) == 0x80000000u && m.cpu.sse.mxcsr == 0x1fa1);
    // cvtsi2sd: exact, no flags.
    m.cpu.sse.mxcsr = 0x1f80;
    m.cpu.sse.xmm[0] = doubles(0, 7);
    m.cpu.reg[Cpu::EAX] = uint32_t(-3);
    CHECK(m.run({0xf2, 0x0f, 0x2a, 0xc0}));
    CHECK(low(m.cpu.sse.xmm[0]) == bits(-3.0) && high(m.cpu.sse.xmm[0]) == 7 && m.cpu.sse.mxcsr == 0x1f80);
    // cvtpd2ps: rounded to floats, the upper half cleared; a signaling NaN
    // quieted with its payload's top bits.
    Xmm r = m.binary({0x66, 0x0f, 0x5a, 0xc1}, {9, 9, 9, 9}, doubles(bits(1.0 / 3), 0x7ff4000020000000));
    CHECK(r[0] == 0x3eaaaaab && r[1] == 0x7fe00001 && r[2] == 0 && r[3] == 0 && m.cpu.sse.mxcsr == 0x1fa1);
    // cvtsd2ss of 2^-127 times 2 - 2^-23: to the smallest normal, but tiny
    // with no bound on the exponent, so UE.
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0xf2, 0x0f, 0x5a, 0xc1}, {9, 9, 9, 9}, doubles(0x380fffffe0000000));
    CHECK(r[0] == 0x00800000 && r[1] == 9 && m.cpu.sse.mxcsr == 0x1fb0);
    // cvtps2pd: exact, a NaN's payload kept; a denormal raises DE.
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0x0f, 0x5a, 0xc1}, {}, {bits(0.5f), 0xffc00001, 9, 9});
    CHECK(low(r) == bits(0.5) && high(r) == 0xfff8000020000000 && m.cpu.sse.mxcsr == 0x1f80);
    r = m.binary({0xf3, 0x0f, 0x5a, 0xc1}, doubles(0, 7), {1});
    CHECK(low(r) == 0x36a0000000000000 && high(r) == 7 && m.cpu.sse.mxcsr == 0x1f82);
    // cvtdq2pd, cvttpd2dq, cvtps2dq, cvtdq2ps.
    r = m.binary({0xf3, 0x0f, 0xe6, 0xc1}, {}, {uint32_t(-1), 2, 9, 9});
    CHECK(low(r) == bits(-1.0) && high(r) == bits(2.0));
    r = m.binary({0x66, 0x0f, 0xe6, 0xc1}, {9, 9, 9, 9}, doubles(bits(-1.5), bits(1e10)));
    CHECK((r == Xmm{uint32_t(-1), 0x80000000u, 0, 0}));
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0x66, 0x0f, 0x5b, 0xc1}, {}, {bits(1.5f), bits(2.5f), bits(-1.5f), bits(7.0f)});
    CHECK((r == Xmm{2, 2, uint32_t(-2), 7}) && m.cpu.sse.mxcsr == 0x1fa0);
    r = m.binary({0x0f, 0x5b, 0xc1}, {}, {16777217, uint32_t(-2), 0, 1});
    CHECK(r[0] == bits(16777216.0f) && r[1] == bits(-2.0f) && r[2] == 0 && r[3] == bits(1.0f));
}

void testMoves() {
    Machine m;
    m.put(kData, {1, 2, 3, 4, 5, 6, 7, 8});
    // movapd and movdqa need 16 alignment; movupd and movdqu don't.
    CHECK(m.run(withMemory({0x66, 0x0f, 0x28}, 2, kData)) && (m.cpu.sse.xmm[2] == Xmm{1, 2, 3, 4}));
    CHECK(m.run(withMemory({0xf3, 0x0f, 0x6f}, 3, kData + 4)) && (m.cpu.sse.xmm[3] == Xmm{2, 3, 4, 5}));
    CHECK(m.run(withMemory({0x66, 0x0f, 0x10}, 3, kData + 8)) && (m.cpu.sse.xmm[3] == Xmm{3, 4, 5, 6}));
    std::fprintf(stderr, "(faults expected:) ");
    CHECK(!m.run(withMemory({0x66, 0x0f, 0x6f}, 2, kData + 4)));
    CHECK(!m.run(withMemory({0x66, 0x0f, 0x7f}, 2, kData + 4)));
    std::fprintf(stderr, "\n");
    // movsd xmm2, [kData]: the upper half cleared; movsd xmm2, xmm3 keeps it.
    m.cpu.sse.xmm[2] = {9, 9, 9, 9};
    CHECK(m.run(withMemory({0xf2, 0x0f, 0x10}, 2, kData)) && (m.cpu.sse.xmm[2] == Xmm{1, 2, 0, 0}));
    m.cpu.sse.xmm[2] = {9, 9, 9, 9};
    CHECK(m.run({0xf2, 0x0f, 0x10, 0xd3}) && (m.cpu.sse.xmm[2] == Xmm{3, 4, 9, 9}));
    // movq xmm2, xmm3 and movd xmm2, eax clear the rest; movq [m], xmm.
    CHECK(m.run({0xf3, 0x0f, 0x7e, 0xd3}) && (m.cpu.sse.xmm[2] == Xmm{3, 4, 0, 0}));
    m.cpu.reg[Cpu::EAX] = 0x55;
    CHECK(m.run({0x66, 0x0f, 0x6e, 0xd0}) && (m.cpu.sse.xmm[2] == Xmm{0x55, 0, 0, 0}));
    CHECK(m.run(withMemory({0x66, 0x0f, 0xd6}, 3, kData + 32)) && m.cpu.read32(kData + 36) == 4);
    // movhpd and movlpd; unpcklpd, unpckhpd, shufpd, movmskpd.
    m.cpu.sse.xmm[2] = {9, 9, 9, 9};
    CHECK(m.run(withMemory({0x66, 0x0f, 0x16}, 2, kData + 16)) && (m.cpu.sse.xmm[2] == Xmm{9, 9, 5, 6}));
    const Xmm a = doubles(0x10, 0x11);
    const Xmm b = doubles(0x20, 0x21);
    CHECK((m.binary({0x66, 0x0f, 0x14, 0xc1}, a, b) == doubles(0x10, 0x20)));
    CHECK((m.binary({0x66, 0x0f, 0x15, 0xc1}, a, b) == doubles(0x11, 0x21)));
    CHECK((m.binary({0x66, 0x0f, 0xc6, 0xc1, 1}, a, b) == doubles(0x11, 0x20)));
    m.cpu.sse.xmm[1] = doubles(0x8000000000000000, 1);
    CHECK(m.run({0x66, 0x0f, 0x50, 0xc1}) && m.cpu.reg[Cpu::EAX] == 1);
    // movq2dq xmm0, mm1 and movdq2q mm2, xmm0: the MMX switch.
    m.cpu.mmWrite(1, 0x1122334455667788ull);
    m.cpu.fpu.tags = 0xff;
    CHECK(m.run({0xf3, 0x0f, 0xd6, 0xc1, 0xf2, 0x0f, 0xd6, 0xd0}));
    CHECK(m.cpu.sse.xmm[0] == doubles(0x1122334455667788ull) && m.cpu.mmRead(2) == 0x1122334455667788ull);
    CHECK(m.cpu.fpu.tags == 0);
    // movnti and movntdq; clflush, lfence, mfence.
    m.cpu.reg[Cpu::ECX] = 0xabcd;
    CHECK(m.run(withMemory({0x0f, 0xc3}, 1, kData + 48)) && m.cpu.read32(kData + 48) == 0xabcd);
    CHECK(m.run(withMemory({0x66, 0x0f, 0xe7}, 2, kData + 64)) && m.cpu.read32(kData + 64) == 9);
    CHECK(m.run(withMemory({0x0f, 0xae}, 7, kData)));
    CHECK(m.run({0x0f, 0xae, 0xe8, 0x0f, 0xae, 0xf0}));
}

void testIntegers() {
    Machine m;
    auto xmm = [&](std::initializer_list<uint8_t> op, const Xmm &a, const Xmm &b) { return m.binary(op, a, b); };
    // paddq, psubq, pmuludq: 64-bit lanes and the low doublewords' products.
    CHECK((xmm({0x66, 0x0f, 0xd4, 0xc1}, doubles(~0ull, 1), doubles(1, 2)) == doubles(0, 3)));
    CHECK((xmm({0x66, 0x0f, 0xfb, 0xc1}, doubles(0, 3), doubles(1, 2)) == doubles(~0ull, 1)));
    CHECK((xmm({0x66, 0x0f, 0xf4, 0xc1}, {0xffffffff, 7, 3, 7}, {0xffffffff, 9, 5, 9}) ==
           doubles(0xfffffffe00000001ull, 15)));
    // The MMX form of paddq.
    m.cpu.mmWrite(0, ~0ull);
    m.cpu.mmWrite(1, 2);
    CHECK(m.run({0x0f, 0xd4, 0xc1}) && m.cpu.mmRead(0) == 1);
    // punpcklbw interleaves the low eight bytes; packsswb narrows xmm0's
    // eight words, then xmm1's.
    CHECK((xmm({0x66, 0x0f, 0x60, 0xc1}, {0x03020100, 0x07060504, 9, 9}, {0x13121110, 0x17161514, 9, 9}) ==
           Xmm{0x11011000, 0x13031202, 0x15051404, 0x17071606}));
    CHECK((xmm({0x66, 0x0f, 0x63, 0xc1}, {0x7fff0001, 0x8000ff80, 0, 0}, {0x00020003, 0, 0, 0x00040005}) ==
           Xmm{0x80807f01, 0, 0x00000203, 0x04050000}));
    CHECK((xmm({0x66, 0x0f, 0x6c, 0xc1}, doubles(1, 2), doubles(3, 4)) == doubles(1, 3)));
    // pcmpeqd, pmaxsw, psadbw (a sum for each half).
    CHECK((xmm({0x66, 0x0f, 0x76, 0xc1}, {1, 2, 3, 4}, {1, 0, 3, 0}) == Xmm{~0u, 0, ~0u, 0}));
    CHECK((xmm({0x66, 0x0f, 0xee, 0xc1}, {0x80000001, 0, 0x7fff, 0}, {0x00017fff, 0, 0x8000, 0}) ==
           Xmm{0x00017fff, 0, 0x7fff, 0}));
    CHECK((xmm({0x66, 0x0f, 0xf6, 0xc1}, {0x000000ff, 0, 0, 0x01000000}, {0, 0, 0, 0}) == Xmm{0xff, 0, 1, 0}));
    // Shifts: by xmm1's low 64 bits, each half; by bytes, all 128 bits.
    CHECK((xmm({0x66, 0x0f, 0xf3, 0xc1}, doubles(1, 0x8000000000000001), doubles(4, 99)) == doubles(16, 16)));
    CHECK((xmm({0x66, 0x0f, 0xd2, 0xc1}, {0x80, 0x80, 0x80, 0x80}, doubles(32)) == Xmm{0, 0, 0, 0}));
    m.cpu.sse.xmm[1] = {0x03020100, 0x07060504, 0x0b0a0908, 0x0f0e0d0c};
    CHECK(m.run({0x66, 0x0f, 0x73, 0xd9, 5})); // psrldq xmm1, 5
    CHECK((m.cpu.sse.xmm[1] == Xmm{0x08070605, 0x0c0b0a09, 0x000f0e0d, 0}));
    CHECK(m.run({0x66, 0x0f, 0x73, 0xf9, 9})); // pslldq xmm1, 9
    CHECK((m.cpu.sse.xmm[1] == Xmm{0, 0, 0x07060500, 0x0b0a0908}));
    CHECK(m.run({0x66, 0x0f, 0x71, 0xe1, 4})); // psraw xmm1, 4
    CHECK((m.cpu.sse.xmm[1] == Xmm{0, 0, 0x00700050, 0x00b00090}));
    // pshufd, pshufhw, pshuflw.
    CHECK((xmm({0x66, 0x0f, 0x70, 0xc1, 0x1b}, {}, {1, 2, 3, 4}) == Xmm{4, 3, 2, 1}));
    CHECK(
        (xmm({0xf3, 0x0f, 0x70, 0xc1, 0x1b}, {}, {1, 2, 0x00020001, 0x00040003}) == Xmm{1, 2, 0x00030004, 0x00010002}));
    CHECK(
        (xmm({0xf2, 0x0f, 0x70, 0xc1, 0x1b}, {}, {0x00020001, 0x00040003, 5, 6}) == Xmm{0x00030004, 0x00010002, 5, 6}));
    // pmovmskb eax, xmm1: sixteen bits; pinsrw and pextrw, words 0 to 7.
    m.cpu.sse.xmm[1] = {0x80, 0, 0, 0x80000000};
    CHECK(m.run({0x66, 0x0f, 0xd7, 0xc1}) && m.cpu.reg[Cpu::EAX] == 0x8001);
    m.cpu.sse.xmm[0] = {};
    m.cpu.reg[Cpu::EAX] = 0x1234abcd;
    CHECK(m.run({0x66, 0x0f, 0xc4, 0xc0, 7, 0x66, 0x0f, 0xc5, 0xc8, 7}));
    CHECK((m.cpu.sse.xmm[0] == Xmm{0, 0, 0, 0xabcd0000}) && m.cpu.reg[Cpu::ECX] == 0xabcd);
    // maskmovdqu xmm0, xmm1 to [edi].
    m.put(kData, {0, 0, 0, 0});
    m.cpu.reg[Cpu::EDI] = kData;
    m.cpu.sse.xmm[0] = {0x44332211, 0x88776655, 0xccbbaa99, 0x00ffeedd};
    m.cpu.sse.xmm[1] = {0x800000ff, 0, 0, 0x80000000};
    CHECK(m.run({0x66, 0x0f, 0xf7, 0xc1}));
    CHECK(m.cpu.read32(kData) == 0x44000011 && m.cpu.read32(kData + 4) == 0 && m.cpu.read32(kData + 12) == 0);
}

void testSse3() {
    Machine m;
    const uint32_t one = bits(1.0f);
    const uint32_t two = bits(2.0f);
    const uint32_t three = bits(3.0f);
    // haddps: xmm0's pairs, then xmm1's; hsubpd; addsubps.
    Xmm r = m.binary({0xf2, 0x0f, 0x7c, 0xc1}, {one, two, three, one}, {two, two, one, 0});
    CHECK(r[0] == three && r[1] == bits(4.0f) && r[2] == bits(4.0f) && r[3] == one);
    r = m.binary({0x66, 0x0f, 0x7d, 0xc1}, doubles(bits(5.0), bits(2.0)), doubles(bits(1.0), bits(4.0)));
    CHECK(low(r) == bits(3.0) && high(r) == bits(-3.0));
    r = m.binary({0xf2, 0x0f, 0xd0, 0xc1}, {three, three, three, three}, {one, one, two, two});
    CHECK(r[0] == two && r[1] == bits(4.0f) && r[2] == one && r[3] == bits(5.0f));
    // movddup, movsldup, movshdup.
    CHECK((m.binary({0xf2, 0x0f, 0x12, 0xc1}, {}, doubles(0x1122, 9)) == doubles(0x1122, 0x1122)));
    CHECK((m.binary({0xf3, 0x0f, 0x12, 0xc1}, {}, {1, 2, 3, 4}) == Xmm{1, 1, 3, 3}));
    CHECK((m.binary({0xf3, 0x0f, 0x16, 0xc1}, {}, {1, 2, 3, 4}) == Xmm{2, 2, 4, 4}));
    // lddqu from anywhere.
    m.put(kData, {1, 2, 3, 4, 5});
    CHECK(m.run(withMemory({0xf2, 0x0f, 0xf0}, 2, kData + 4)) && (m.cpu.sse.xmm[2] == Xmm{2, 3, 4, 5}));
    // fisttp m32 truncates whatever the x87's rounding.
    m.put(kData, {0});
    m.cpu.fpu.control = 0x0b7f; // rounding down
    m.cpu.fpu.top = 0;
    m.cpu.fpu.tags = 0xff;
    m.cpu.fpuPush(-2.75);
    CHECK(m.run(withMemory({0xdb}, 1, kData)) && m.cpu.read32(kData) == uint32_t(-2));
}

// The Pentium 4's MXCSR has DAZ, and FXSAVE says so in MXCSR_MASK.
void testState() {
    Machine m("pentium-4");
    m.put(kData, {0x1fc0});
    CHECK(m.run(withMemory({0x0f, 0xae}, 2, kData)) && m.cpu.sse.mxcsr == 0x1fc0);
    const uint32_t area = kData + 0x100;
    CHECK(m.run(withMemory({0x0f, 0xae}, 0, area)));
    CHECK(m.cpu.read32(area + 24) == 0x1fc0 && m.cpu.read32(area + 28) == 0xffff);
    // Bits past it are still reserved.
    m.put(kData, {0x10000});
    std::fprintf(stderr, "(a fault expected:) ");
    CHECK(!m.run(withMemory({0x0f, 0xae}, 2, kData)));
    std::fprintf(stderr, "\n");
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.sse2",
                                        {
                                            {"when it runs", [](const std::filesystem::path &) { testWhenItRuns(); }},
                                            {"doubles", [](const std::filesystem::path &) { testDoubles(); }},
                                            {"compares", [](const std::filesystem::path &) { testCompares(); }},
                                            {"conversions", [](const std::filesystem::path &) { testConversions(); }},
                                            {"moves", [](const std::filesystem::path &) { testMoves(); }},
                                            {"integers", [](const std::filesystem::path &) { testIntegers(); }},
                                            {"sse3", [](const std::filesystem::path &) { testSse3(); }},
                                            {"state", [](const std::filesystem::path &) { testState(); }},
                                        });
