// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool x86-bench: how fast the emulator runs on this machine
// (docs/common/benchmark.md): the x86 processor's loops of the
// instructions programs run most, in the cache's loop and as the JIT's
// native code, the 16-bit processor's in real mode, and the OPL3 chip's
// sound, for comparing machines and builds (Rosetta 2's among them:
// docs/common/x86/jit.md#on-macos).

#include "devtools/tool.h"

#include "audio/opl_chip.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu16.h"
#include "emulation/x86/cpu_profile.h"
#include "emulation/x86/jit.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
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

// Where it runs, as the compiler saw it.
std::string platform() {
#if defined(_WIN32)
    std::string out = "Windows";
#elif defined(__APPLE__)
    std::string out = "macOS";
#elif defined(__linux__)
    std::string out = "Linux";
#else
    std::string out = "other";
#endif
#if defined(__x86_64__) || defined(_M_X64)
    out += " x86-64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    out += " ARM64";
#endif
#if defined(__clang__)
    out += ", Clang " + std::to_string(__clang_major__);
#elif defined(__GNUC__)
    out += ", GCC " + std::to_string(__GNUC__);
#elif defined(_MSC_VER)
    out += ", MSVC " + std::to_string(_MSC_VER);
#endif
#if !defined(NDEBUG)
    out += ", a debug build";
#endif
    return out;
}

// add ax, cx; mov [0], ax; sub ax, [0]; xor ax, 0x55; dec cx; jnz again;
// retf: the integer loop's like, for a DOS program's 16-bit code.
const std::vector<uint8_t> kRealModeLoop = {0x01, 0xc8, 0xa3, 0x00, 0x00, 0x2b, 0x06, 0x00,
                                            0x00, 0x35, 0x55, 0x00, 0x49, 0x75, 0xf1, 0xcb};

// The fastest of `runs`, in milliseconds, of the loop in real mode, called
// until it has counted down `count` in all (at most 65535 a call).
double timeRealMode(uint32_t count, int runs, uint64_t &instructions) {
    constexpr uint16_t kSegment = 0x1000;
    x86::Cpu16 cpu(0x110000);
    cpu.setRealMode(0xf800);
    if (!cpu.setSegment(x86::Cpu16::SS, 0x9000) || !cpu.setSegment(x86::Cpu16::DS, 0x2000))
        return -1;
    std::copy(kRealModeLoop.begin(), kRealModeLoop.end(), cpu.memory().begin() + (uint32_t(kSegment) << 4));
    double best = 1e30;
    for (int i = 0; i < runs; ++i) {
        const uint64_t before = cpu.executed();
        const auto start = std::chrono::steady_clock::now();
        for (uint32_t left = count; left;) {
            const uint16_t n = uint16_t(std::min<uint32_t>(left, 0xffff));
            cpu.set16(x86::Cpu16::SP, 0xfffe);
            cpu.set16(x86::Cpu16::CX, n);
            uint32_t result = 0;
            if (cpu.call(x86::farPointer(kSegment, 0), {}, result)) {
                std::fprintf(stderr, "real mode: the loop failed\n");
                return -1;
            }
            left -= n;
        }
        const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
        best = std::min(best, took.count());
        instructions = cpu.executed() - before;
    }
    return best;
}

// The fastest of `runs`, in milliseconds, of `seconds` of an OPL3's sound
// at 44.1 kHz with all nine of its first bank's channels playing.
double timeOpl(int seconds, int runs) {
    constexpr int kRate = 44100;
    double best = 1e30;
    std::vector<int16_t> out(2 * 1024);
    for (int i = 0; i < runs; ++i) {
        audio::OPLChip chip(audio::OPLChip::kOPL3);
        const auto set = [&](uint8_t reg, uint8_t value) {
            chip.write(0, reg);
            chip.write(1, value);
        };
        // Each channel's two operators' first registers are 3 apart, in
        // groups of three channels 8 registers apart.
        for (int c = 0; c < 9; ++c) {
            const uint8_t op = uint8_t(c % 3 + c / 3 * 8);
            for (const uint8_t o : {op, uint8_t(op + 3)}) {
                set(uint8_t(0x20 + o), 0x21);
                set(uint8_t(0x40 + o), 0x10);
                set(uint8_t(0x60 + o), 0xf2);
                set(uint8_t(0x80 + o), 0x74);
            }
            set(uint8_t(0xa0 + c), uint8_t(0x41 + c * 16));
            set(uint8_t(0xc0 + c), 0x36);
            set(uint8_t(0xb0 + c), 0x31);
        }
        const auto start = std::chrono::steady_clock::now();
        for (int64_t left = int64_t(seconds) * kRate; left > 0; left -= 1024)
            chip.render(out.data(), size_t(std::min<int64_t>(left, 1024)), kRate);
        const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
        best = std::min(best, took.count());
    }
    return best;
}

