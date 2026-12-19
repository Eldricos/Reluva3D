// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: the scripts' sprites, loaded by name, shown in
// the warp and on the screen, their frames played, drawn and pointed at.

#include "engines/phoenixvr/game/sprites.h"
#include "engines/phoenixvr/render/panorama.h"

#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

image::Image solid(int w, int h, uint8_t r, uint8_t g, uint8_t b) {
    image::Image img{w, h, std::vector<uint8_t>(size_t(w) * h * 4)};
    for (size_t i = 0; i < img.rgba.size(); i += 4) {
        img.rgba[i] = r;
        img.rgba[i + 1] = g;
        img.rgba[i + 2] = b;
        img.rgba[i + 3] = 255;
    }
    return img;
}

void testLoad() {
    Sprites s;
    CHECK(!s.add("Torch", solid(4, 6, 1, 0, 0), 0, std::nullopt));
    CHECK(!s.add("TORCH", solid(4, 6, 2, 0, 0), 2, std::nullopt));
    const Sprite *t = s.find("torch");
    CHECK(t && t->name == "TORCH" && t->frames.size() == 3 && t->frames[1].w == 0);
    CHECK(t && t->hotX == 2 && t->hotY == 3);
    CHECK(!s.add("torch", solid(8, 8, 3, 0, 0), std::nullopt, std::pair(1, 1)));
    t = s.find("torch");
    CHECK(t && t->frames.size() == 1 && t->hotX == 1 && t->hotY == 1);
    CHECK(s.add("", solid(1, 1, 0, 0, 0), std::nullopt, std::nullopt));
    CHECK(s.add(std::string(64, 'a'), solid(1, 1, 0, 0, 0), std::nullopt, std::nullopt));
    CHECK(s.number("SEAL1") == 0 && s.number("SEAL2") == 1 && s.number("SEAL1") == 0);
    CHECK(s.numbered(1) == "SEAL2" && s.numbered(-1).empty() && s.numbered(2).empty());
    Shown at;
    CHECK(s.show(true, 4, "torch", at));
    s.close("Torch");
    CHECK(!s.find("torch") && s.slot(true, 4)->sprite == -1);
}

void testShow() {
    Sprites s;
    CHECK(!s.add("a", solid(2, 2, 255, 0, 0), std::nullopt, std::nullopt));
    Shown at;
    at.x = 1.5f;
    CHECK(s.show(true, 0, "A", at) && s.slot(true, 0)->sprite == 0 && s.slot(true, 0)->x == 1.5f);
    CHECK(!s.show(true, 1, "b", at) && s.slot(true, 1)->sprite == -1);
    CHECK(!s.show(false, Sprites::kSlots, "a", at) && !s.slot(false, Sprites::kSlots));
    CHECK(s.show(false, 2, "a", at) && s.show(false, 2, "", at) && s.slot(false, 2)->sprite == -1);
    CHECK(s.show(false, 2, "a", at));
    s.hideWarp();
    CHECK(s.slot(true, 0)->sprite == -1 && s.slot(false, 2)->sprite == 0);
}

void testFrames() {
    Sprites s;
    for (int f = 0; f < 3; f++)
        CHECK(!s.add("t", solid(2, 2, uint8_t(f), 0, 0), f, std::nullopt));
    Shown at;
    at.first = 0;
    at.last = 2;
    at.loop = 1;
    at.rate = 10;
    s.show(false, 0, "t", at);
    const Shown *shown = s.slot(false, 0);
    s.step(0.1f);
    CHECK(s.picture(*shown) && s.picture(*shown)->rgba[0] == 1);
    s.step(0.1f);
    CHECK(s.picture(*shown) && s.picture(*shown)->rgba[0] == 2);
    s.step(0.1f); // past the last: back to the loop's
    CHECK(s.picture(*shown) && s.picture(*shown)->rgba[0] == 1);
    at.loop = -1;
    s.show(false, 1, "t", at);
    s.step(1.0f);
    CHECK(s.picture(*s.slot(false, 1))->rgba[0] == 0);
}

void testDraw() {
    Sprites s;
    CHECK(!s.add("red", solid(4, 4, 255, 0, 0), std::nullopt, std::nullopt));
    CHECK(!s.add("green", solid(4, 4, 0, 255, 0), std::nullopt, std::nullopt));
    Shown at;
    at.x = 100;
    at.y = 50;
    s.show(false, 1, "red", at);
    s.show(false, 0, "green", at); // the first slot on top
    at.x = 0;
    at.y = 1.5707964f; // where the view looks
    s.show(true, 0, "red", at);
    Surface out;
    out.create(640, 480, PixelFormat::kRGBA32);
    const ViewAngles view;
    s.draw(out, view);
    const uint8_t *screen = out.row(50) + 100 * 4;
    CHECK(screen[0] == 0 && screen[1] == 255);
    const uint8_t *warp = out.row(240) + 320 * 4;
    CHECK(warp[0] == 255 && warp[1] == 0);

    const std::vector<bool> under = s.under(view, 640, 480, 0, 1.5707964f);
    CHECK(under.size() == size_t(Sprites::kSlots) && under[0] && !under[1]);
    CHECK(!s.under(view, 640, 480, 1.0f, 1.5707964f)[0]);

    // A column past the right edge and a row past the bottom count, as the game's test has it (0x44bc7c).
    float sx = 0;
    float sy = 0;
    CHECK(screenPoint(view, 640, 480, 0, 1.5707964f, sx, sy));
    const auto underAt = [&](float x, float y) {
        float yaw = 0;
        float pitch = 0;
        viewDirection(view, 640, 480, x, y, yaw, pitch);
        return bool(s.under(view, 640, 480, yaw, pitch)[0]);
    };
    const float left = std::floor(sx) - 2;
    const float top = std::floor(sy) - 2;
    CHECK(underAt(left + 4.5f, top + 4.5f));
    CHECK(!underAt(left + 5.5f, top + 1.5f));
    CHECK(!underAt(left + 1.5f, top + 5.5f));
    CHECK(underAt(left + 0.5f, top + 0.5f) && !underAt(left - 0.5f, top + 1.5f));
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.sprites",
                                        {
                                            {"load", [](const std::filesystem::path &) { testLoad(); }},
                                            {"show", [](const std::filesystem::path &) { testShow(); }},
                                            {"frames", [](const std::filesystem::path &) { testFrames(); }},
                                            {"draw", [](const std::filesystem::path &) { testDraw(); }},
                                        });
