// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The host without the game's programs: what it says of files that are
// missing or aren't programs, and that it ends by itself either way.
//
//   reluva-tests lithtech.unit.player

#include "engines/lithtech/host/player.h"
#include "tests/engines/lithtech/made_up_game.h"
#include "tests/support/test.h"

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

// What the player says once it has stopped; empty if it hasn't in time.
std::string stopped(const std::filesystem::path &dir, const std::filesystem::path &saves) {
    lithtech::Player player(dir, saves);
    CHECK(!player.suspend(std::chrono::milliseconds(0))); // nothing runs yet
    player.start();
    std::string error;
    for (int i = 0; i < 1000 && !player.finished(error); ++i)
        player.waitForFrame(std::chrono::milliseconds(10));
    CHECK(player.finished(error));
    std::vector<uint32_t> pixels;
    int width = 0;
    int height = 0;
    CHECK(!player.frame(pixels, width, height));
    return error;
}

void testFiles(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    test::makeInstall(dir);
    const std::string broken = stopped(dir, tmp / "saves");
    CHECK(broken.find("mss32.dll: ") == 0);
    CHECK(std::filesystem::is_directory(tmp / "saves"));
    std::filesystem::remove(dir / "Game" / "mss32.dll");
    CHECK(stopped(dir, tmp / "saves").find("No mss32.dll in ") == 0);
}

// Let go of without having been started, and as it starts.
void testLeaving(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    test::makeInstall(dir);
    { const lithtech::Player player(dir, tmp / "saves"); }
    {
        lithtech::Player player(dir, tmp / "saves");
        player.start();
    }
}

} // namespace

static const test::Suite kSuite("lithtech.unit.player",
                                {
                                    {"files", [](const std::filesystem::path &tmp) { testFiles(tmp); }},
                                    {"leaving", [](const std::filesystem::path &tmp) { testLeaving(tmp); }},
                                });
