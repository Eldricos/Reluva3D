// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Where the emulated program's time goes (docs/common/x86/cpu.md, Where
// the time goes): the native function running, as Cpu::nativeRunning()
// says, through calls back into the emulated code; and TimeProfile's
// samples of it, split into the program's own code, the stand-ins and
// waiting.
//
//   reluva-tests common.unit.time_profile

#include "emulation/x86/time_profile.h"

#include "emulation/x86/cpu.h"
#include "tests/support/test.h"

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kCode = 0x1000;

// Writes `bytes` at `at`, for the emulated code to run.
void put(x86::Cpu &cpu, uint32_t at, const std::vector<uint8_t> &bytes) {
    for (size_t i = 0; i < bytes.size(); ++i)
        cpu.write8(at + uint32_t(i), bytes[i]);
}

// A call to `target`, then ret, at `at`.
void callThenReturn(x86::Cpu &cpu, uint32_t at, uint32_t target) {
    const uint32_t relative = target - (at + 5);
    put(cpu, at,
        {0xe8, uint8_t(relative), uint8_t(relative >> 8), uint8_t(relative >> 16), uint8_t(relative >> 24), 0xc3});
}

void testRunning() {
    x86::Cpu cpu(4u << 20);
    cpu.setStack(0x100000);
    std::vector<std::string> seen;
    auto running = [&] {
        const uint32_t now = cpu.nativeRunning();
        return now == x86::Cpu::kNoNative ? std::string("emulated") : cpu.nativeNameOf(now);
    };
    const uint32_t inner = cpu.addNative("test!Inner", [&](x86::Cpu &) {
        seen.push_back(running());
        return 0u;
    });
    const uint32_t emulatedCall = kCode;
    callThenReturn(cpu, emulatedCall, inner);
    const uint32_t outer = cpu.addNative("test!Outer", [&](x86::Cpu &c) {
        seen.push_back(running());
        uint32_t r = 0;
        // Called back into, the emulated code runs, and calls the inner one.
        CHECK(!c.call(emulatedCall, {}, r));
        seen.push_back(running());
        return 0u;
    });
    CHECK(running() == "emulated");
    uint32_t r = 0;
    CHECK(!cpu.call(outer, {}, r));
    CHECK((seen == std::vector<std::string>{"test!Outer", "test!Inner", "test!Outer"}));
    CHECK(running() == "emulated");
    CHECK(cpu.nativeNameOf(x86::Cpu::kNoNative).empty());
}

void testSamples() {
    x86::Cpu cpu(4u << 20);
    cpu.setStack(0x100000);
    x86::TimeProfile profile(cpu, std::chrono::hours(1)); // sampled by hand here
    const uint32_t sleep = cpu.addNative("KERNEL32.dll!Sleep", [&](x86::Cpu &) {
        profile.sample();
        profile.sample();
        return 4u;
    });
    const uint32_t work = cpu.addNative("test!Work", [&](x86::Cpu &) {
        profile.sample();
        return 0u;
    });
    profile.sample(); // between calls: the emulated code's
    uint32_t r = 0;
    CHECK(!cpu.call(sleep, {16}, r) && !cpu.call(work, {}, r));
    const x86::TimeProfile::Samples taken = profile.take();
    CHECK(taken.total == 4 && taken.emulated == 1 && taken.natives.size() == 2);
    CHECK(profile.take().total == 0); // taking empties it
    const x86::TimeProfile::Split split = x86::TimeProfile::split(cpu, taken);
    CHECK(split.total == 4 && split.emulated == 1 && split.waiting == 2 && split.standIns == 1);
    CHECK(split.byName.size() == 2 && split.byName[0].first == "KERNEL32.dll!Sleep" && split.byName[0].second == 2 &&
          split.byName[1].first == "test!Work");
    x86::TimeProfile::Samples sum = taken;
    sum += taken;
    CHECK(sum.total == 8 && sum.emulated == 2 && sum.natives.size() == 2);

    CHECK(x86::TimeProfile::waits("KERNEL32.dll!WaitForSingleObject") && x86::TimeProfile::waits("GetMessageA"));
    CHECK(!x86::TimeProfile::waits("KERNEL32.dll!SleepConditionVariableCS") &&
          !x86::TimeProfile::waits("USER32.dll!PeekMessageA"));
}

// The sampler's own thread, while a native has the emulated code run a
// loop: most of what it finds is the loop's.
void testSampler() {
    x86::Cpu cpu(4u << 20);
    cpu.setStack(0x100000);
    // mov ecx, 30000000; loop $; ret
    put(cpu, kCode, {0xb9, 0x80, 0xc3, 0xc9, 0x01, 0xe2, 0xfe, 0xc3});
    const uint32_t host = cpu.addNative("test!Host", [](x86::Cpu &c) {
        uint32_t r = 0;
        CHECK(!c.call(kCode, {}, r));
        return 0u;
    });
    x86::TimeProfile profile(cpu, std::chrono::microseconds(50));
    uint32_t r = 0;
    CHECK(!cpu.call(host, {}, r));
    profile.stop();
    const x86::TimeProfile::Samples taken = profile.take();
    CHECK(taken.total > 0 && taken.emulated > taken.total / 2);
}

} // namespace

static const test::Suite kSuite("common.unit.time_profile",
                                {
                                    {"running", [](const std::filesystem::path &) { testRunning(); }},
                                    {"samples", [](const std::filesystem::path &) { testSamples(); }},
                                    {"sampler", [](const std::filesystem::path &) { testSampler(); }},
                                });