// A JSON string's text: the platform's and the loops' names have no
// quotes or backslashes to escape.
std::string quoted(const std::string &s) {
    return "\"" + s + "\"";
}

int cmdX86Bench(int argc, char **argv) {
    uint32_t count = 2000000;
    int runs = 7;
    std::string jsonPath;
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-count" && i + 1 < argc)
            count = uint32_t(std::strtoul(argv[++i], nullptr, 10));
        else if (a == "-runs" && i + 1 < argc)
            runs = std::max(1, std::atoi(argv[++i]));
        else if (a == "-json" && i + 1 < argc)
            jsonPath = argv[++i];
        else {
            std::fprintf(stderr, "unknown argument %s\n", a.c_str());
            return 2;
        }
    }
    std::string json = "{\n  \"platform\": " + quoted(platform()) +
                       ",\n  \"jit\": " + (x86::Jit::supported() ? "true" : "false") + ",\n  \"loops\": [";
    const auto record = [&](const char *name, uint64_t instructions, double looped, double jitted) {
        char line[256];
        std::snprintf(line, sizeof line, "%s\n    {\"name\": \"%s\", \"instructions\": %llu, \"loop_ms\": %.2f",
                      json.back() == '[' ? "" : ",", name, static_cast<unsigned long long>(instructions), looped);
        json += line;
        if (jitted >= 0) {
            std::snprintf(line, sizeof line, ", \"jit_ms\": %.2f", jitted);
            json += line;
        }
        json += "}";
    };
    std::printf("%s\n", platform().c_str());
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
            record(loop.name, instructions, looped, -1);
            continue;
        }
        const double jitted = timeLoop(loop, true, count, runs, instructions);
        if (jitted < 0)
            return 1;
        std::printf("%-8s %14llu %10.1f %10.1f %8.2f\n", loop.name, static_cast<unsigned long long>(instructions),
                    looped, jitted, jitted > 0 ? looped / jitted : 0.0);
        record(loop.name, instructions, looped, jitted);
    }
    uint64_t instructions = 0;
    const double real = timeRealMode(count, runs, instructions);
    if (real < 0)
        return 1;
    std::printf("%-8s %14llu %10.1f %10s %8s   (the 16-bit processor, in real mode)\n", "realmode",
                static_cast<unsigned long long>(instructions), real, "-", "-");
    record("realmode", instructions, real, -1);
    constexpr int kOplSeconds = 10;
    const double opl = timeOpl(kOplSeconds, std::min(runs, 3));
    std::printf("OPL3, 9 channels: %d s of sound in %.1f ms, %.0f times as fast as it plays\n", kOplSeconds, opl,
                opl > 0 ? kOplSeconds * 1000.0 / opl : 0.0);
    char line[128];
    std::snprintf(line, sizeof line, "\n  ],\n  \"opl3_seconds\": %d,\n  \"opl3_ms\": %.2f\n}\n", kOplSeconds, opl);
    json += line;
    if (!jsonPath.empty()) {
        std::ofstream out(jsonPath, std::ios::binary | std::ios::trunc);
        if (!(out << json)) {
            std::fprintf(stderr, "can't write %s\n", jsonPath.c_str());
            return 1;
        }
    }
    return 0;
}

const tool::Commands
    kCommands("", {
                      {"x86-bench", "[-count n] [-runs n] [-json file]",
                       "how fast the emulator runs here: the x86 processor's loops of integer, call, x87 and SIMD "
                       "instructions, in the cache's loop and as the JIT's native code, the 16-bit processor's in real "
                       "mode, and an OPL3's sound (the fastest of the runs); -json writes them for comparing",
                       cmdX86Bench},
                  });

} // namespace

} // namespace reluva
