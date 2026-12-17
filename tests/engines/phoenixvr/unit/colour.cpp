// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: the game's 16-bit colour, its TGAs' dither and
// its blend.

#include "engines/phoenixvr/render/colour.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

image::Image flat(int w, int h, uint8_t grey, uint8_t alpha) {
    image::Image img{w, h, {}};
    for (int i = 0; i < w * h; i++)
        img.rgba.insert(img.rgba.end(), {grey, grey, grey, alpha});
    return img;
}

void test565() {
    uint8_t rgb[3] = {};
    store565(rgb, 0xffff);
    CHECK(rgb[0] == 255 && rgb[1] == 255 && rgb[2] == 255);
    store565(rgb, uint16_t((17 << 11) | (33 << 5) | 1));
    CHECK(rgb[0] == 140 && rgb[1] == 134 && rgb[2] == 8);
    CHECK(load565(rgb) == ((17 << 11) | (33 << 5) | 1));
}

// A pixel the dither passes over is rounded to its nearest level, half up:
// 132 is 16.5 of red's and blue's steps, so 17, and 33 of green's.
void testRounded() {
    image::Image img = flat(1, 1, 132, 77);
    reduceTga(img);
    CHECK(img.rgba[0] == 140 && img.rgba[1] == 134 && img.rgba[2] == 140);
    CHECK(img.rgba[3] == 77);
    img = flat(1, 1, 255, 255);
    reduceTga(img);
    CHECK(img.rgba[0] == 255 && img.rgba[1] == 255 && img.rgba[2] == 255);
}

// Over a flat grey between two of red's levels the dither uses both and
// nothing else.
void testDither() {
    image::Image img = flat(16, 16, 130, 255);
    reduceTga(img);
    int high = 0;
    for (size_t i = 0; i < img.rgba.size(); i += 4) {
        const int red = img.rgba[i] >> 3;
        CHECK(red == 16 || red == 17);
        high += red == 17;
    }
    CHECK(high > 0 && high < 128);
}

// Each 5-6-5 channel cut down on its own: white at 128 over black is 15,
// 31 and 15 of 31, 63 and 31.
void testBlend() {
    uint8_t screen[3] = {0, 0, 0};
    const uint8_t white[3] = {255, 255, 255};
    blendPixel(screen, white, 128, ColourDepth::kHigh);
    CHECK(load565(screen) == ((15 << 11) | (31 << 5) | 15));
    uint8_t screen24[3] = {0, 0, 0};
    blendPixel(screen24, white, 128, ColourDepth::kTrue);
    CHECK(screen24[0] == 127 && screen24[1] == 127 && screen24[2] == 127);
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.colour",
                                        {
                                            {"5-6-5", [](const std::filesystem::path &) { test565(); }},
                                            {"rounded", [](const std::filesystem::path &) { testRounded(); }},
                                            {"dither", [](const std::filesystem::path &) { testDither(); }},
                                            {"blend", [](const std::filesystem::path &) { testBlend(); }},
                                        });
