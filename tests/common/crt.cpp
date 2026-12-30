// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The CRT model's shared rules (common/crt.h,
// docs/common/graphics/presentation.md): masks by the window's pixels,
// double-scanned lines, and presets read with the settings, a key of the
// player's own winning over the preset's.
//
//   reluva-tests common.unit.crt

#include "common/crt.h"
#include "common/settings.h"
#include "tests/support/test.h"

#include <array>
#include <filesystem>

using namespace reluva;
using Mask = DisplayOptions::Mask;

namespace {

void testMasks() {
    const std::array<float, 3> red{1, 0, 0};
    const std::array<float, 3> green{0, 1, 0};
    const std::array<float, 3> blue{0, 0, 1};
    const std::array<float, 3> dark{0, 0, 0};
    CHECK(crt::mask(Mask::kGrille, 0, 7, 1) == red && crt::mask(Mask::kGrille, 4, 0, 1) == green);
    CHECK(crt::mask(Mask::kGrille, 5, 3, 1) == blue);
    // Slots: a dark row every four, every other triad's two rows down.
    CHECK(crt::mask(Mask::kSlot, 0, 3, 1) == dark && crt::mask(Mask::kSlot, 1, 2, 1) == green);
    CHECK(crt::mask(Mask::kSlot, 3, 1, 1) == dark && crt::mask(Mask::kSlot, 3, 3, 1) == red);
    // Shadow: each row a phosphor on from the last.
    CHECK(crt::mask(Mask::kShadow, 0, 0, 1) == red && crt::mask(Mask::kShadow, 0, 1, 1) == green);
    CHECK(crt::mask(Mask::kShadow, 2, 1, 1) == red);
    // Part strength: the others let through by 1 - strength.
    const std::array<float, 3> part = crt::mask(Mask::kGrille, 1, 0, 0.25f);
    CHECK(part[0] == 0.75f && part[1] == 1 && part[2] == 0.75f);
    // Each pattern repeats at its period, as the basic tier tiles it.
    for (Mask type : {Mask::kGrille, Mask::kSlot, Mask::kShadow}) {
        int w = 0;
        int h = 0;
        crt::maskPeriod(type, w, h);
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 12; ++x)
                CHECK(crt::mask(type, x, y, 1) == crt::mask(type, x + w, y + h, 1));
    }
}

void testDoubleScan() {
    DisplayOptions o;
    CHECK(crt::linesPerRow(o, 200) == 1);
    o.doubleScan = DisplayOptions::DoubleScan::kAuto;
    CHECK(crt::linesPerRow(o, 200) == 2 && crt::linesPerRow(o, 240) == 2 && crt::linesPerRow(o, 400) == 1);
    o.doubleScan = DisplayOptions::DoubleScan::kOn;
    CHECK(crt::linesPerRow(o, 480) == 2);
    CHECK(settings::display({{settings::kDoubleScan, "auto"}}).doubleScan == DisplayOptions::DoubleScan::kAuto);
    CHECK(settings::display({{settings::kDoubleScan, "1"}}).doubleScan == DisplayOptions::DoubleScan::kOn);
}

void testPresets() {
    DisplayOptions o;
    CHECK(!crt::applyPreset(o, "plasma") && o == DisplayOptions{});
    const DisplayOptions tv = settings::display({{settings::kCrtPreset, "tv"}});
    CHECK(tv.maskType == Mask::kSlot && tv.mask > 0 && tv.scanlines > 0 && tv.convergence > 0);
    const DisplayOptions pc = settings::display({{settings::kCrtPreset, "pc"}});
    CHECK(pc.maskType == Mask::kShadow && pc.doubleScan == DisplayOptions::DoubleScan::kAuto);
    // The player's own keys win, wherever they are in the section.
    const DisplayOptions mine = settings::display(
        {{settings::kCrtPreset, "arcade"}, {settings::kScanlines, "10"}, {settings::kMaskType, "shadow"}});
    CHECK(mine.scanlines == 10 && mine.maskType == Mask::kShadow && mine.mask > 0);
    // LCD: none of the tube's looks, though the rest is kept.
    const DisplayOptions lcd = settings::display({{settings::kCrtPreset, "lcd"}, {settings::kZoom, "150"}});
    CHECK(lcd.mask == 0 && lcd.scanlines == 0 && lcd.vignette == 0 && lcd.zoom == 150);
    CHECK(settings::display({{settings::kConvergence, "250"}}).convergence == 100);
}

} // namespace

static const test::Suite kSuite("common.unit.crt",
                                {{"masks", [](const std::filesystem::path &) { testMasks(); }},
                                 {"double scan", [](const std::filesystem::path &) { testDoubleScan(); }},
                                 {"presets", [](const std::filesystem::path &) { testPresets(); }}});
