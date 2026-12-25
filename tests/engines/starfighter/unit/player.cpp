// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter's unit tests: the player, which runs the program on
// a thread of its own, with made-up programs; and what's kept of the
// registry between runs.

#include "engines/starfighter/host/game_process.h"
#include "engines/starfighter/host/player.h"

#include "tests/support/pe_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <chrono>
#include <string>
#include <thread>
#include <vector>

using namespace reluva;

namespace {

using starfighter::GameProcess;
using starfighter::Player;

void writeProgram(const std::filesystem::path &tmp, const std::vector<uint8_t> &code) {
    test::writeFile(tmp / "Game" / "mss32.dll", test::makePe({}));
    // Its one import's address is at 0x401030, after the directory and the names' table.
    test::writeFile(tmp / "Game" / "Europa.exe", test::makePe({{{"KERNEL32.dll", {"Sleep"}}}, 0x400000, false, code}));
}

// Whether `done` holds within ten seconds.
template<typename F>
bool soon(F done) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!done()) {
        if (std::chrono::steady_clock::now() > end)
            return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

void testEnds(const std::filesystem::path &tmp) {
    std::string error;
    {
        writeProgram(tmp, {0xc3}); // ret
        Player player(tmp, tmp / "saves", {}, nullptr);
        CHECK(!player.pause(true) && player.pause(false)); // nothing to pause yet
        player.start();
        CHECK(soon([&] { return player.finished(error); }) && error.empty());
        CHECK(!player.pause(true));
    }
    Player none(tmp / "empty", {}, {}, nullptr);
    none.start();
    CHECK(soon([&] { return none.finished(error); }) && error.find("mss32.dll") != std::string::npos);
}

// A program that never ends paused, let go on, and stopped as the player
// goes: one always busy, and one asleep for good.
void testStops(const std::filesystem::path &tmp) {
    std::string error;
    {
        writeProgram(tmp, {0xeb, 0xfe}); // jmp to itself
        Player player(tmp, tmp / "saves", {}, nullptr);
        player.start();
        CHECK(soon([&] { return player.pause(true); }));
        CHECK(player.pause(false) && !player.finished(error));
        CHECK(player.pause(true)); // stopped while paused
    }
    writeProgram(tmp, {0x6a, 0xff, 0xff, 0x15, 0x30, 0x10, 0x40, 0}); // push -1; call [Sleep]
    Player player(tmp, tmp / "saves", {}, nullptr);
    player.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    CHECK(!player.finished(error));
}

// The program's own values come back in the next run; the installer's
// aren't kept, so the size chosen now is the one used.
void testRegistryKept(const std::filesystem::path &tmp) {
    const std::string game = "\\SOFTWARE\\LucasArts Entertainment Company LLC\\Star Wars Starfighter\\1.0";
    const std::string own = "HKEY_CURRENT_USER" + game;
    const std::string installed = "HKEY_LOCAL_MACHINE" + game + "\\Renderers\\Direct3D";
    const auto write = [](GameProcess &run, const std::string &key, const std::string &name, uint32_t type,
                          const std::vector<uint8_t> &data) {
        run.process().setRegistryValue(key, name, type, data);
        run.process().registryWritten(key, name);
    };
    {
        GameProcess run(tmp, tmp / "saves", {});
        write(run, own, "consolepos", 4, {1, 2, 0xfe, 0xff});
        write(run, own + "\\Renderers", "", 1, {'x', 0});
        write(run, own, "consolepos", 4, {9, 0, 0, 0});
        write(run, installed, "DefaultWidth", 4, {1, 0, 0, 0});
    }
    GameProcess run(tmp, tmp / "saves", {{800, 600}});
    uint32_t type = 0;
    CHECK(run.process().registryValue(own, "consolepos", &type) == std::vector<uint8_t>({9, 0, 0, 0}) && type == 4);
    CHECK(run.process().registryValue(own + "\\Renderers", "", &type) == std::vector<uint8_t>({'x', 0}) && type == 1);
    CHECK(run.process().registryValue(installed, "DefaultWidth") == std::vector<uint8_t>({0x20, 3, 0, 0}));
}

} // namespace

static const reluva::test::Suite
    kSuite("starfighter.unit.player",
           {
               {"ends", [](const std::filesystem::path &tmp) { testEnds(tmp); }},
               {"stops", [](const std::filesystem::path &tmp) { testStops(tmp); }},
               {"registry kept", [](const std::filesystem::path &tmp) { testRegistryKept(tmp); }},
           });
