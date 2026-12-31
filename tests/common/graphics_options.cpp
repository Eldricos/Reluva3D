// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Graphics page's settings read (settings::graphics,
// docs/common/graphics/graphics-options.md): each unset as the game asks,
// counts brought down to the steps a device has, and the bias kept in range.
//
//   reluva-tests common.unit.graphics_options

#include "common/settings.h"
#include "tests/support/test.h"

#include <filesystem>

using namespace reluva;

namespace {

void testUnset() {
    CHECK(settings::graphics({}) == GraphicsOptions{});
    // As the Game is stored as nothing.
    CHECK(settings::graphics({{settings::kAntialiasing, ""}, {settings::kAnisotropy, ""}}) == GraphicsOptions{});
}

void testSamples() {
    const auto samples = [](const char *v) { return settings::graphics({{settings::kAntialiasing, v}}).samples; };
    CHECK(samples("off") == 1);
    CHECK(samples("2") == 2);
    CHECK(samples("4") == 4);
    CHECK(samples("8") == 8);
    // Between the steps, the one below; below them, as the game.
    CHECK(samples("6") == 4);
    CHECK(samples("16") == 8);
    CHECK(samples("1") == 0);
    CHECK(samples("x") == 0);
}

void testTextures() {
    CHECK(settings::graphics({{settings::kTextureFiltering, "trilinear"}}).trilinear);
    CHECK(!settings::graphics({{settings::kTextureFiltering, "bilinear"}}).trilinear);
    const auto anisotropy = [](const char *v) { return settings::graphics({{settings::kAnisotropy, v}}).anisotropy; };
    CHECK(anisotropy("off") == 1);
    CHECK(anisotropy("2") == 2);
    CHECK(anisotropy("16") == 16);
    CHECK(anisotropy("12") == 8);
    CHECK(anisotropy("64") == 16);
    const auto bias = [](const char *v) { return settings::graphics({{settings::kLodBias, v}}).lodBias; };
    CHECK(bias("-0.5") == -0.5f);
    CHECK(bias("1") == 1.0f);
    CHECK(bias("-9") == -2.0f);
    CHECK(bias("9") == 2.0f);
    CHECK(bias("none") == 0.0f);
}

void testRenderScale() {
    const auto scale = [](const char *v) { return settings::graphics({{settings::kRenderScale, v}}).renderScale; };
    CHECK(scale("") == 0);
    CHECK(scale("1") == 1);
    CHECK(scale("2") == 2);
    CHECK(scale("4") == 4);
    CHECK(scale("9") == 4);
    CHECK(scale("window") == GraphicsOptions::kAsTheWindow);
}

void testSupersampling() {
    const auto k = [](const char *v) { return settings::graphics({{settings::kSupersampling, v}}).supersampling; };
    CHECK(settings::graphics({}).supersampling == 1);
    CHECK(k("") == 1);
    CHECK(k("off") == 1);
    CHECK(k("2") == 2);
    CHECK(k("3") == 3);
    CHECK(k("4") == 4);
    CHECK(k("9") == 4);
}

void testEdgeSmoothing() {
    CHECK(!settings::graphics({}).edgeSmoothing);
    CHECK(settings::graphics({{settings::kEdgeSmoothing, "morphological"}}).edgeSmoothing);
    CHECK(!settings::graphics({{settings::kEdgeSmoothing, ""}}).edgeSmoothing);
    CHECK(!settings::graphics({{settings::kEdgeSmoothing, "smaa"}}).edgeSmoothing);
    CHECK(!settings::graphics({}).sharp2D);
    CHECK(settings::graphics({{settings::kSharp2D, "on"}}).sharp2D);
    CHECK(!settings::graphics({{settings::kSharp2D, "nearest"}}).sharp2D);
}

// Dithering only where the player lets the game's asking.
void testDither() {
    CHECK(!settings::graphics({}).dither);
    CHECK(settings::graphics({{settings::kDither, "game"}}).dither);
    CHECK(!settings::graphics({{settings::kDither, ""}}).dither);
    CHECK(!settings::graphics({{settings::kDither, "on"}}).dither);
}

static const test::Suite kSuite("common.unit.graphics_options",
                                {{"unset", [](const std::filesystem::path &) { testUnset(); }},
                                 {"samples", [](const std::filesystem::path &) { testSamples(); }},
                                 {"textures", [](const std::filesystem::path &) { testTextures(); }},
                                 {"render scale", [](const std::filesystem::path &) { testRenderScale(); }},
                                 {"supersampling", [](const std::filesystem::path &) { testSupersampling(); }},
                                 {"edge smoothing", [](const std::filesystem::path &) { testEdgeSmoothing(); }},
                                 {"dither", [](const std::filesystem::path &) { testDither(); }}});

} // namespace
