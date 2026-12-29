// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The x86 interpreter's SSE, hand-encoded, on a Pentium III's profile:
// when it runs, the rounding modes, the flags and x86's NaN rules, the
// conversions and their MMX switch, the moves and their alignment, SSE's
// MMX-register instructions, MXCSR, FXSAVE and FXRSTOR, and the thread
// context. The expected values are worked out from Intel's instruction set
// reference and SDM volume 1.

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

uint32_t bits(float f) {
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

struct Machine {
    Cpu cpu{16u << 20};
    Machine() {
        cpu.setStack(0x100000);
        cpu.cpuProfile = x86::findCpuProfile("pentium-iii");
        cpu.osSavesSse = true;
    }
    // Runs `code`, with a RET after it: whether it ran without a fault.
    bool run(std::vector<uint8_t> code) {
        code.push_back(0xc3);
        std::copy(code.begin(), code.end(), cpu.memory().begin() + kCode);
        uint32_t result = 0;
        return !cpu.call(kCode, {}, result);
    }
    // xmm0 = a, xmm1 = b, then the instruction on them: xmm0.
    Xmm binary(std::initializer_list<uint8_t> op, const Xmm &a, const Xmm &b) {
        cpu.sse.xmm[0] = a;
        cpu.sse.xmm[1] = b;
        CHECK(run(op));
        return cpu.sse.xmm[0];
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

// 0f op with [disp32] for register r, after any prefix.
std::vector<uint8_t> withMemory(std::initializer_list<uint8_t> head, int r, uint32_t address) {
    std::vector<uint8_t> code(head);
    code.push_back(uint8_t(r << 3 | 5));
    push32(code, address);
    return code;
}

// Only with SSE reported and kept by the system; FXSAVE with FXSR alone.
void testWhenItRuns() {
    Machine m;
    const std::vector<uint8_t> xorps = {0x0f, 0x57, 0xc0};
    CHECK(m.run(xorps));
    m.cpu.osSavesSse = false; // Windows 95
    std::fprintf(stderr, "(faults expected:) ");
    CHECK(!m.run(xorps));
    std::vector<uint8_t> save = withMemory({0x0f, 0xae}, 0, kData);
    CHECK(m.run(save)); // FXSAVE: the processor's, whatever the system
    m.cpu.osSavesSse = true;
    for (const char *id : {"pentium-ii", "k6"}) {
        m.cpu.cpuProfile = x86::findCpuProfile(id);
        CHECK(!m.run(xorps));
        CHECK(!m.run(save));
    }
    m.cpu.cpuProfile = nullptr; // Reluva's usual Pentium
    CHECK(!m.run(xorps));
    // The 66 and F2 forms are SSE2's, not yet run.
    m.cpu.cpuProfile = x86::findCpuProfile("pentium-iii");
    CHECK(!m.run({0x66, 0x0f, 0x58, 0xc1}));
    CHECK(!m.run({0xf2, 0x0f, 0x58, 0xc1}));
    CHECK(!m.run({0xf3, 0x0f, 0x54, 0xc1})); // no scalar ANDPS
    std::fprintf(stderr, "\n");
}

void testArithmetic() {
    Machine m;
    const uint32_t one = bits(1.0f);
    const uint32_t two = bits(2.0f);
    const uint32_t three = bits(3.0f);
    // addps; addss leaves the upper three lanes.
    Xmm r = m.binary({0x0f, 0x58, 0xc1}, {one, two, three, one}, {two, one, bits(-3.0f), bits(0.5f)});
    CHECK(r[0] == three && r[1] == three && r[2] == 0 && r[3] == bits(1.5f));
    r = m.binary({0xf3, 0x0f, 0x58, 0xc1}, {one, two, three, one}, {two, 9, 9, 9});
    CHECK(r[0] == three && r[1] == two && r[2] == three && r[3] == one);
    CHECK(m.cpu.sse.mxcsr == 0x1f80); // all exact
    // 1/3 by each rounding mode, with PE: nearest is 0x3eaaaaab, rounded up.
    const uint32_t modes[4] = {0x3eaaaaab, 0x3eaaaaaa, 0x3eaaaaab, 0x3eaaaaaa};
    for (uint32_t mode = 0; mode < 4; ++mode) {
        m.cpu.sse.mxcsr = 0x1f80 | mode << 13;
        r = m.binary({0xf3, 0x0f, 0x5e, 0xc1}, {one}, {three});
        CHECK(r[0] == modes[mode]);
        CHECK(m.cpu.sse.mxcsr == (0x1f80 | mode << 13 | 0x20));
    }
    // Overflow: to infinity by nearest, to the largest float toward zero.
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0xf3, 0x0f, 0x59, 0xc1}, {0x7f000000}, {0x7f000000});
    CHECK(r[0] == 0x7f800000 && m.cpu.sse.mxcsr == 0x1fa8);
    m.cpu.sse.mxcsr = 0x7f80;
    r = m.binary({0xf3, 0x0f, 0x59, 0xc1}, {0x7f000000}, {0x7f000000});
    CHECK(r[0] == 0x7f7fffff && m.cpu.sse.mxcsr == 0x7fa8);
    // Underflow to a denormal; with flush to zero, to 0.
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0xf3, 0x0f, 0x59, 0xc1}, {0x00800001}, {bits(0.75f)});
    CHECK(r[0] == 0x00600001 && m.cpu.sse.mxcsr == 0x1fb0);
    m.cpu.sse.mxcsr = 0x9f80;
    r = m.binary({0xf3, 0x0f, 0x59, 0xc1}, {0x80800001}, {bits(0.75f)});
    CHECK(r[0] == 0x80000000 && m.cpu.sse.mxcsr == 0x9fb0);
    // A denormal operand: DE, and with DAZ none, taken as zero.
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0xf3, 0x0f, 0x58, 0xc1}, {1}, {0});
    CHECK(r[0] == 1 && m.cpu.sse.mxcsr == 0x1f82);
    m.cpu.sse.mxcsr = 0x1fc0;
    r = m.binary({0xf3, 0x0f, 0x58, 0xc1}, {1}, {0});
    CHECK(r[0] == 0 && m.cpu.sse.mxcsr == 0x1fc0);
    // NaNs: the first source's, quieted, IE for a signaling one; the
    // default NaN for an invalid operation; ZE for division by zero.
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0x0f, 0x59, 0xc1}, {0x7fa00001, one, 0x7f800000, one}, {0xffc00002, 0xffc00003, 0, 0});
    CHECK(r[0] == 0x7fe00001 && r[1] == 0xffc00003 && r[2] == 0xffc00000 && r[3] == 0);
    CHECK(m.cpu.sse.mxcsr == 0x1f81);
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0x0f, 0x5e, 0xc1}, {one, bits(-1.0f), 0, one}, {0, 0, 0, one});
    CHECK(r[0] == 0x7f800000 && r[1] == 0xff800000 && r[2] == 0xffc00000 && r[3] == one);
    CHECK(m.cpu.sse.mxcsr == 0x1f85);
    // sqrt; an exact zero sum is -0 rounding down alone.
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0x0f, 0x51, 0xc1}, {}, {bits(4.0f), bits(-4.0f), 0x80000000, 0x7f800000});
    CHECK(r[0] == two && r[1] == 0xffc00000 && r[2] == 0x80000000 && r[3] == 0x7f800000);
    m.cpu.sse.mxcsr = 0x3f80;
    r = m.binary({0xf3, 0x0f, 0x5c, 0xc1}, {one}, {one});
    CHECK(r[0] == 0x80000000);
    // MIN and MAX: the source for a NaN or two zeros.
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0x0f, 0x5f, 0xc1}, {one, 0x7fc00000, 0, three}, {two, one, 0x80000000, two});
    CHECK(r[0] == two && r[1] == one && r[2] == 0x80000000 && r[3] == three && m.cpu.sse.mxcsr == 0x1f81);
    // RCP and RSQRT: no flags, zero to infinity.
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0x0f, 0x53, 0xc1}, {}, {bits(4.0f), 0x80000000, 0x7f800000, 1});
    CHECK(r[0] == bits(0.25f) && r[1] == 0xff800000 && r[2] == 0 && r[3] == 0x7f800000);
    r = m.binary({0x0f, 0x52, 0xc1}, {}, {bits(4.0f), bits(-4.0f), 0, 0});
    CHECK(r[0] == bits(0.5f) && r[1] == 0xffc00000 && r[2] == 0x7f800000 && m.cpu.sse.mxcsr == 0x1f80);
    // Logic.
    r = m.binary({0x0f, 0x55, 0xc1}, {0xff00ff00, 0, 0, 0}, {0x12345678, 1, 2, 3});
    CHECK(r[0] == 0x00340078 && r[3] == 3);
}

