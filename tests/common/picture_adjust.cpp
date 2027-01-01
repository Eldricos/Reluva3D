// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Brightness, contrast and the colour-vision filter on the processor
// (common/picture_adjust.h), as a renderer without the post stage uses
// them on a palette and a frame, from the player's settings.
//
//   reluva-tests common.unit.picture_adjust

#include "common/picture_adjust.h"
#include "common/settings.h"
#include "common/system.h"
#include "tests/support/test.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <vector>

using namespace reluva;

namespace {

using Vision = DisplayOptions::ColourVision;

DisplayOptions looked(Vision vision, int brightness = 100, int contrast = 100) {
    DisplayOptions o;
    o.colourVision = vision;
    o.brightness = brightness;
    o.contrast = contrast;
    return o;
}

int apart(Color a, Color b) {
    return std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b);
}

// At the defaults it's nothing; brightness and contrast as the post stage
// works them out on light, black kept black.
void testLight() {
    const PictureAdjustment none(DisplayOptions{});
    CHECK(none.none());
    const Color c = none.apply({12, 200, 99});
    CHECK(c.r == 12 && c.g == 200 && c.b == 99);
    const PictureAdjustment brighter(looked(Vision::kOff, 200));
    CHECK(!brighter.none());
    CHECK(brighter.apply({0, 0, 0}).r == 0 && brighter.apply({255, 255, 255}).g == 255);
    // Twice the light of 128 (0.216) is 0.432: 176 as a value.
    CHECK(std::abs(brighter.apply({128, 128, 128}).b - 176) <= 1);
    const PictureAdjustment contrast(looked(Vision::kOff, 100, 150));
    CHECK(contrast.apply({0, 0, 0}).r == 0 && std::abs(contrast.apply({128, 128, 128}).r - 128) <= 1);
    CHECK(contrast.apply({64, 64, 64}).r < 64 && contrast.apply({200, 200, 200}).r > 200);
    // A frame's pixels, alpha kept.
    std::vector<uint8_t> rgba = {128, 128, 128, 77, 0, 0, 0, 255};
    brighter.applyRgba(rgba.data(), 2);
    CHECK(std::abs(rgba[0] - 176) <= 1 && rgba[3] == 77 && rgba[4] == 0 && rgba[7] == 255);
}

// Each filter keeps greys grey. Shown, red and green come closer for the
// red- and green-blind, blue and green for the blue-blind; corrected, the
// colours that vision confuses are further apart as it sees them.
void testVision() {
    for (const Vision v : {Vision::kProtanopia, Vision::kDeuteranopia, Vision::kTritanopia, Vision::kShowProtanopia,
                           Vision::kShowDeuteranopia, Vision::kShowTritanopia}) {
        const PictureAdjustment a(looked(v));
        CHECK(!a.none());
        for (const uint8_t g : {uint8_t(0), uint8_t(60), uint8_t(128), uint8_t(255)}) {
            const Color out = a.apply({g, g, g});
            CHECK(std::abs(out.r - g) <= 1 && std::abs(out.g - g) <= 1 && std::abs(out.b - g) <= 1);
        }
    }
    const Color red{220, 60, 40};
    const Color green{90, 160, 50};
    const Color blue{40, 90, 200};
    const Color teal{40, 150, 140};
    for (const auto &[shown, corrected, one, other] :
         {std::tuple{Vision::kShowProtanopia, Vision::kProtanopia, red, green},
          std::tuple{Vision::kShowDeuteranopia, Vision::kDeuteranopia, red, green},
          std::tuple{Vision::kShowTritanopia, Vision::kTritanopia, blue, teal}}) {
        const PictureAdjustment sees(looked(shown));
        const PictureAdjustment fixed(looked(corrected));
        CHECK(apart(sees.apply(one), sees.apply(other)) < apart(one, other));
        CHECK(apart(sees.apply(fixed.apply(one)), sees.apply(fixed.apply(other))) >
              apart(sees.apply(one), sees.apply(other)));
    }
    // The published simulations' rows each sum to one: white stays white.
    for (const Vision v : {Vision::kShowProtanopia, Vision::kShowDeuteranopia, Vision::kShowTritanopia}) {
        const std::array<float, 9> m = colourVisionMatrix(v);
        for (int r = 0; r < 3; ++r)
            CHECK(std::abs(m[size_t(3 * r)] + m[size_t(3 * r + 1)] + m[size_t(3 * r + 2)] - 1.0f) < 1e-4f);
    }
}

// The launcher's values, as a game's settings give them.
void testSetting() {
    CHECK(settings::display({}).colourVision == Vision::kOff);
    CHECK(settings::display({{settings::kColourVision, "deuteranopia"}}).colourVision == Vision::kDeuteranopia);
    CHECK(settings::display({{settings::kColourVision, "show-tritanopia"}}).colourVision == Vision::kShowTritanopia);
    CHECK(settings::display({{settings::kColourVision, "achromatopsia"}}).colourVision == Vision::kOff);
    CHECK(colourVisionFromSetting("protanopia") == Vision::kProtanopia);
}

const test::Suite kSuite("common.unit.picture_adjust",
                         {
                             {"light", [](const std::filesystem::path &) { testLight(); }},
                             {"vision", [](const std::filesystem::path &) { testVision(); }},
                             {"setting", [](const std::filesystem::path &) { testSetting(); }},
                         });

} // namespace
