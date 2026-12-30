// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The x86 processor's counts of where the instructions go
// (docs/common/x86/cpu.md#counting-where-the-instructions-go): each path's
// exact count, the instructions the cache runs from their bytes, the
// natives' calls, and that counting changes nothing of a run.
//
//   reluva-tests common.unit.cpu_counts

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/jit.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kCode = 0x2000;

// mov ecx, 10; xor eax, eax; loop: add eax, ecx; dec ecx; jnz loop; ret: 33 instructions, 55.
const std::vector<uint8_t> kLoop = {0xb9, 10, 0, 0, 0, 0x31, 0xc0, 0x01, 0xc8, 0x49, 0x75, 0xfb, 0xc3};

struct Machine {
    x86::Cpu cpu{16u << 20};
    // The path to count: one at a time, the cache's loop, or its native code.
    enum class Path { kStepped, kLooped, kJitted };
    explicit Machine(Path path, bool counting = true) {
        cpu.cacheOn = path != Path::kStepped;
        cpu.jitOn = path == Path::kJitted;
        cpu.setStack(0x100000);
        cpu.setCounting(counting);
    }
    uint32_t run(const std::vector<uint8_t> &code, bool *ok = nullptr) {
        std::copy(code.begin(), code.end(), cpu.memory().begin() + kCode);
        uint32_t result = 0;
        const Error e = cpu.call(kCode, {}, result);
        if (ok)
            *ok = !e;
        return result;
    }
};
using Path = Machine::Path;

const x86::Cpu::Counts::Opcode *opcode(const x86::Cpu::Counts &c, const std::string &bytes) {
    for (const auto &o : c.opcodes)
        if (o.bytes == bytes)
            return &o;
    return nullptr;
}

// Straight-line code and a loop, on each path: what ran where, and how the blocks ended.
void testPaths() {
    {
        Machine m(Path::kStepped);
        CHECK(m.run(kLoop) == 55);
        const auto c = m.cpu.counts();
        CHECK(c.executed == 33 && c.stepped == 33 && c.looped == 0 && c.jitted == 0 && c.stopped == 0);
        CHECK(c.fromBytes == 0 && c.blocksByJump == 0 && c.blocksFull == 0);
    }
    {
        Machine m(Path::kLooped);
        CHECK(m.run(kLoop) == 55);
        const auto c = m.cpu.counts();
        CHECK(c.executed == 33 && c.looped == 33 && c.stepped == 0 && c.jitted == 0);
        // From the start to the JNZ, the loop's body from the ADD, and the RET.
        CHECK(c.blocksByJump == 3 && c.blocksByFromBytes == 0 && c.blocksFull == 0 && c.blocksCompiled == 0);
    }
    if (x86::Jit::supported()) {
        Machine m(Path::kJitted);
        CHECK(m.run(kLoop) == 55);
        const auto c = m.cpu.counts();
        // Made on its second run, the body runs as native code from then
        // on (8 times of 3); its first run, the first block's and RET's are
        // the loop's.
        CHECK(c.executed == 33 && c.jitted == 24 && c.looped == 9 && c.stepped == 0);
        CHECK(c.blocksCompiled == 1);
    }
    // 17 NOPs and a RET: the block full at 16.
    std::vector<uint8_t> nops(17, 0x90);
    nops.push_back(0xc3);
    Machine m(Path::kLooped);
    m.run(nops);
    const auto c = m.cpu.counts();
    CHECK(c.executed == 18 && c.looped == 18 && c.blocksFull == 1 && c.blocksByJump == 1);
}

