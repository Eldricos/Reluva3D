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
    pointers.setColour(ColourDepth::kTrue);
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
    // In 16-bit colour each pixel is one of 5-6-5's, red's 3 of 8 to a step dithered to 0 and 8.
    pointers.setColour(ColourDepth::kHigh);
    CHECK(!loadCursors(tmp, pointers));
    bool both[2] = {};
    for (size_t i = 0; i < pointers.pointer(2)->picture.rgba.size(); i += 4) {
        const uint8_t red = pointers.pointer(2)->picture.rgba[i];
        CHECK(red == 0 || red == 8);
        both[red / 8] = true;
    }
    CHECK(both[0] && both[1]);
    pointers.setColour(ColourDepth::kTrue);
    CHECK(!loadCursors(tmp, pointers));
    CHECK(pointers.pointer(5) == nullptr);
}

void testLevel(const std::filesystem::path &tmp) {
    Pointers pointers;
    // Cursor_Load: the level's own, a number from 0 to 63.
    CHECK(writeFile(tmp / "Cursor_Precise0.tga", image::encodeTga(solid(6, 4, 9), true)));
    CHECK(!loadCursor(tmp, 5, "cursor_precise0.tga", std::pair{3, 3}, pointers));
    CHECK(pointers.pointer(5) && pointers.pointer(5)->hotX == 3 && pointers.pointer(5)->hotY == 3);
    CHECK(!loadCursor(tmp, 6, "cursor_precise0.tga", std::nullopt, pointers));
    CHECK(pointers.pointer(6)->hotX == 3 && pointers.pointer(6)->hotY == 2);
    CHECK(loadCursor(tmp, 64, "cursor_precise0.tga", std::nullopt, pointers));
    CHECK(loadCursor(tmp, 7, "missing.tga", std::nullopt, pointers));
    pointers.close(6);
    CHECK(pointers.pointer(6) == nullptr && pointers.pointer(5) != nullptr);

    // Cursor_Item: the test's pointer if the item's not had, the idle one if
    // it's in the state asked (2 is its 3), the pipe if in another.
    pointers.load(0, solid(1, 1, 1));
    pointers.load(2, solid(1, 1, 2));
    pointers.load(4, solid(1, 1, 4));
    pointers.chooseByItem(std::nullopt, 0, 2);
    CHECK(pointers.shown(true) == pointers.pointer(2));
    pointers.chooseByItem(3, 2, 4);
    CHECK(pointers.shown(false) == pointers.pointer(4) && pointers.shown(true) == pointers.pointer(2));
    pointers.chooseByItem(1, 2, 4);
    CHECK(pointers.shown(true) == pointers.pointer(0));
    pointers.chooseByItem(std::nullopt, 4, 2);
    CHECK(pointers.shown(true) == pointers.pointer(0));

    // SH_Sprite_Cursor carries a sprite, and drops it.
    pointers.carry(solid(2, 2, 7), 20, -50);
    CHECK(pointers.carried() && pointers.carried()->dx == 20 && pointers.carried()->dy == -50);
    pointers.drop();
    CHECK(pointers.carried() == nullptr);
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
    // Half see-through, each part cut by >> 8 as the game's are: over its
    // own colour a little darker.
    s.create(640, 480, PixelFormat::kRGBA32);
    drawPointer(s, Pointer{solid(1, 1, 200, 128), 0, 0}, 5, 5, ColourDepth::kTrue);
    CHECK(s.row(5)[5 * 4] == 100);
    s.row(6)[6 * 4] = 200;
    drawPointer(s, Pointer{solid(1, 1, 200, 128), 0, 0}, 6, 6, ColourDepth::kTrue);
    CHECK(s.row(6)[6 * 4] == 199);
    // In 16-bit colour the same on 5-6-5's channels: red's 25 over nothing is 12.
    drawPointer(s, Pointer{solid(1, 1, 200, 128), 0, 0}, 7, 7);
    CHECK(load565(s.row(7) + 7 * 4) >> 11 == 12);
    // A carried sprite's middle at the pointer and its offset; the offset
    // isn't sized with the window.
    s.create(1280, 960, PixelFormat::kRGBA32);
    drawCarried(s, Carried{solid(2, 2, 150), 20, -10}, 100, 100);
    CHECK(s.row(88)[118 * 4] == 150 && s.row(91)[121 * 4] == 150 && s.row(92)[122 * 4] == 0);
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
                                            {"level", [](const std::filesystem::path &tmp) { testLevel(tmp); }},
                                            {"draw", [](const std::filesystem::path &) { testDraw(); }},
                                            {"place", [](const std::filesystem::path &) { testPlace(); }},
                                        });
