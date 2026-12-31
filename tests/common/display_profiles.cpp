// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Display profiles (common/settings.h) and the testbed's pattern their
// preview shows (common/test_pattern.h).
//
//   reluva-tests common.unit.display_profiles

#include "common/settings.h"
#include "common/test_pattern.h"
#include "tests/support/test.h"

#include <filesystem>
#include <map>
#include <string>

using namespace reluva;

namespace {

void testProfile() {
    // The game's own look is set aside for the profile's, whole; the rest
    // of its settings stay.
    const std::map<std::string, std::string> game{
        {settings::kScanlines, "80"}, {settings::kMask, "50"}, {settings::kZoom, "150"}, {settings::kFullscreen, "1"}};
    const std::map<std::string, std::string> profile{
        {settings::kCurvature, "40"}, {settings::kMask, "20"}, {"dead_zone", "5"}};
    const auto merged = settings::withDisplayProfile(game, profile);
    CHECK(merged.count(settings::kScanlines) == 0 && merged.at(settings::kMask) == "20");
    CHECK(merged.at(settings::kCurvature) == "40" && merged.at(settings::kZoom) == "150");
    CHECK(merged.at(settings::kFullscreen) == "1" && merged.count("dead_zone") == 0);
    const DisplayOptions d = settings::display(merged);
    CHECK(d.scanlines == 0 && d.mask == 20 && d.curvature == 40 && d.zoom == 150 && d.fullscreen);
    // An empty profile is no look at all: Reluva's defaults.
    CHECK(settings::display(settings::withDisplayProfile(game, {})).pixels == DisplayOptions{}.pixels);
    CHECK(settings::display(settings::withDisplayProfile(game, {})).mask == 0);
    // Every look key is one display() reads: set alone, the look's not the default.
    const std::map<std::string, std::string> unusual{
        {settings::kPixels, "nearest"},     {settings::kShaderScaling, "1"}, {settings::kBrightness, "150"},
        {settings::kContrast, "150"},       {settings::kScanlines, "10"},    {settings::kMask, "10"},
        {settings::kVignette, "10"},        {settings::kCrtPreset, "tv"},    {settings::kMaskType, "slot"},
        {settings::kConvergence, "10"},     {settings::kDoubleScan, "1"},    {settings::kCurvature, "10"},
        {settings::kCorners, "10"},         {settings::kBloom, "10"},        {settings::kHalation, "10"},
        {settings::kComposite, "10"},       {settings::kPersistence, "10"},  {settings::kInterlace, "1"},
        {settings::kRendererLook, "voodoo"}};
    for (const char *key : settings::lookKeys()) {
        const auto value = unusual.find(key);
        CHECK(value != unusual.end());
        if (value != unusual.end())
            CHECK(!(settings::display({*value}) == DisplayOptions{}));
    }
}

void testPattern() {
    Surface indices;
    test_pattern::indices(indices);
    CHECK(indices.w == 320 && indices.h == 200 && indices.format == PixelFormat::kCLUT8);
    Color palette[256];
    test_pattern::palette(1234, palette);
    CHECK(palette[255].r == 255 && palette[255].g == 255 && palette[255].b == 255);
    // The picture is the indices through that palette; another time, another palette.
    Surface rgba;
    test_pattern::picture(1234, rgba);
    CHECK(rgba.w == 320 && rgba.h == 200 && rgba.format == PixelFormat::kRGBA32);
    bool same = true;
    for (int y = 0; y < 200; y += 7)
        for (int x = 0; x < 320; x += 11) {
            const Color &c = palette[indices.row(y)[x]];
            const uint8_t *p = rgba.row(y) + x * 4;
            same = same && p[0] == c.r && p[1] == c.g && p[2] == c.b && p[3] == 255;
        }
    CHECK(same);
    Surface later;
    test_pattern::picture(3000, later);
    CHECK(later.pixels != rgba.pixels);
    // No index is 255, the testbed's crosshair's.
    bool plasma = true;
    for (uint8_t i : indices.pixels)
        plasma = plasma && i < 255;
    CHECK(plasma);
}

} // namespace

static const test::Suite kSuite("common.unit.display_profiles",
                                {{"profile", [](const std::filesystem::path &) { testProfile(); }},
                                 {"pattern", [](const std::filesystem::path &) { testPattern(); }}});
