// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Sith's unit tests: the machine each game's program is told of
// (engines/hosted_machine.h), as the launcher offers it and the process
// takes it.
//
//   reluva-tests sith.unit.machine

#include "emulation/x86/memory_profile.h"
#include "engines/hosted_machine.h"
#include "engines/registry.h"
#include "engines/sith/folders.h"
#include "engines/sith/host/game_process.h"

#include "tests/engines/sith/fixtures.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::sith;
using namespace reluva::sith::testing;

namespace {

// The shared rows, after the game's own; the process counts RDTSC by the
// instructions run, so the clock's tooltips say it reaches only Windows.
void testRows() {
    const MetaEngine *engine = findEngine("sith");
    if (!engine)
        return test::fail("sith isn't registered");
    const std::vector<GameOption> options = engine->engineOptions();
    const std::vector<GameOption> shared = hostedMachineOptions(TimeStampCount::kByInstructions);
    CHECK(options.size() > shared.size());
    size_t found = 0;
    for (const GameOption &o : options)
        for (const GameOption &s : shared)
            if (o.key == s.key && o.tooltip == s.tooltip && o.choices == s.choices)
                ++found;
    CHECK(found == shared.size());
}

// Unasked, no profile, 1000 MHz, no version, Loader{} and the host's memory;
// asked, the settings', the version's loader chosen and the memory sized as
// the process is made. Its time stamp
// counter counts the instructions run, whatever the clock.
void testProcess(const stdfs::path &tmp) {
    makeInstall(tmp / "install");
    const GameFolders folders = findFolders(tmp / "install", {});
    GameProcess plain(folders, tmp / "save");
    CHECK(!plain.cpu().cpuProfile && plain.process().cpuMhz() == 1000 && !plain.process().windowsVersion());
    CHECK(plain.process().loader() == x86::Win32Process::Loader{});
    CHECK(!plain.process().memoryProfile() && plain.cpu().memorySize() == 256u << 20);
    CHECK(!plain.cpu().timeStamp);
    GameProcess told(
        folders, tmp / "save", {},
        hostedMachine({{"cpu", "pentium"}, {"cpu_mhz", "90"}, {"windows_version", "95osr2"}, {"memory", "32mb"}}));
    CHECK(told.process().memoryProfile() == x86::findMemoryProfile("32mb"));
    CHECK(told.cpu().memorySize() == x86::kProfileMemorySize);
    CHECK(told.cpu().cpuProfile == x86::findCpuProfile("pentium") && told.process().cpuMhz() == 90);
    CHECK(told.process().windowsVersion() == x86::findWindowsVersion("95osr2"));
    CHECK(told.process().loader() == x86::Win32Process::windows9xLoader());
    CHECK(!told.cpu().timeStamp);
    const auto mhz =
        told.process().registryValue("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "~MHz");
    CHECK(mhz && mhz->size() == 4 && (*mhz)[0] == 90 && (*mhz)[1] == 0);
}

} // namespace

static const test::Suite kSuite("sith.unit.machine",
                                {
                                    {"the launcher's rows", [](const std::filesystem::path &) { testRows(); }},
                                    {"the process", testProcess},
                                });
