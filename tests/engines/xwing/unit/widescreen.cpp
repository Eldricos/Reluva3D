// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The sizes flight is drawn at (src/engines/xwing/host/game_process.h).

#include "engines/xwing/host/game_process.h"

#include "tests/support/test.h"

#include <algorithm>

using reluva::xwing::GameProcess;

namespace {

void testWidths(const std::filesystem::path &) {
    CHECK(GameProcess::widened(480, 4, 3) == 640);
    CHECK(GameProcess::widened(480, 16, 9) == 854 && GameProcess::widened(480, 16, 10) == 768);
    CHECK(GameProcess::widened(480, 21, 9) == 1120);
    CHECK(GameProcess::widened(768, 16, 9) == 1366);
}

// The game draws nothing wider than 1600.
void testTooWide(const std::filesystem::path &) {
    CHECK(GameProcess::widened(900, 16, 9) == 1600 && GameProcess::widened(1200, 16, 9) == 0);
    CHECK(GameProcess::widened(480, 0, 0) == 0);
}

// Flight doesn't start at a size the display hasn't got.
void testSizes(const std::filesystem::path &folder) {
    GameProcess game(folder, {}, folder, "");
    const auto &modes = game.directX().modes;
    for (const auto &[width, height] : {std::pair{640, 480}, std::pair{800, 600}, std::pair{1024, 768},
                                        std::pair{1152, 864}, std::pair{1280, 1024}, std::pair{1600, 1200}})
        CHECK(std::any_of(modes.begin(), modes.end(), [w = width, h = height](const auto &mode) {
            return mode.width == w && mode.height == h && mode.bits == 16;
        }));
}

} // namespace

static const reluva::test::Suite kSuite("xwing.unit.widescreen",
                                        {{"widths", testWidths}, {"too wide", testTooWide}, {"sizes", testSizes}});
