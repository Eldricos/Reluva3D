// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Black-frame insertion's count (common/black_frames.h,
// docs/common/graphics/presentation.md): how many black refreshes follow
// a picture at each display's rate, and the setting that asks for it.
//
//   reluva-tests common.unit.black_frames

#include "common/black_frames.h"
#include "common/settings.h"
#include "tests/support/test.h"

#include <cmath>
#include <filesystem>
#include <limits>

using namespace reluva;

namespace {

void testCount() {
    // Below 120 Hz, none: a black refresh would halve a 60 Hz picture's rate.
    CHECK(black_frames::count(60, 0) == 0);
    CHECK(black_frames::count(100, 0) == 0);
    CHECK(black_frames::count(118.9, 0) == 0);
    // At 60 a second: one black after each picture at 119.88, 120 and
    // 144 Hz (72 a second there), two at 165 and 180, three at 240, five at 360.
    CHECK(black_frames::count(119.88, 0) == 1);
    CHECK(black_frames::count(120, 0) == 1);
    CHECK(black_frames::count(144, 0) == 1);
    CHECK(black_frames::count(165, 0) == 2);
    CHECK(black_frames::count(180, 60) == 2);
    CHECK(black_frames::count(240, 0) == 3);
    CHECK(black_frames::count(360, 0) == 5);
    // Halfway, the faster: 150 Hz is a picture every two refreshes, 75 a second.
    CHECK(black_frames::count(150, 60) == 1);
    // The game's own frame limit is aimed for instead.
    CHECK(black_frames::count(240, 120) == 1);
    CHECK(black_frames::count(120, 120) == 0);
    CHECK(black_frames::count(144, 70) == 1);
    CHECK(black_frames::count(280, 70) == 3);
    // A rate a display can't have.
    CHECK(black_frames::count(0, 0) == 0);
    CHECK(black_frames::count(-144, 0) == 0);
    CHECK(black_frames::count(std::numeric_limits<double>::quiet_NaN(), 0) == 0);
    CHECK(black_frames::count(5000, 0) == 0);
}

void testShownRate() {
    CHECK(std::abs(black_frames::shownRate(144, 1) - 72) < 1e-9);
    CHECK(std::abs(black_frames::shownRate(240, 3) - 60) < 1e-9);
    CHECK(std::abs(black_frames::shownRate(60, 0) - 60) < 1e-9);
    CHECK(black_frames::shownRate(120, -1) == 0);
}

void testSetting() {
    CHECK(!settings::display({}).blackFrames);
    CHECK(settings::display({{settings::kBlackFrames, "1"}}).blackFrames);
    CHECK(!settings::display({{settings::kBlackFrames, "0"}}).blackFrames);
}

static const test::Suite kSuite("common.unit.black_frames",
                                {{"count", [](const std::filesystem::path &) { testCount(); }},
                                 {"shown rate", [](const std::filesystem::path &) { testShownRate(); }},
                                 {"setting", [](const std::filesystem::path &) { testSetting(); }}});

} // namespace
