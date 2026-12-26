// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// TerraGlyph's unit tests: the player, which runs the program on a thread
// of its own, with a folder it can't run; and the process's registry, kept
// in the save folder between runs.
//
//   reluva-tests terraglyph.unit.player

#include "engines/terraglyph/host/game_process.h"
#include "engines/terraglyph/host/player.h"

#include "tests/support/test.h"

#include <chrono>
#include <fstream>
#include <iterator>
#include <thread>

using namespace reluva;

namespace {

// Waits for the player's thread to stop, up to ten seconds.
bool finishes(terraglyph::Player &player, bool &ended, std::string &error) {
    for (int i = 0; i < 1000; ++i) {
        if (player.finished(ended, error))
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

// With neither of the game's two files, it stops at once, saying which it
// looked for first, and shows no frame.
void testEmptyFolder(const std::filesystem::path &tmp) {
    terraglyph::Player player(tmp, tmp / "save");
    player.start();
    bool ended = true;
    std::string error;
    CHECK(finishes(player, ended, error));
    CHECK(!ended);
    CHECK(error.find("No binkw32.dll") != std::string::npos);
    std::vector<uint32_t> pixels;
    CHECK(!player.frame(pixels));
}

// Files by the right names that aren't programs: it says which.
void testNotPrograms(const std::filesystem::path &tmp) {
    for (const char *name : {"binkw32.dll", "Scooby.exe"})
        std::ofstream(tmp / name) << "not the game's";
    terraglyph::Player player(tmp, tmp / "save");
    player.start();
    bool ended = true;
    std::string error;
    CHECK(finishes(player, ended, error));
    CHECK(!ended);
    CHECK(error.rfind("binkw32.dll: ", 0) == 0);
}

// Input given to a player whose program has stopped is dropped.
void testInputAfterStopping(const std::filesystem::path &tmp) {
    terraglyph::Player player(tmp, tmp / "save");
    player.start();
    bool ended = false;
    std::string error;
    CHECK(finishes(player, ended, error));
    Event click;
    click.type = EventType::kMouseDown;
    click.button = MouseButton::kLeft;
    player.input(click);
    CHECK(player.finished(ended, error));
}

constexpr const char *kKey = "HKEY_LOCAL_MACHINE\\Software\\TerraGlyph\\Scooby";

std::string text(const std::optional<std::vector<uint8_t>> &value) {
    if (!value)
        return "(none)";
    std::string s(value->begin(), value->end());
    if (!s.empty() && s.back() == '\0')
        s.pop_back();
    return s;
}

// What the program writes under its key is there in the next run on the
// same save folder; other keys' values aren't kept.
void testRegistryKept(const std::filesystem::path &tmp) {
    {
        terraglyph::GameProcess game(tmp, tmp / "save");
        x86::Win32Process &p = game.process();
        p.setRegistryString(kKey, "FBFTitleMovies", "Yes");
        p.registryWritten(kKey, "FBFTitleMovies");
        p.setRegistryString(kKey, "Music", "0.50");
        p.registryWritten(kKey, "Music");
        p.setRegistryString("HKEY_LOCAL_MACHINE\\Software\\Other", "Kept", "No");
        p.registryWritten("HKEY_LOCAL_MACHINE\\Software\\Other", "Kept");
    }
    std::ifstream file(tmp / "save" / "registry.txt");
    const std::string kept((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CHECK(kept == "FBFTitleMovies=Yes\nMusic=0.50\n");
    terraglyph::GameProcess again(tmp, tmp / "save");
    CHECK(text(again.process().registryValue(kKey, "FBFTitleMovies")) == std::string("Yes"));
    CHECK(text(again.process().registryValue(kKey, "music")) == std::string("0.50"));
}

// With no save folder, nothing is written, and the next run starts empty.
void testRegistryWithoutSaveFolder(const std::filesystem::path &tmp) {
    {
        terraglyph::GameProcess game(tmp);
        game.process().setRegistryString(kKey, "FBF", "Yes");
        game.process().registryWritten(kKey, "FBF");
    }
    CHECK(!std::filesystem::exists(tmp / "registry.txt"));
    terraglyph::GameProcess again(tmp);
    CHECK(text(again.process().registryValue(kKey, "FBF")) == std::string("(none)"));
}

} // namespace

static const reluva::test::Suite
    kSuite("terraglyph.unit.player",
           {
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"not programs", [](const std::filesystem::path &tmp) { testNotPrograms(tmp); }},
               {"input after stopping", [](const std::filesystem::path &tmp) { testInputAfterStopping(tmp); }},
               {"registry kept", [](const std::filesystem::path &tmp) { testRegistryKept(tmp); }},
               {"registry without a save folder",
                [](const std::filesystem::path &tmp) { testRegistryWithoutSaveFolder(tmp); }},
           });
