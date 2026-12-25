// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: the machine Jinx at the Sphinx's program is told
// of (engines/hosted_machine.h), as the launcher offers it and the process
// takes it.
//
//   reluva-tests scoobydoo.unit.machine

#include "emulation/x86/memory_profile.h"
#include "engines/hosted_machine.h"
#include "engines/registry.h"
#include "engines/scoobydoo/host/game_process.h"

#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::scoobydoo;

namespace {

constexpr uint32_t kMemoryMb = 16; // enough to load nothing

// The shared rows, after the game's own; the process counts RDTSC by its
// clock, which the tooltips say.
void testRows() {
    const MetaEngine *engine = findEngine("scoobydoo");
    if (!engine)
        return test::fail("scoobydoo isn't registered");
    const std::vector<GameOption> options = engine->engineOptions();
    const std::vector<GameOption> shared = hostedMachineOptions(TimeStampCount::kByClock);
    CHECK(options.size() >= shared.size() + 1 && options.front().key == "culprit");
    size_t found = 0;
    for (const GameOption &o : options)
        for (const GameOption &s : shared)
            if (o.key == s.key && o.tooltip == s.tooltip && o.choices == s.choices)
                ++found;
    CHECK(found == shared.size());
}

// Unasked, no profile, 1000 MHz, no version, Loader{} and the host's memory;
// asked, the settings', the version's loader chosen and the memory sized as
// the process is made.
void testProcess(const std::filesystem::path &tmp) {
    GameProcess plain(tmp / "game", {}, kMemoryMb);
    CHECK(!plain.cpu().cpuProfile && plain.process().cpuMhz() == 1000 && !plain.process().windowsVersion());
    CHECK(plain.process().loader() == x86::Win32Process::Loader{});
    CHECK(!plain.process().memoryProfile() && plain.cpu().memorySize() == kMemoryMb << 20);
    GameProcess told(
        tmp / "game", {}, kMemoryMb,
        hostedMachine(
            {{"cpu", "pentium-ii"}, {"cpu_mhz", "300"}, {"windows_version", "2000sp4"}, {"memory", "128mb"}}));
    CHECK(told.process().memoryProfile() == x86::findMemoryProfile("128mb"));
    CHECK(told.cpu().memorySize() == x86::kProfileMemorySize);
    CHECK(told.cpu().cpuProfile == x86::findCpuProfile("pentium-ii") && told.process().cpuMhz() == 300);
    CHECK(told.process().windowsVersion() == x86::findWindowsVersion("2000sp4"));
    CHECK(told.process().loader() == x86::Win32Process::ntLoader());
    // The registry's clock is the one asked for, not the profile's 266.
    const auto mhz =
        told.process().registryValue("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "~MHz");
    CHECK(mhz && mhz->size() == 4 && (*mhz)[0] == 300 % 256 && (*mhz)[1] == 300 / 256);
    CHECK(static_cast<bool>(told.load())); // no Scooby.exe
}

} // namespace

static const test::Suite kSuite("scoobydoo.unit.machine",
                                {
                                    {"the launcher's rows", [](const std::filesystem::path &) { testRows(); }},
                                    {"the process", testProcess},
                                });
