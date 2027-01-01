// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Slow motion and fast-forward for hosted games: the clock with a rate
// under a Win32 program's own, the Game Speed setting and its steps, and
// the shortcuts that move through them.
//
//   reluva-tests common.unit.game_speed

#include "common/rate_clock.h"
#include "common/settings.h"
#include "common/shortcuts.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/hosted_program.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <thread>
#include <vector>

using namespace reluva;

namespace {

// Real time until a rate is set; from a change, on from where it was,
// never back.
void testRateClock() {
    RateClock clock;
    CHECK(clock.time(1000) == 1000 && clock.rate() == 1);
    clock.setRate(1000, 2);
    CHECK(clock.time(1000) == 1000 && clock.time(1500) == 2000);
    clock.setRate(1500, 0.25);
    CHECK(clock.time(1500) == 2000 && clock.time(2300) == 2200);
    CHECK(clock.time(1200) == 2000); // read before the change: the change's
    clock.setRate(2300, 0);          // not a rate: real time
    CHECK(clock.rate() == 1 && clock.time(2400) == 2300);
}

// The steps the shortcuts move through, the setting's range, and the
// shortcuts unbound until the player binds them.
void testSteps() {
    CHECK(shortcuts::nextSpeed(100, true) == 150 && shortcuts::nextSpeed(100, false) == 75);
    CHECK(shortcuts::nextSpeed(400, true) == 400 && shortcuts::nextSpeed(25, false) == 25);
    CHECK(shortcuts::nextSpeed(120, true) == 150 && shortcuts::nextSpeed(120, false) == 100);
    CHECK(settings::display({}).gameSpeed == 100);
    CHECK(settings::display({{settings::kGameSpeed, "200"}}).gameSpeed == 200);
    CHECK(settings::display({{settings::kGameSpeed, "1000"}}).gameSpeed == 400);
    CHECK(settings::display({{settings::kGameSpeed, "5"}}).gameSpeed == 25);
    const shortcuts::Table none = shortcuts::Table::fromSettings({});
    CHECK(none.chord(shortcuts::Action::kSlower).empty() && none.chord(shortcuts::Action::kFaster).empty());
    const shortcuts::Table bound = shortcuts::Table::fromSettings(
        {{settings::kShortcutSlower, "Ctrl+F9"}, {settings::kShortcutFaster, "Ctrl+F10"}});
    CHECK(bound.chord(shortcuts::Action::kSlower) == shortcuts::parse("Ctrl+F9"));
    CHECK(bound.chord(shortcuts::Action::kFaster) == shortcuts::parse("Ctrl+F10"));
}

// A program's tick count and counter at the speed: twice as much time in
// the same real time, a quarter as much once slowed, and no jump at a
// change.
void testProcessClock() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    process.useFineCounter();
    auto ticks = [&] {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("KERNEL32.dll", "GetTickCount"), {}, r));
        return r;
    };
    auto realMs = [] {
        return uint64_t(
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
                .count());
    };
    process.setSpeed(2);
    const uint32_t fastFrom = ticks();
    const uint64_t realFrom = realMs();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    const uint32_t fast = ticks() - fastFrom;
    const uint64_t real = realMs() - realFrom;
    CHECK(fast >= 2 * real - 4 && fast <= 2 * real + 4);
    process.setSpeed(0.25);
    const uint32_t slowFrom = ticks();
    CHECK(slowFrom >= fastFrom + fast); // not back
    const uint64_t slowReal = realMs();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    const uint32_t slow = ticks() - slowFrom;
    const uint64_t slowSpan = realMs() - slowReal;
    CHECK(slow + 2 >= slowSpan / 4 && slow <= slowSpan / 4 + 2);
    CHECK(process.elapsedGuestMicros() / 1000 >= ticks() - 1);
}

// The runner's speed reaches the program it hosts, set before or while
// it runs; and its frame cap's pace moves with it.
void testHosted() {
    x86::HostedProgram::Options options;
    options.framesPerSecond = 50;
    x86::HostedProgram program(options);
    program.setSpeed(4);
    std::atomic<uint64_t> fastMs{0};
    std::atomic<uint64_t> slowMs{0};
    std::atomic<uint64_t> framesMs{0};
    program.start([&] {
        x86::Cpu cpu{16u << 20};
        x86::Win32Process process{cpu};
        x86::DirectX directX(process);
        const x86::HostedProgram::Hosting hosting = program.host(process, cpu, &directX);
        uint64_t from = process.elapsedGuestMillis();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        fastMs = process.elapsedGuestMillis() - from;
        program.setSpeed(0.5);
        from = process.elapsedGuestMillis();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        slowMs = process.elapsedGuestMillis() - from;
        // At half speed the cap is 25 frames a second: ten take 0.4 s.
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 11; ++i)
            directX.presented(x86::DirectX::Frame{2, 2, 0, 0, std::vector<uint32_t>(4)});
        framesMs = uint64_t(
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
        return Error::success();
    });
    for (int i = 0; i < 500 && !framesMs; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    CHECK(fastMs >= 190 && fastMs <= 400); // a sleep may run long, not short
    CHECK(slowMs >= 48 && slowMs <= 100);
    CHECK(framesMs >= 380 && framesMs <= 1000);
}

const test::Suite kSuite("common.unit.game_speed",
                         {
                             {"rate clock", [](const std::filesystem::path &) { testRateClock(); }},
                             {"steps", [](const std::filesystem::path &) { testSteps(); }},
                             {"process clock", [](const std::filesystem::path &) { testProcessClock(); }},
                             {"hosted", [](const std::filesystem::path &) { testHosted(); }},
                         });

} // namespace