void testCompares() {
    Machine m;
    const uint32_t one = bits(1.0f);
    const uint32_t two = bits(2.0f);
    // cmpltps: lanes 1 < 2, 2 < 1, NaN, equal; a quiet NaN raises IE for lt.
    Xmm r = m.binary({0x0f, 0xc2, 0xc1, 1}, {one, two, 0x7fc00000, one}, {two, one, one, one});
    CHECK(r[0] == ~0u && r[1] == 0 && r[2] == 0 && r[3] == 0 && m.cpu.sse.mxcsr == 0x1f81);
    m.cpu.sse.mxcsr = 0x1f80;
    r = m.binary({0x0f, 0xc2, 0xc1, 4}, {one, two, 0x7fc00000, one}, {two, one, one, one}); // neq: not for a quiet one
    CHECK(r[0] == ~0u && r[1] == ~0u && r[2] == ~0u && r[3] == 0 && m.cpu.sse.mxcsr == 0x1f80);
    r = m.binary({0xf3, 0x0f, 0xc2, 0xc1, 3}, {0x7fc00000, 5, 6, 7}, {one}); // cmpunordss
    CHECK(r[0] == ~0u && r[1] == 5);
    // comiss and ucomiss: ZF, PF, CF.
    constexpr uint32_t kZpc = Cpu::ZF | Cpu::PF | Cpu::CF;
    auto flagsOf = [&](uint8_t op, uint32_t a, uint32_t b) {
        m.binary({0x0f, op, 0xc1}, {a}, {b});
        return m.cpu.eflags & (kZpc | Cpu::OF | Cpu::SF | Cpu::AF);
    };
    CHECK(flagsOf(0x2f, two, one) == 0);
    CHECK(flagsOf(0x2f, one, two) == Cpu::CF);
    CHECK(flagsOf(0x2f, one, one) == Cpu::ZF);
    m.cpu.sse.mxcsr = 0x1f80;
    CHECK(flagsOf(0x2e, 0x7fc00000, one) == kZpc && m.cpu.sse.mxcsr == 0x1f80);
    CHECK(flagsOf(0x2f, 0x7fc00000, one) == kZpc && m.cpu.sse.mxcsr == 0x1f81);
}

