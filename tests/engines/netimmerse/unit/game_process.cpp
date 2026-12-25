// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Alpha Team's process without the game's files: the display modes
// it's offered (docs/common/x86/windows.md, Display modes), and the one its
// Game.txt keeps offered with them, so the game can set it again at its
// start whatever is offered then; and the launcher's row that asks for
// more.

#include "emulation/x86/display_modes.h"
#include "engines/netimmerse/alphateam/game_process.h"
#include "engines/registry.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using netimmerse::alphateam::GameProcess;
using x86::DisplayMode;

constexpr uint32_t kMemoryMb = 64; // enough to load nothing

bool has(const std::vector<DisplayMode> &modes, DisplayMode mode) {
    return std::find(modes.begin(), modes.end(), mode) != modes.end();
}

// A Game.txt with `kept`'s settings, as the game writes it: in text mode,
// so with CR-LF line ends, between its first and last lines.
void writeGameTxt(const std::filesystem::path &dir, const std::vector<std::string> &kept) {
    std::filesystem::create_directories(dir);
    std::ofstream out(dir / "Game.txt", std::ios::binary);
    out << "##  Game.txt\r\n\r\n";
    for (const std::string &line : kept)
        out << line << "\r\n";
    out << "P0Space  M1010\r\n\r\n##  End\r\n";
}

// A save folder whose Game.txt keeps `kept` (none: no Game.txt), and one
// in the game folder keeping `installed`; and a process loading from that
// game folder, which has no program, so failing.
struct Saved {
    GameProcess game;
    Saved(const std::filesystem::path &tmp, const std::string &name, const std::vector<std::string> &kept,
          x86::DisplayModeChoice modes = {}, const std::vector<std::string> &installed = {})
        : game(tmp / name / "game", kMemoryMb, std::move(modes)) {
        std::filesystem::create_directories(tmp / name / "game");
        std::filesystem::create_directories(tmp / name / "save");
        if (!kept.empty())
            writeGameTxt(tmp / name / "save", kept);
        if (!installed.empty())
            writeGameTxt(tmp / name / "game", installed);
        game.setSaveFolder(tmp / name / "save");
        CHECK(static_cast<bool>(game.load())); // no LEGOATeam.exe
    }
};

std::vector<std::string> mode(int width, int height, int bits) {
    return {"BPP  " + std::to_string(bits), "Height  " + std::to_string(height), "Width  " + std::to_string(width)};
}

void testSavedMode(const std::filesystem::path &tmp) {
    // Chosen from more, then started with the six of its time: offered
    // with them, in its place, through DirectDraw and Windows alike.
    Saved wide(tmp, "wide", mode(1920, 1080, 32));
    const std::vector<DisplayMode> &drawn = wide.game.directX().modes;
    CHECK(drawn.size() == 7 && drawn.back() == (DisplayMode{1920, 1080, 32}));
    CHECK(has(wide.game.process().displayModes, {1920, 1080, 32}) && wide.game.process().displayModes.size() == 10);
    // One of the six, or one past what more offers, or no Game.txt's
    // mode at all: nothing added.
    CHECK(Saved(tmp, "listed", mode(1024, 768, 32)).game.directX().modes.size() == 6);
    CHECK(Saved(tmp, "large", mode(8192, 4608, 32)).game.directX().modes.size() == 6);
    CHECK(Saved(tmp, "eight", mode(1920, 1080, 8)).game.directX().modes.size() == 6);
    CHECK(Saved(tmp, "none", {"P0Time  1793119257"}).game.directX().modes.size() == 6);
    // The save folder's Game.txt is the one the game reads, before the
    // install's; with none saved, the install's.
    Saved both(tmp, "both", mode(1920, 1080, 32), {}, mode(1280, 1024, 16));
    CHECK(has(both.game.directX().modes, {1920, 1080, 32}) && !has(both.game.directX().modes, {1280, 1024, 16}));
    Saved installed(tmp, "installed", {}, {}, mode(1280, 1024, 16));
    CHECK(has(installed.game.directX().modes, {1280, 1024, 16}) && installed.game.directX().modes.size() == 7);
    // With more, up to a smaller desktop than the one it was chosen on.
    Saved laptop(tmp, "laptop", mode(1920, 1080, 16), x86::DisplayModeChoice{true, DisplayMode{1366, 768, 32}});
    CHECK(has(laptop.game.directX().modes, {1366, 768, 16}) && has(laptop.game.directX().modes, {1920, 1080, 16}));
    CHECK(!has(laptop.game.directX().modes, {1920, 1080, 32}));
}

void testOption() {
    const MetaEngine *engine = findEngine("netimmerse");
    if (!engine)
        return test::fail("netimmerse isn't registered");
    const std::vector<GameOption> options = engine->options("legoalphateam", {});
    CHECK(options.size() == 1);
    if (options.empty())
        return;
    CHECK(options[0].key == "display_modes" && options[0].choices.size() == 2);
    CHECK(options[0].choices[0].first == "game" && options[0].choices[1].first == "more");
    CHECK(engine->options("other", {}).empty());
}

} // namespace

static const test::Suite kSuite("netimmerse.unit.game_process",
                                {
                                    {"the mode Game.txt keeps", testSavedMode},
                                    {"the launcher's row", [](const std::filesystem::path &) { testOption(); }},
                                });
