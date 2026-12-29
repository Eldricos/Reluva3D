// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The x86 interpreter's 3DNow!, the Athlon's additions to it and AMD's MMX
// extensions, hand-encoded, on the AMD profiles: where each runs, the
// manual's numeric ranges (zeros, results held to zero or the largest
// float, their signs), the compares, conversions and estimates, its
// worked examples, and the Athlon's FXSAVE without SSE. The expected
// values are from AMD's 3DNow! Technology Manual (21928G) and its
// extensions (22466D).

#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu_profile.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <vector>

namespace {

using namespace reluva;
using x86::Cpu;

constexpr uint32_t kCode = 0x2000;
constexpr uint32_t kData = 0x3000; // 16-aligned
constexpr uint32_t kLargest = 0x7f7fffff;

uint32_t bits(float f) {
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

uint64_t pair(uint32_t low, uint32_t high) {
    return low | uint64_t(high) << 32;
}

uint32_t low(uint64_t v) {
    return uint32_t(v);
}

uint32_t high(uint64_t v) {
    return uint32_t(v >> 32);
}

struct Machine {
    Cpu cpu{16u << 20};
    explicit Machine(const char *profile = "athlon") {
        cpu.setStack(0x100000);
        cpu.cpuProfile = x86::findCpuProfile(profile);
        cpu.osSavesSse = true;
    }
    // Runs `code`, with a RET after it: whether it ran without a fault.
    bool run(std::vector<uint8_t> code) {
        code.push_back(0xc3);
        std::copy(code.begin(), code.end(), cpu.memory().begin() + kCode);
        cpu.forgetCode();
        uint32_t result = 0;
        return !cpu.call(kCode, {}, result);
    }
    // mm0 = a, mm1 = b, then the 3DNow! instruction with `suffix` on them: mm0.
    uint64_t op(uint8_t suffix, uint64_t a, uint64_t b) {
        cpu.mmWrite(0, a);
        cpu.mmWrite(1, b);
        CHECK(run({0x0f, 0x0f, 0xc1, suffix}));
        return cpu.mmRead(0);
    }
    // The same on the low floats alone.
    uint32_t op1(uint8_t suffix, uint32_t a, uint32_t b) { return low(op(suffix, a, b)); }
};

constexpr uint8_t kPfadd = 0x9e;
constexpr uint8_t kPfsub = 0x9a;
constexpr uint8_t kPfsubr = 0xaa;
constexpr uint8_t kPfmul = 0xb4;

// 3DNow! from the K6-2, its extensions and AMD's MMX from the Athlon; SSE
// on the Athlon XP only, and where the system keeps it.
void testWhenItRuns() {
    const std::vector<uint8_t> pfadd = {0x0f, 0x0f, 0xc1, 0x9e};
    const std::vector<uint8_t> femms = {0x0f, 0x0e};
    const std::vector<uint8_t> pswapd = {0x0f, 0x0f, 0xc1, 0xbb};
    const std::vector<uint8_t> pshufw = {0x0f, 0x70, 0xc1, 0x1b};
    const std::vector<uint8_t> sfence = {0x0f, 0xae, 0xf8};
    const std::vector<uint8_t> xorps = {0x0f, 0x57, 0xc0};
    std::fprintf(stderr, "(faults expected:) ");
    for (const char *id : {"pentium-iii", "pentium-4-prescott", "k6"}) {
        Machine m(id);
        CHECK(!m.run(pfadd) && !m.run(femms) && !m.run({0x0f, 0x0d, 0x00}));
    }
    Machine k62("k6-2");
    CHECK(k62.run(pfadd) && k62.run(femms) && k62.run({0x0f, 0x0d, 0x08})); // prefetchw [eax]
    CHECK(!k62.run(pswapd) && !k62.run(pshufw) && !k62.run(sfence) && !k62.run(xorps));
    Machine athlon;
    CHECK(athlon.run(pfadd) && athlon.run(pswapd) && athlon.run(pshufw) && athlon.run(sfence));
    CHECK(athlon.run({0x0f, 0x18, 0x00})); // prefetchnta [eax]
    CHECK(!athlon.run(xorps));
    Machine xp("athlon-xp");
    CHECK(xp.run(pswapd) && xp.run(xorps));
    xp.cpu.osSavesSse = false; // Windows 95: SSE faults, AMD's MMX and 3DNow! don't
    CHECK(!xp.run(xorps) && xp.run(pshufw) && xp.run(pfadd));
    // A register's prefetch, and a suffix no instruction has.
    CHECK(!athlon.run({0x0f, 0x0d, 0xc0}) && !athlon.run({0x0f, 0x0f, 0xc1, 0x00}));
    std::fprintf(stderr, "\n");
}

void testArithmetic() {
    Machine m;
    const uint32_t one = bits(1.0f);
    const uint32_t two = bits(2.0f);
    const uint32_t three = bits(3.0f);
    // Both halves, rounded to nearest.
    CHECK(m.op(kPfadd, pair(one, two), pair(two, bits(0.5f))) == pair(three, bits(2.5f)));
    CHECK(m.op1(kPfadd, one, 0x33800001) == 0x3f800001); // 1 + just over 2^-24
    CHECK(m.op1(kPfadd, one, 0x33800000) == one);        // a tie, to even
    // Table 7: a zero (or a denormal, read as one) gives the other operand,
    // two zeros the AND of their signs.
    CHECK(m.op1(kPfadd, 1, three) == three && m.op1(kPfadd, three, 0x80000005) == three);
    CHECK(m.op1(kPfadd, 0x80000000, 0x80000000) == 0x80000000 && m.op1(kPfadd, 0x80000000, 0) == 0);
    // An exact cancellation, and a result below 2^-126: zero, signed as the
    // larger operand, or source 1 for equal magnitudes.
    CHECK(m.op1(kPfadd, one, bits(-1.0f)) == 0 && m.op1(kPfadd, bits(-1.0f), one) == 0x80000000);
    CHECK(m.op1(kPfadd, 0x00c00000, 0x80800000) == 0);          // 1.5 x 2^-126 - 2^-126
    CHECK(m.op1(kPfadd, 0x80800000, 0x00c00000) == 0x00000000); // the larger, positive
    // From 2^128, the largest float, signed as the larger operand.
    CHECK(m.op1(kPfadd, kLargest, kLargest) == kLargest);
    CHECK(m.op1(kPfadd, 0xff7fffff, 0xff000000) == 0xff7fffff);
    // PFSUB and PFSUBR (Tables 19 and 20).
    CHECK(m.op1(kPfsub, bits(5.0f), three) == two && m.op1(kPfsubr, bits(5.0f), three) == bits(-2.0f));
    CHECK(m.op1(kPfsub, 0, three) == bits(-3.0f) && m.op1(kPfsub, three, three) == 0);
    CHECK(m.op1(kPfsub, 0x80000000, 0) == 0x80000000 && m.op1(kPfsubr, three, three) == 0);
    // PFMUL (Table 13): the sign of both, held at either end.
    CHECK(m.op(kPfmul, pair(three, bits(-0.5f)), pair(two, two)) == pair(bits(6.0f), bits(-1.0f)));
    CHECK(m.op1(kPfmul, bits(-0x1p-100f), bits(0x1p-100f)) == 0x80000000);
    CHECK(m.op1(kPfmul, bits(-0x1p100f), bits(0x1p100f)) == 0xff7fffff);
    CHECK(m.op1(kPfmul, 0x80000000, three) == 0x80000000 && m.op1(kPfmul, 0x00000007, bits(-1.0f)) == 0x80000000);
    // PFACC, PFNACC, PFPNACC: each operand's two floats.
    CHECK(m.op(0xae, pair(one, two), pair(three, bits(4.0f))) == pair(three, bits(7.0f)));
    CHECK(m.op(0x8a, pair(one, two), pair(three, bits(4.0f))) == pair(bits(-1.0f), bits(-1.0f)));
    CHECK(m.op(0x8e, pair(one, two), pair(three, bits(4.0f))) == pair(bits(-1.0f), bits(7.0f)));
    // The registers are MMX's: the x87 sees them all in use, the top 0.
    m.cpu.fpu.tags = 0xff;
    m.cpu.fpu.top = 5;
    m.op(kPfadd, 0, 0);
    CHECK(m.cpu.fpu.tags == 0 && m.cpu.fpu.top == 0);
    CHECK(m.run({0x0f, 0x0e}) && m.cpu.fpu.tags == 0xff); // FEMMS
    // A memory operand: pfmul mm2, [kData].
    m.cpu.write32(kData, three);
    m.cpu.write32(kData + 4, two);
    m.cpu.mmWrite(2, pair(two, two));
    CHECK(m.run({0x0f, 0x0f, 0x15, kData & 0xff, kData >> 8 & 0xff, 0, 0, kPfmul}));
    CHECK(m.cpu.mmRead(2) == pair(bits(6.0f), bits(4.0f)));
}

void testCompares() {
    Machine m;
    const uint32_t one = bits(1.0f);
    const uint32_t two = bits(2.0f);
    // PFCMPGE, PFCMPGT, PFCMPEQ: +0 and -0, and a denormal, all zero.
    CHECK(m.op(0x90, pair(two, one), pair(one, two)) == pair(~0u, 0));
    CHECK(m.op(0x90, pair(0x80000000, bits(-2.0f)), pair(0, bits(-1.0f))) == pair(~0u, 0));
    CHECK(m.op(0xa0, pair(two, 0x80000000), pair(one, 0)) == pair(~0u, 0));
    CHECK(m.op(0xb0, pair(0x80000000, one), pair(5, one)) == pair(~0u, ~0u));
    CHECK(m.op(0xb0, pair(one, 0x3f800001), pair(two, one)) == 0);
    // PFMIN and PFMAX (Tables 11 and 12): a zero chosen is +0.
    CHECK(m.op(0xa4, pair(bits(-1.0f), 0x80000000), pair(0x80000000, 0)) == 0);
    CHECK(m.op(0xa4, pair(bits(-1.0f), two), pair(bits(-3.0f), one)) == pair(bits(-1.0f), two));
    CHECK(m.op(0x94, pair(one, bits(-2.0f)), pair(0x80000000, 0x80000000)) == pair(0, bits(-2.0f)));
    CHECK(m.op(0x94, pair(one, bits(-2.0f)), pair(two, one)) == pair(one, bits(-2.0f)));
}

void testConversions() {
    Machine m;
    // PF2ID and PF2IW truncate and saturate; PF2IW's sign-extended.
    CHECK(m.op(0x1d, 0, pair(bits(2.7f), bits(-2.7f))) == pair(2, uint32_t(-2)));
    CHECK(m.op(0x1d, 0, pair(bits(3e9f), bits(-3e9f))) == pair(0x7fffffff, 0x80000000));
    CHECK(m.op(0x1d, 0, pair(bits(0.5f), 0x80000001)) == 0);
    CHECK(m.op(0x1c, 0, pair(bits(40000.0f), bits(-40000.0f))) == pair(0x7fff, 0xffff8000));
    CHECK(m.op(0x1c, 0, pair(bits(-3.5f), bits(32767.9f))) == pair(uint32_t(-3), 0x7fff));
    // PI2FD truncates where a float hasn't the digits: 2^24 + 3 to 2^24 + 2,
    // where nearest would give 2^24 + 4.
    CHECK(m.op(0x0d, 0, pair(16777219, uint32_t(-16777219))) == pair(bits(16777218.0f), bits(-16777218.0f)));
    CHECK(m.op(0x0d, 0, pair(uint32_t(-7), 0x7fffffff)) == pair(bits(-7.0f), bits(2147483520.0f)));
    // PI2FW: each doubleword's low word.
    CHECK(m.op(0x0c, 0, pair(0x1234ffff, 0x00038000)) == pair(bits(-1.0f), bits(-32768.0f)));
}

// The estimates, and AMD's sequences for a full-precision quotient and
// reciprocal square root, within an ulp of the nearest, as the manual
// says its own are.
void testEstimates() {
    Machine m;
    // PFRCP and PFRSQRT: of the low float, in both halves; a zero gives the
    // largest float, all with the operand's sign.
    CHECK(m.op(0x96, 0, pair(bits(4.0f), 9)) == pair(bits(0.25f), bits(0.25f)));
    CHECK(m.op(0x96, 0, 0x80000000) == pair(0xff7fffff, 0xff7fffff));
    CHECK(low(m.op(0x96, 0, bits(0x1p127f))) == 0); // below 2^-126
    CHECK(m.op(0x97, 0, bits(4.0f)) == pair(bits(0.5f), bits(0.5f)));
    CHECK(low(m.op(0x97, 0, bits(-4.0f))) == bits(-0.5f) && low(m.op(0x97, 0, 0)) == kLargest);
    // PFRCPIT1 (2 - ab) and PFRSQIT1 ((3 - ab)/2) are positive; with a zero,
    // the zero of both signs.
    CHECK(m.op1(0xa6, bits(3.0f), bits(1.0f)) == bits(1.0f) && m.op1(0xa7, bits(5.0f), bits(1.0f)) == bits(1.0f));
    CHECK(m.op1(0xa6, 0x80000000, bits(3.0f)) == 0x80000000 && m.op1(0xa7, 0, bits(-3.0f)) == 0x80000000);
    auto ulps = [](uint32_t a, uint32_t b) { return a > b ? a - b : b - a; };
    for (const float b : {3.0f, 7.0f, 0.1f, 1e30f, -5.0f, 123456.7f}) {
        // 1/b: pfrcp mm1, mm0; pfrcpit1 mm0, mm1; pfrcpit2 mm0, mm1.
        m.cpu.mmWrite(0, pair(bits(b), bits(b)));
        CHECK(m.run({0x0f, 0x0f, 0xc8, 0x96, 0x0f, 0x0f, 0xc1, 0xa6, 0x0f, 0x0f, 0xc1, 0xb6}));
        CHECK(ulps(low(m.cpu.mmRead(0)), bits(1.0f / b)) <= 1);
        if (b < 0)
            continue;
        // 1/sqrt(b): pfrsqrt mm1, mm0; movq mm2, mm1; pfmul mm1, mm1;
        // pfrsqit1 mm1, mm0; pfrcpit2 mm1, mm2.
        m.cpu.mmWrite(0, pair(bits(b), bits(b)));
        CHECK(m.run({0x0f, 0x0f, 0xc8, 0x97, 0x0f, 0x6f, 0xd1, 0x0f, 0x0f, 0xc9, 0xb4, 0x0f, 0x0f, 0xc8, 0xa7, 0x0f,
                     0x0f, 0xca, 0xb6}));
        CHECK(ulps(low(m.cpu.mmRead(1)), bits(float(1.0 / std::sqrt(double(b))))) <= 1);
    }
}

void testIntegers() {
    Machine m;
    // The manual's worked examples, its destination first.
    CHECK(m.op(0xbf, 0xff00ff100144f7a8ull, 0xffff010f0070079aull) == 0xff808010015a7fa1ull); // PAVGUSB
    CHECK(m.op(0xb7, 0x8807ec227ffeffffull, 0xd25053217007ffffull) == 0x1569f98c38030000ull); // PMULHRW
    CHECK(m.op(0xbb, 0, pair(1, 2)) == pair(2, 1));                                           // PSWAPD
}

// The Athlon has FXSAVE but no SSE: MXCSR and the XMM registers are left
// out, whatever the system keeps.
void testState() {
    Machine m;
    m.cpu.sse.xmm[3] = {1, 2, 3, 4};
    for (uint32_t i = 0; i < 512; i += 4)
        m.cpu.write32(kData + i, 0xcccccccc);
    CHECK(m.run({0x0f, 0xae, 0x05, kData & 0xff, kData >> 8 & 0xff, 0, 0})); // fxsave [kData]
    CHECK(m.cpu.read32(kData + 24) == 0 && m.cpu.read32(kData + 28) == 0);
    CHECK(m.cpu.read32(kData + 160 + 3 * 16) == 0 && m.cpu.read32(kData + 508) == 0);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.3dnow",
                                        {
                                            {"when it runs", [](const std::filesystem::path &) { testWhenItRuns(); }},
                                            {"arithmetic", [](const std::filesystem::path &) { testArithmetic(); }},
                                            {"compares", [](const std::filesystem::path &) { testCompares(); }},
                                            {"conversions", [](const std::filesystem::path &) { testConversions(); }},
                                            {"estimates", [](const std::filesystem::path &) { testEstimates(); }},
                                            {"integers", [](const std::filesystem::path &) { testIntegers(); }},
                                            {"state", [](const std::filesystem::path &) { testState(); }},
                                        });