void testConversions() {
    Machine m;
    // cvtss2si eax, xmm1 by the mode; cvttss2si truncates; out of range, the indefinite.
    auto toInteger = [&](uint8_t op, uint32_t f) {
        m.cpu.sse.xmm[1][0] = f;
        CHECK(m.run({0xf3, 0x0f, op, 0xc1}));
        return m.cpu.reg[Cpu::EAX];
    };
    CHECK(toInteger(0x2d, bits(2.5f)) == 2 && toInteger(0x2d, bits(3.5f)) == 4);
    CHECK(toInteger(0x2d, bits(-2.5f)) == uint32_t(-2) && toInteger(0x2c, bits(-2.7f)) == uint32_t(-2));
    m.cpu.sse.mxcsr = 0x3f80; // down
    CHECK(toInteger(0x2d, bits(2.5f)) == 2 && toInteger(0x2d, bits(-2.5f)) == uint32_t(-3));
    m.cpu.sse.mxcsr = 0x1f80;
    CHECK(toInteger(0x2d, bits(3e9f)) == 0x80000000u && toInteger(0x2c, 0x7fc00000) == 0x80000000u);
    CHECK(m.cpu.sse.mxcsr == 0x1f81);
    // cvtsi2ss xmm0, eax: rounded by the mode.
    m.cpu.sse.mxcsr = 0x1f80;
    m.cpu.sse.xmm[0] = {0, 7, 7, 7};
    m.cpu.reg[Cpu::EAX] = 16777217; // 2^24 + 1
    CHECK(m.run({0xf3, 0x0f, 0x2a, 0xc0}));
    CHECK(m.cpu.sse.xmm[0][0] == bits(16777216.0f) && m.cpu.sse.xmm[0][1] == 7 && m.cpu.sse.mxcsr == 0x1fa0);
    m.cpu.sse.mxcsr = 0x5f80; // up
    CHECK(m.run({0xf3, 0x0f, 0x2a, 0xc0}));
    CHECK(m.cpu.sse.xmm[0][0] == bits(16777218.0f));
    // cvtpi2ps xmm0, mm1 and cvtps2pi mm2, xmm0: the MMX registers, which
    // the x87 then sees all in use, the stack top 0.
    m.cpu.sse.mxcsr = 0x1f80;
    m.cpu.mmWrite(1, uint64_t(uint32_t(-5)) << 32 | 9);
    m.cpu.fpu.tags = 0xff;
    m.cpu.fpu.top = 3;
    CHECK(m.run({0x0f, 0x2a, 0xc1, 0x0f, 0x2d, 0xd0}));
    CHECK(m.cpu.sse.xmm[0][0] == bits(9.0f) && m.cpu.sse.xmm[0][1] == bits(-5.0f));
    CHECK(m.cpu.mmRead(2) == (uint64_t(uint32_t(-5)) << 32 | 9));
    CHECK(m.cpu.fpu.tags == 0 && m.cpu.fpu.top == 0);
}

