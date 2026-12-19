// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: drawing a panorama as game.exe's software drawer.

#include "engines/phoenixvr/formats/vr.h"
#include "engines/phoenixvr/render/panorama.h"

#include "tests/support/test.h"

#include <cstdlib>
#include <cmath>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

constexpr float kPi = 3.14159265f;

// A strip whose 24 tiles are each one colour, red holding the tile's number times `scale`.
image::Image numberedStrip(int scale = 1) {
    image::Image strip{kPanoramaWidth, kPanoramaHeight,
                       std::vector<uint8_t>(size_t(kPanoramaWidth) * kPanoramaHeight * 4)};
    for (int y = 0; y < strip.h; ++y)
        for (int x = 0; x < strip.w; ++x) {
            uint8_t *p = strip.pixel(x, y);
            p[0] = uint8_t(y / 256 * scale);
            p[3] = 255;
        }
    return strip;
}

int tileAt(const Surface &s, int x, int y) {
    return s.row(y)[x * 4];
}

void testFaces() {
    const image::Image strip = numberedStrip();
    Surface s;
    s.create(64, 48, PixelFormat::kRGBA32);

    // Level, facing the first face: its tiles top left, top right, bottom
    // right and bottom left round the middle.
    drawPanorama(strip, ViewAngles{}, s);
    CHECK(tileAt(s, 16, 12) == 0 && tileAt(s, 48, 12) == 1 && tileAt(s, 48, 36) == 2 && tileAt(s, 16, 36) == 3);

    // A quarter turn right is the second face, x = +255 (tiles 4-7).
    ViewAngles view;
    view.yaw = kPi / 2;
    drawPanorama(strip, view, s);
    CHECK(tileAt(s, 32, 24) >= 4 && tileAt(s, 32, 24) <= 7);

    // Pitch π is straight up, the fifth face (16-19); 0 straight down, the sixth (20-23).
    view = {};
    view.pitch = kPi - 0.01f;
    drawPanorama(strip, view, s);
    CHECK(tileAt(s, 32, 24) >= 16 && tileAt(s, 32, 24) <= 19);
    view.pitch = 0.01f;
    drawPanorama(strip, view, s);
    CHECK(tileAt(s, 32, 24) >= 20 && tileAt(s, 32, 24) <= 23);

    // The zoom is the angle across: at 90° the first face reaches the
    // window's sides, at 100° the third face (8-11) shows at the left.
    view = {};
    view.fov = kPi / 2 - 0.01f;
    drawPanorama(strip, view, s);
    CHECK(tileAt(s, 0, 24) == 0 || tileAt(s, 0, 24) == 3);
    view.fov = 100 * kPi / 180;
    drawPanorama(strip, view, s);
    CHECK(tileAt(s, 0, 24) >= 8 && tileAt(s, 0, 24) <= 11);

    // A strip of another size draws nothing.
    s.pixels.assign(s.pixels.size(), 7);
    drawPanorama(image::Image{8, 8, std::vector<uint8_t>(256)}, ViewAngles{}, s);
    CHECK(s.pixels[0] == 7);
}

void testFilter() {
    Surface s;
    s.create(64, 48, PixelFormat::kRGBA32);
    // One colour all over stays that colour.
    image::Image plain{kPanoramaWidth, kPanoramaHeight,
                       std::vector<uint8_t>(size_t(kPanoramaWidth) * kPanoramaHeight * 4)};
    for (size_t i = 0; i < plain.rgba.size(); i += 4) {
        plain.rgba[i] = 100;
        plain.rgba[i + 1] = 50;
        plain.rgba[i + 2] = 200;
        plain.rgba[i + 3] = 255;
    }
    drawPanorama(plain, ViewAngles{}, s, true, ColourDepth::kTrue);
    CHECK(s.row(10)[40] == 100 && s.row(10)[41] == 50 && s.row(10)[42] == 200);
    // The last row takes black from past the big picture: a quarter of a side's middles, half of corners.
    CHECK(std::abs(s.row(47)[80] - 75) <= 1 && std::abs(s.row(47)[84] - 50) <= 1);
    // So does a 5-6-5 colour summed as 5-6-5: 12, 12 and 25 of 31, 63 and 31.
    for (size_t i = 0; i < plain.rgba.size(); i += 4)
        store565(&plain.rgba[i], uint16_t((12 << 11) | (12 << 5) | 25));
    drawPanorama(plain, ViewAngles{}, s, true);
    CHECK(load565(s.row(10) + 40) == ((12 << 11) | (12 << 5) | 25));
    // Where two tiles meet, a pixel takes from both: neither tile's 0 or 40.
    drawPanorama(numberedStrip(40), ViewAngles{}, s, true);
    bool between = false;
    for (int x = 0; x < s.w; ++x)
        between |= tileAt(s, x, 12) % 40 != 0;
    CHECK(between);
    drawPanorama(numberedStrip(40), ViewAngles{}, s, false);
    between = false;
    for (int x = 0; x < s.w; ++x)
        between |= tileAt(s, x, 12) % 40 != 0;
    CHECK(!between);
}

void testDirection() {
    ViewAngles view;
    view.yaw = 1.0f;
    view.pitch = 2.0f;
    float yaw = 0;
    float pitch = 0;
    // The middle of the view is where it looks.
    viewDirection(view, 640, 480, 320, 240, yaw, pitch);
    CHECK(std::abs(yaw - 1.0f) < 1e-4f && std::abs(pitch - 2.0f) < 1e-4f);
    // Right of the middle turns right; above it looks up.
    viewDirection(view, 640, 480, 500, 240, yaw, pitch);
    CHECK(yaw > 1.0f);
    viewDirection(view, 640, 480, 320, 100, yaw, pitch);
    CHECK(pitch > 2.0f);
    // A yaw just left of 0 comes back near 2π.
    view = {};
    viewDirection(view, 640, 480, 300, 240, yaw, pitch);
    CHECK(yaw > 6.0f && yaw < 2 * kPi);

    // screenPoint takes a direction back to where it's seen, and refuses one behind.
    view.yaw = 0.5f;
    view.pitch = 1.2f;
    float x = 0;
    float y = 0;
    viewDirection(view, 640, 480, 123, 345, yaw, pitch);
    CHECK(screenPoint(view, 640, 480, yaw, pitch, x, y));
    CHECK(std::abs(x - 123) < 0.01f && std::abs(y - 345) < 0.01f);
    CHECK(!screenPoint(view, 640, 480, view.yaw + kPi, kPi - view.pitch, x, y));
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.panorama",
                                        {
                                            {"faces", [](const std::filesystem::path &) { testFaces(); }},
                                            {"filter", [](const std::filesystem::path &) { testFilter(); }},
                                            {"direction", [](const std::filesystem::path &) { testDirection(); }},
                                        });
