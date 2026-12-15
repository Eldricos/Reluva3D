// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: the game's own pointers, chosen and drawn.

#include "engines/phoenixvr/game/pointers.h"

#include "common/stream.h"
#include "tests/support/test.h"

#include <filesystem>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

image::Image solid(int w, int h, uint8_t red, uint8_t alpha = 255) {
    image::Image img{w, h, std::vector<uint8_t>(size_t(w) * h * 4)};
    for (int i = 0; i < w * h; ++i) {
        img.rgba[size_t(i) * 4] = red;
        img.rgba[size_t(i) * 4 + 3] = alpha;
    }
    return img;
}

void testChoose() {
    Pointers pointers;
    // Nothing loaded, nothing shown.
    CHECK(pointers.shown(false) == nullptr && pointers.shown(true) == nullptr);
    pointers.load(0, solid(4, 6, 10));
    pointers.load(1, solid(4, 6, 20));
    // The hot point is the middle until set.
    CHECK(pointers.pointer(0)->hotX == 2 && pointers.pointer(0)->hotY == 3);
    pointers.setHotPoint(1, 1, 2);
    CHECK(pointers.pointer(1)->hotX == 1 && pointers.pointer(1)->hotY == 2);
    // At first the idle pointer is 0, the test's 1.
    CHECK(pointers.shown(false) == pointers.pointer(0) && pointers.shown(true) == pointers.pointer(1));
    // A test's pointer not loaded falls back to the idle one...
    pointers.choose(Pointers::kOnTest, 3);
    CHECK(pointers.shown(true) == pointers.pointer(0));
    // ...and an idle one not loaded hides the pointer, as on the loading screen.
    pointers.choose(Pointers::kOnIdle, 10);
    CHECK(pointers.shown(false) == nullptr && pointers.shown(true) == nullptr);
    pointers.choose(Pointers::kOnTest, 1);
    CHECK(pointers.shown(true) == pointers.pointer(1));
    // Out of range is left alone.
    pointers.load(64, solid(1, 1, 0));
    CHECK(pointers.pointer(64) == nullptr && pointers.pointer(-1) == nullptr);
}

void testLoad(const std::filesystem::path &tmp) {
    Pointers pointers;
    CHECK(loadCursors(tmp, pointers));
    std::filesystem::create_directories(tmp / "DATA" / "Sprites");
    const char *names[] = {"cursor_none.tga", "CURSOR_ACTION.TGA", "cursor_take.tga", "cursor_look.tga",
                           "cursor_tool.tga"};
    for (int n = 0; n < 5; ++n)
        CHECK(writeFile(tmp / "DATA" / "Sprites" / names[n], image::encodeTga(solid(8, 8, uint8_t(n + 1)), true)));
    CHECK(!loadCursors(tmp, pointers));
    // Each in its place, with Load_Cursors' hot points.
    for (int n = 0; n < 5; ++n)
        CHECK(pointers.pointer(n) && pointers.pointer(n)->picture.rgba[0] == n + 1);
    CHECK(pointers.pointer(0)->hotX == 12 && pointers.pointer(0)->hotY == 19);
    CHECK(pointers.pointer(4)->hotX == 1 && pointers.pointer(4)->hotY == 7);
    CHECK(pointers.pointer(5) == nullptr);
}

void testDraw() {
    Pointer pointer{solid(2, 2, 200), 1, 1};
    Surface s;
    s.create(640, 480, PixelFormat::kRGBA32);
    // The hot point lands on (10, 10).
    drawPointer(s, pointer, 10, 10);
    CHECK(s.row(9)[9 * 4] == 200 && s.row(10)[10 * 4] == 200);
    CHECK(s.row(11)[11 * 4] == 0 && s.row(8)[8 * 4] == 0);
    // Twice the size on a window twice as large.
    s.create(1280, 960, PixelFormat::kRGBA32);
    drawPointer(s, pointer, 20, 20);
    CHECK(s.row(18)[18 * 4] == 200 && s.row(21)[21 * 4] == 200 && s.row(22)[22 * 4] == 0);
    // Half see-through, half blended.
    s.create(640, 480, PixelFormat::kRGBA32);
    drawPointer(s, Pointer{solid(1, 1, 200, 128), 0, 0}, 5, 5);
    CHECK(s.row(5)[5 * 4] > 90 && s.row(5)[5 * 4] < 110);
}

void testPlace() {
    Look look;
    look.step(false, 640, 480);
    // Following, the middle.
    auto place = pointerPlace(look, 640, 480);
    CHECK(place && place->first == 320 && place->second == 240);
    look.setDefaultMode(PointerMode::kStatic);
    look.moveMouse(100, 0);
    look.step(false, 640, 480);
    place = pointerPlace(look, 640, 480);
    CHECK(place && place->first == 480 && place->second == 240);
    // Windows' cursor: none of the game's.
    look.setDefaultMode(PointerMode::kSystem);
    look.step(false, 640, 480);
    CHECK(!pointerPlace(look, 640, 480));
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.pointers",
                                        {
                                            {"choose", [](const std::filesystem::path &) { testChoose(); }},
                                            {"load", [](const std::filesystem::path &tmp) { testLoad(tmp); }},
                                            {"draw", [](const std::filesystem::path &) { testDraw(); }},
                                            {"place", [](const std::filesystem::path &) { testPlace(); }},
                                        });