void testMoves() {
    Machine m;
    m.put(kData, {1, 2, 3, 4, 5, 6, 7, 8});
    // movaps xmm2, [kData]; movups xmm3, [kData + 4]; movaps from kData + 4 faults.
    std::vector<uint8_t> code = withMemory({0x0f, 0x28}, 2, kData);
    const std::vector<uint8_t> unaligned = withMemory({0x0f, 0x10}, 3, kData + 4);
    code.insert(code.end(), unaligned.begin(), unaligned.end());
    CHECK(m.run(code));
    CHECK((m.cpu.sse.xmm[2] == Xmm{1, 2, 3, 4}) && (m.cpu.sse.xmm[3] == Xmm{2, 3, 4, 5}));
    std::fprintf(stderr, "(a fault expected:) ");
    CHECK(!m.run(withMemory({0x0f, 0x28}, 2, kData + 4)));
    std::fprintf(stderr, "\n");
    // movss xmm2, [kData + 16]: the upper lanes cleared; from a register, kept.
    CHECK(m.run(withMemory({0xf3, 0x0f, 0x10}, 2, kData + 16)));
    CHECK((m.cpu.sse.xmm[2] == Xmm{5, 0, 0, 0}));
    CHECK(m.run({0xf3, 0x0f, 0x10, 0xd3})); // movss xmm2, xmm3
    CHECK((m.cpu.sse.xmm[2] == Xmm{2, 0, 0, 0}));
    // movhps xmm2, [kData]; movlps [kData + 32], xmm3; movaps [kData + 48], xmm2.
    code = withMemory({0x0f, 0x16}, 2, kData);
    for (const std::vector<uint8_t> &more :
         {withMemory({0x0f, 0x13}, 3, kData + 32), withMemory({0x0f, 0x29}, 2, kData + 48)})
        code.insert(code.end(), more.begin(), more.end());
    CHECK(m.run(code));
    CHECK((m.cpu.sse.xmm[2] == Xmm{2, 0, 1, 2}));
    CHECK(m.cpu.read32(kData + 32) == 2 && m.cpu.read32(kData + 36) == 3 && m.cpu.read32(kData + 56) == 1);
    // movhlps, movlhps, unpcklps, unpckhps, shufps, movmskps.
    const Xmm a = {0x10, 0x11, 0x12, 0x13};
    const Xmm b = {0x20, 0x21, 0x22, 0x23};
    CHECK((m.binary({0x0f, 0x12, 0xc1}, a, b) == Xmm{0x22, 0x23, 0x12, 0x13}));
    CHECK((m.binary({0x0f, 0x16, 0xc1}, a, b) == Xmm{0x10, 0x11, 0x20, 0x21}));
    CHECK((m.binary({0x0f, 0x14, 0xc1}, a, b) == Xmm{0x10, 0x20, 0x11, 0x21}));
    CHECK((m.binary({0x0f, 0x15, 0xc1}, a, b) == Xmm{0x12, 0x22, 0x13, 0x23}));
    CHECK((m.binary({0x0f, 0xc6, 0xc1, 0x1b}, a, b) == Xmm{0x13, 0x12, 0x21, 0x20}));
    m.cpu.sse.xmm[1] = {0x80000000, 0, 0xffffffff, 0x7fffffff};
    CHECK(m.run({0x0f, 0x50, 0xc1})); // movmskps eax, xmm1
    CHECK(m.cpu.reg[Cpu::EAX] == 5);
}