// Instructions the cache runs from their bytes, by opcode: those ending
// their block and those it goes on after, with the JIT and without.
void testFromBytes() {
    // mov eax, 0x12345678; bswap eax; pushfd; popfd; neg eax; neg eax; fld1;
    // fsqrt; fstp st(0); mov esi, 0x3000; mov edi, 0x3100; mov ecx, 4;
    // rep movsb; ret
    const std::vector<uint8_t> code = {0xb8, 0x78, 0x56, 0x34, 0x12, 0x0f, 0xc8, 0x9c, 0x9d, 0xf7, 0xd8, 0xf7, 0xd8,
                                       0xd9, 0xe8, 0xd9, 0xfa, 0xdd, 0xd8, 0xbe, 0,    0x30, 0,    0,    0xbf, 0,
                                       0x31, 0,    0,    0xb9, 4,    0,    0,    0,    0xf3, 0xa4, 0xc3};
    for (Path path : {Path::kLooped, Path::kJitted}) {
        Machine m(path);
        for (int i = 0; i < 3; ++i) // the third time through native code, where there's a JIT
            CHECK(m.run(code) == 0x78563412);
        const auto c = m.cpu.counts();
        CHECK(c.executed == 3 * 14);
        CHECK(c.fromBytes == 3 * 7 && c.fromBytesEnding == 3);
        const auto *bswap = opcode(c, "0f c8");
        const auto *popf = opcode(c, "9d");
        const auto *neg = opcode(c, "f7 /3");
        const auto *fsqrt = opcode(c, "d9 fa");
        const auto *rep = opcode(c, "f3 a4");
        // BSWAP's block goes on after it; POPFD's ends, as it may set IF.
        CHECK(bswap && bswap->runs == 3 && bswap->ending == 0);
        CHECK(popf && popf->runs == 3 && popf->ending == 3);
        CHECK(neg && neg->runs == 6 && neg->ending == 0);
        CHECK(fsqrt && fsqrt->runs == 3 && fsqrt->ending == 0);
        CHECK(rep && rep->runs == 3 && rep->ending == 0);
        // The most run first, then by their bytes.
        CHECK(c.opcodes.size() == 6 && c.opcodes[0].bytes == "f7 /3");
        // Made once: POPFD's and the rest's.
        CHECK(c.blocksByFromBytes == 1 && c.blocksByJump == 1);
        if (path == Path::kJitted && x86::Jit::supported())
            CHECK(c.jitted > 0 && c.blocksCompiled == 2);
    }
}

// Natives' calls from when counting began, the most called first; and a
// stop and a fault counted where they're counted.
void testNativesAndEnds() {
    Machine m(Path::kJitted, false);
    const uint32_t probe = m.cpu.addNative("probe", [](x86::Cpu &) { return 0u; });
    const uint32_t other = m.cpu.addNative("other", [](x86::Cpu &) { return 0u; });
    // mov ebx, probe; call ebx; call ebx; mov ebx, other; call ebx; ...; ret
    auto calls = [&](int probes, int others) {
        std::vector<uint8_t> code;
        auto callOf = [&](uint32_t to, int n) {
            code.insert(code.end(), {0xbb, uint8_t(to), uint8_t(to >> 8), uint8_t(to >> 16), uint8_t(to >> 24)});
            for (int i = 0; i < n; ++i)
                code.insert(code.end(), {0xff, 0xd3});
        };
        callOf(probe, probes);
        callOf(other, others);
        code.push_back(0xc3);
        return code;
    };
    m.run(calls(5, 0));
    m.cpu.setCounting(true);
    m.run(calls(1, 3));
    auto c = m.cpu.counts();
    CHECK(c.nativeCalls == 4 && c.natives.size() == 2);
    CHECK(c.natives[0] == (std::pair<std::string, uint64_t>{"other", 3}));
    CHECK(c.natives[1] == (std::pair<std::string, uint64_t>{"probe", 1}));
    // Natives aren't instructions.
    CHECK(c.executed == 7);

    // jmp $, stopped by the limit: the instruction it stops at counted, as
    // executed() counts it, but not run.
    for (Path path : {Path::kStepped, Path::kLooped, Path::kJitted}) {
        Machine l(path);
        l.cpu.setInstructionLimit(10);
        bool ok = true;
        l.run({0xeb, 0xfe}, &ok);
        c = l.cpu.counts();
        CHECK(!ok && c.executed == 11 && c.stopped == 1 && c.stepped + c.looped + c.jitted == 10);
    }

    // mov ecx, 0x10; mov eax, [ecx]; ret: the fault counted with the
    // instruction it came at, the RET after it not.
    for (Path path : {Path::kStepped, Path::kLooped, Path::kJitted}) {
        Machine f(path);
        bool ok = true;
        f.run({0xb9, 0x10, 0, 0, 0, 0x8b, 0x01, 0xc3}, &ok);
        c = f.cpu.counts();
        CHECK(!ok && c.executed == 2 && c.stepped + c.looped + c.jitted == 2);
        CHECK(path != Path::kLooped || c.looped == 2);
    }
}

