// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's help, on a system with no window.

#include "engines/simant/help.h"
#include "common/headless_system.h"
#include "tests/support/test.h"

#include <filesystem>

namespace {

using namespace reluva;

void testTitles(const std::filesystem::path &) {
    CHECK(simant::titleWithoutNumber("Map Window (id=0x102)") == "Map Window");
    CHECK(simant::titleWithoutNumber("Release (All)") == "Release (All)");
    CHECK(simant::titleWithoutNumber("Glossary") == "Glossary" && simant::titleWithoutNumber("").empty());
}

void testMissing(const std::filesystem::path &folder) {
    simant::Help help;
    CHECK(help.open(folder / "SIMANT.HLP", simant::Help::kContents, 0));
    // With nothing to show, it's over at once.
    HeadlessSystem system;
    Surface game;
    game.create(640, 480, PixelFormat::kRGBA32);
    const Point pointer = help.read(system, game, Point(3, 4), [](const Event &) { return true; });
    CHECK(pointer.x == 3 && pointer.y == 4);
}

} // namespace

static const test::Suite kSuite("simant.unit.help", {{"titles", testTitles}, {"a missing file", testMissing}});