void testMmxExtensions() {
    Machine m;
    auto mmx = [&](std::initializer_list<uint8_t> op, uint64_t a, uint64_t b) {
        m.cpu.mmWrite(0, a);
        m.cpu.mmWrite(1, b);
        CHECK(m.run(op));
        return m.cpu.mmRead(0);
    };
    CHECK(mmx({0x0f, 0x70, 0xc1, 0x1b}, 0, 0x4444333322221111ull) == 0x1111222233334444ull);               // pshufw
    CHECK(mmx({0x0f, 0xda, 0xc1}, 0x01ff00800000ff10ull, 0x02fe0170ff00ff20ull) == 0x01fe00700000ff10ull); // pminub
    CHECK(mmx({0x0f, 0xee, 0xc1}, 0x8000000100020003ull, 0x7fff000200010004ull) == 0x7fff000200020004ull); // pmaxsw
    CHECK(mmx({0x0f, 0xe0, 0xc1}, 0x00ff000300000001ull, 0x00ff000400000002ull) == 0x00ff000400000002ull); // pavgb
    CHECK(mmx({0x0f, 0xe4, 0xc1}, 0xffff800000020000ull, 0xffff000200030000ull) == 0xfffe000100000000ull); // pmulhuw
    CHECK(mmx({0x0f, 0xf6, 0xc1}, 0x0000000000ff0a05ull, 0x00000000000005ffull) == 0xfa + 5 + 0xff);       // psadbw
    // pmovmskb eax, mm1; pinsrw mm0, eax, 2; pextrw ecx, mm0, 2.
    m.cpu.mmWrite(1, 0x80000000000080ffull);
    CHECK(m.run({0x0f, 0xd7, 0xc1}));
    CHECK(m.cpu.reg[Cpu::EAX] == 0x83);
    m.cpu.mmWrite(0, 0);
    m.cpu.reg[Cpu::EAX] = 0x1234abcd;
    CHECK(m.run({0x0f, 0xc4, 0xc0, 2, 0x0f, 0xc5, 0xc8, 2}));
    CHECK(m.cpu.mmRead(0) == 0x0000abcd00000000ull && m.cpu.reg[Cpu::ECX] == 0xabcd);
    // maskmovq mm0, mm1 to [edi]: the bytes whose mask byte's top bit is set.
    m.put(kData, {0, 0});
    m.cpu.reg[Cpu::EDI] = kData;
    m.cpu.mmWrite(0, 0x8877665544332211ull);
    m.cpu.mmWrite(1, 0x80000000000080ffull);
    CHECK(m.run({0x0f, 0xf7, 0xc1}));
    CHECK(m.cpu.read32(kData) == 0x2211 && m.cpu.read32(kData + 4) == 0x88000000);
    // Without SSE, a Pentium II's MMX hasn't them.
    m.cpu.cpuProfile = x86::findCpuProfile("pentium-ii");
    std::fprintf(stderr, "(a fault expected:) ");
    CHECK(!m.run({0x0f, 0xe0, 0xc1}));
    std::fprintf(stderr, "\n");
}

