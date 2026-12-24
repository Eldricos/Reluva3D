// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How wide flight is drawn (src/engines/xwing/host/game_process.h).

#include "engines/xwing/host/game_process.h"

#include "tests/support/test.h"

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

} // namespace

static const reluva::test::Suite kSuite("xwing.unit.widescreen", {{"widths", testWidths}, {"too wide", testTooWide}});