// Off: no counts, no report; on or off, a run is the same to the byte.
void testChangesNothing() {
    // mov ecx, 50; xor eax, eax; loop: add eax, ecx; bswap eax; bswap eax;
    // mov [0x3000], eax; dec ecx; jnz loop; ret
    const std::vector<uint8_t> code = {0xb9, 50,   0,    0, 0,    0x31, 0xc0, 0x01, 0xc8, 0x0f, 0xc8,
                                       0x0f, 0xc8, 0xa3, 0, 0x30, 0,    0,    0x49, 0x75, 0xf2, 0xc3};
    std::vector<std::unique_ptr<Machine>> machines;
    for (bool counting : {false, true})
        for (Path path : {Path::kStepped, Path::kLooped, Path::kJitted}) {
            auto &m = *machines.emplace_back(std::make_unique<Machine>(path, counting));
            for (int i = 0; i < 3; ++i)
                CHECK(m.run(code) == 1275);
            CHECK(m.cpu.counting() == counting);
            if (counting)
                continue;
            const auto c = m.cpu.counts();
            CHECK(c.executed == 0 && c.stepped == 0 && c.looped == 0 && c.jitted == 0 && c.fromBytes == 0);
            CHECK(c.opcodes.empty() && c.natives.empty() && c.blocksByJump == 0 && c.blocksCompiled == 0);
            CHECK(m.cpu.countsReport("test.exe").empty());
        }
    x86::Cpu &first = machines.front()->cpu;
    for (const auto &m : machines) {
        CHECK(m->cpu.executed() == first.executed() && m->cpu.reg == first.reg && m->cpu.eflags == first.eflags);
        CHECK(m->cpu.memory() == first.memory());
    }
    // And off again forgets them.
    Machine m(Path::kLooped);
    m.run(kLoop);
    m.cpu.setCounting(false);
    CHECK(!m.cpu.counting() && m.cpu.counts().executed == 0);
}

// Where eip is every kSampleEvery instructions: the same on each path, in
// the loop's stretch, with the report naming it as asked.
void testSamples() {
    // mov ecx, 20000; xor eax, eax; loop: add eax, ecx; dec ecx; jnz loop; ret: 60003 instructions.
    const std::vector<uint8_t> code = {0xb9, 0x20, 0x4e, 0, 0, 0x31, 0xc0, 0x01, 0xc8, 0x49, 0x75, 0xfb, 0xc3};
    std::vector<x86::Cpu::Counts> all;
    for (Path path : {Path::kStepped, Path::kLooped, Path::kJitted}) {
        Machine m(path);
        m.run(code);
        all.push_back(m.cpu.counts());
        const auto &c = all.back();
        CHECK(c.executed == 60003);
        CHECK(c.samples == c.executed / x86::Cpu::kSampleEvery && c.stretches.size() == 1);
        if (c.stretches.size() == 1)
            CHECK(c.stretches[0].first >= kCode + 7 && c.stretches[0].last <= kCode + 10 &&
                  c.stretches[0].samples == c.samples);
        const std::string r =
            m.cpu.countsReport("test.exe", 20, [](uint32_t a) { return "test.exe+" + std::to_string(a - kCode); });
        CHECK(r.find("sampled every 9973 instructions, 6 times, the stretches") != std::string::npos);
        CHECK(r.find(" 100.0%  test.exe+") != std::string::npos);
    }
    for (const auto &c : all)
        CHECK(c.stretches.size() == 1 && all[0].stretches.size() == 1 &&
              c.stretches[0].first == all[0].stretches[0].first && c.stretches[0].last == all[0].stretches[0].last);
}

// The report: each path's share, the opcodes and natives most run; and a
// process writes it when it ends.
void testReport() {
    Machine m(Path::kLooped);
    m.run({0xb8, 0x78, 0x56, 0x34, 0x12, 0x0f, 0xc8, 0xc3});
    const std::string r = m.cpu.countsReport("test.exe");
    CHECK(r.find("x86 counts for test.exe: 3 instructions\n") == 0);
    CHECK(r.find("by the cache's loop 3 (100.0%)") != std::string::npos);
    CHECK(r.find("    0f c8") != std::string::npos);
    {
        x86::Win32Process process(m.cpu, "counted.exe");
        CHECK(process.programName() == "counted.exe");
    }
    CHECK(m.cpu.counting());
}

} // namespace

static const test::Suite kSuite("common.unit.cpu_counts",
                                {{"paths", [](const std::filesystem::path &) { testPaths(); }},
                                 {"from bytes", [](const std::filesystem::path &) { testFromBytes(); }},
                                 {"natives and ends", [](const std::filesystem::path &) { testNativesAndEnds(); }},
                                 {"changes nothing", [](const std::filesystem::path &) { testChangesNothing(); }},
                                 {"samples", [](const std::filesystem::path &) { testSamples(); }},
                                 {"report", [](const std::filesystem::path &) { testReport(); }}});