// LDMXCSR and STMXCSR; an unmasked exception; FXSAVE's layout and FXRSTOR;
// the thread's context.
void testState() {
    Machine m;
    m.put(kData, {0x7f80});
    std::vector<uint8_t> code = withMemory({0x0f, 0xae}, 2, kData); // ldmxcsr
    const std::vector<uint8_t> store = withMemory({0x0f, 0xae}, 3, kData + 4);
    code.insert(code.end(), store.begin(), store.end());
    CHECK(m.run(code));
    CHECK(m.cpu.sse.mxcsr == 0x7f80 && m.cpu.read32(kData + 4) == 0x7f80);
    // DAZ isn't the Pentium III's: a fault.
    m.put(kData, {0x1fc0});
    std::fprintf(stderr, "(faults expected:) ");
    CHECK(!m.run(withMemory({0x0f, 0xae}, 2, kData)));
    // Division by zero unmasked: ZE set, the destination left.
    m.cpu.sse.mxcsr = 0x1d80;
    m.cpu.sse.xmm[0] = {bits(1.0f), 0, 0, 0};
    m.cpu.sse.xmm[1] = {};
    CHECK(!m.run({0xf3, 0x0f, 0x5e, 0xc1}));
    CHECK(m.cpu.sse.xmm[0][0] == bits(1.0f) && m.cpu.sse.mxcsr == 0x1d84);
    std::fprintf(stderr, "\n");
    // FXSAVE: the control and status words, the abridged tags, MXCSR, the
    // mask 0, st(0) and xmm7.
    m.cpu.sse.mxcsr = 0x1f80;
    m.cpu.sse.xmm[7] = {0x11, 0x22, 0x33, 0x44};
    CHECK(m.run({0xd9, 0xe8})); // fld1
    const uint32_t area = kData + 0x100;
    CHECK(m.run(withMemory({0x0f, 0xae}, 0, area)));
    CHECK(m.cpu.read32(area) == (0x027fu | uint32_t(7u << 11) << 16)); // the top 7 after a push
    CHECK(m.cpu.read8(area + 4) == 0x80 && m.cpu.read32(area + 24) == 0x1f80 && m.cpu.read32(area + 28) == 0);
    CHECK(m.cpu.read32(area + 36) == 0x80000000u && m.cpu.read16(area + 40) == 0x3fff); // 1.0 in 80 bits
    CHECK(m.cpu.read32(area + 160 + 7 * 16) == 0x11 && m.cpu.read32(area + 160 + 7 * 16 + 12) == 0x44);
    // FXRSTOR brings them back.
    m.cpu.sse.xmm[7] = {};
    m.cpu.sse.mxcsr = 0x3f80;
    CHECK(m.run({0xdd, 0xd8})); // fstp st(0)
    CHECK(m.run(withMemory({0x0f, 0xae}, 1, area)));
    CHECK((m.cpu.sse.xmm[7] == Xmm{0x11, 0x22, 0x33, 0x44}) && m.cpu.sse.mxcsr == 0x1f80);
    CHECK(m.cpu.fpu.top == 7 && m.cpu.fpu.tags == 0x7f && m.cpu.fpu.regs[7] == 1.0);
    std::fprintf(stderr, "(a fault expected:) ");
    CHECK(!m.run(withMemory({0x0f, 0xae}, 0, area + 8)));
    std::fprintf(stderr, "\n");
    // A thread's context has the SSE state.
    const Cpu::Context saved = m.cpu.saveContext();
    m.cpu.sse.xmm[7] = {};
    m.cpu.sse.mxcsr = 0;
    m.cpu.loadContext(saved);
    CHECK(m.cpu.sse.xmm[7][3] == 0x44 && m.cpu.sse.mxcsr == 0x1f80);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.sse", {
                                  {"when it runs", [](const std::filesystem::path &) { testWhenItRuns(); }},
                                  {"arithmetic", [](const std::filesystem::path &) { testArithmetic(); }},
                                  {"compares", [](const std::filesystem::path &) { testCompares(); }},
                                  {"conversions", [](const std::filesystem::path &) { testConversions(); }},
                                  {"moves", [](const std::filesystem::path &) { testMoves(); }},
                                  {"mmx extensions", [](const std::filesystem::path &) { testMmxExtensions(); }},
                                  {"state", [](const std::filesystem::path &) { testState(); }},
                              });
