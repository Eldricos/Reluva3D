// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool x86-bench: how fast the x86 processor runs a few loops of
// the instructions programs run most, in the cache's loop and as the JIT's
// native code, for comparing machines and builds (Rosetta 2's among them:
// docs/common/x86/jit.md#on-macos).

#include "devtools/tool.h"

#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu_profile.h"
#include "emulation/x86/jit.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace reluva {

namespace {

constexpr uint32_t kCode = 0x2000;
constexpr uint32_t kData = 0x8000;

struct Loop {
    const char *name;
    std::vector<uint8_t> code; // ECX is the count when it starts
};

// Each counts ECX down from what it's given, and returns.
std::vector<Loop> loops() {
    return {
        // again: add eax, ecx; mov [kData], eax; lea eax, [eax + eax*2 + 1];
        // sub eax, [kData]; xor eax, 0x55; dec ecx; jnz again; ret
        {"integer", {0x01, 0xc8, 0xa3, 0x00, 0x80, 0x00, 0x00, 0x8d, 0x44, 0x40, 0x01, 0x2b,
                     0x05, 0x00, 0x80, 0x00, 0x00, 0x83, 0xf0, 0x55, 0x49, 0x75, 0xe9, 0xc3}},
        // mov ebx, f; again: call f; call ebx; dec ecx; jnz again; ret;
        // f: add eax, 1; ret
        {"calls", {0xbb, 0x11, 0x20, 0x00, 0x00, 0xe8, 0x07, 0x00, 0x00, 0x00, 0xff,
                   0xd3, 0x49, 0x75, 0xf6, 0xc3, 0x90, 0x83, 0xc0, 0x01, 0xc3}},
        // fld1; again: fld st(0); fmul st(0), st(0); fstp dword [kData];
        // fadd dword [kData]; dec ecx; jnz again; fstp st(0); ret
        {"x87", {0xd9, 0xe8, 0xd9, 0xc0, 0xd8, 0xc8, 0xd9, 0x1d, 0x00, 0x80, 0x00, 0x00,
                 0xd8, 0x05, 0x00, 0x80, 0x00, 0x00, 0x49, 0x75, 0xed, 0xdd, 0xd8, 0xc3}},
        // again: paddw mm0, mm1; pmullw mm1, mm0; addps xmm0, xmm1;
        // mulps xmm1, xmm0; movaps [kData], xmm0; dec ecx; jnz again; emms; ret
        {"simd", {0x0f, 0xfd, 0xc1, 0x0f, 0xd5, 0xc8, 0x0f, 0x58, 0xc1, 0x0f, 0x59, 0xc8, 0x0f,
                  0x29, 0x05, 0x00, 0x80, 0x00, 0x00, 0x49, 0x75, 0xea, 0x0f, 0x77, 0xc3}},
    };
}

// The fastest of `runs`, in milliseconds, of the loop counting down from `count`.
double timeLoop(const Loop &loop, bool jit, uint32_t count, int runs, uint64_t &instructions) {
    x86::Cpu cpu(16u << 20);
    cpu.cacheOn = true;
    cpu.jitOn = jit;
    cpu.cpuProfile = x86::findCpuProfile("pentium-iii");
    cpu.osSavesSse = true;
    std::copy(loop.code.begin(), loop.code.end(), cpu.memory().begin() + kCode);
    double best = 1e30;
    for (int i = 0; i < runs; ++i) {
        cpu.setStack(0x100000);
        cpu.reg[x86::Cpu::ECX] = count;
        const uint64_t before = cpu.executed();
        const auto start = std::chrono::steady_clock::now();
        uint32_t result = 0;
        if (cpu.call(kCode, {}, result)) {
            std::fprintf(stderr, "%s: the loop failed\n", loop.name);
            return -1;
        }
        const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
        best = std::min(best, took.count());
        instructions = cpu.executed() - before;
    }
    return best;
}

int cmdX86Bench(int argc, char **argv) {
    uint32_t count = 2000000;
    int runs = 7;
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-count" && i + 1 < argc)
            count = uint32_t(std::strtoul(argv[++i], nullptr, 10));
        else if (a == "-runs" && i + 1 < argc)
            runs = std::max(1, std::atoi(argv[++i]));
        else {
            std::fprintf(stderr, "unknown argument %s\n", a.c_str());
            return 2;
        }
    }
    std::printf("JIT %s; the fastest of %d runs\n", x86::Jit::supported() ? "supported" : "not supported here", runs);
    if (x86::Jit::supported())
        std::printf("SSE arithmetic %s%s\n", x86::Jit::simdArithmetic() ? "made" : "by its handlers",
                    x86::Jit::translated() ? "; translated by Rosetta 2" : "");
    std::printf("%-8s %14s %10s %10s %8s\n", "loop", "instructions", "loop ms", "JIT ms", "ratio");
    for (const Loop &loop : loops()) {
        uint64_t instructions = 0;
        const double looped = timeLoop(loop, false, count, runs, instructions);
        if (looped < 0)
            return 1;
        if (!x86::Jit::supported()) {
            std::printf("%-8s %14llu %10.1f %10s %8s\n", loop.name, static_cast<unsigned long long>(instructions),
                        looped, "-", "-");
            continue;
        }
        const double jitted = timeLoop(loop, true, count, runs, instructions);
        if (jitted < 0)
            return 1;
        std::printf("%-8s %14llu %10.1f %10.1f %8.2f\n", loop.name, static_cast<unsigned long long>(instructions),
                    looped, jitted, jitted > 0 ? looped / jitted : 0.0);
    }
    return 0;
}

const tool::Commands
    kCommands("",
              {
                  {"x86-bench", "[-count n] [-runs n]",
                   "how fast the x86 processor runs loops of integer, call, x87 and SIMD instructions, in the cache's "
                   "loop and as the JIT's native code (the fastest of the runs)",
                   cmdX86Bench},
              });

} // namespace

} // namespace reluva
