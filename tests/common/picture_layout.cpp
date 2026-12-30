// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Where a game's picture goes in the window (docs/common/graphics/presentation.md):
// each fit, whole multiples, the shape a tube gave, overscan and zoom, and
// the window's points mapped back to the picture's.

#include "common/picture_layout.h"
#include "tests/support/test.h"

#include <filesystem>

using namespace reluva;

namespace {

bool near(float a, float b) {
    return a - b < 0.01f && b - a < 0.01f;
}

bool at(const PictureLayout &l, float x, float y, float px, float py) {
    float gx = 0;
    float gy = 0;
    l.toPicture(x, y, gx, gy);
    float wx = 0;
    float wy = 0;
    l.toWindow(px, py, wx, wy);
    return near(gx, px) && near(gy, py) && near(wx, x) && near(wy, y);
}

void testLetterbox() {
    const DisplayOptions d;
    // A whole multiple of the window: all of it, all of the picture.
    PictureLayout l = layoutPicture(320, 200, 1280, 800, d);
    CHECK(l.source == (PictureRect{0, 0, 320, 200}) && l.dest == (PictureRect{0, 0, 1280, 800}));
    // 5.4 times, centred on whole pixels.
    l = layoutPicture(320, 200, 1920, 1080, d);
    CHECK(l.dest == (PictureRect{96, 0, 1728, 1080}) && near(l.scaleX(), 5.4f) && near(l.scaleY(), 5.4f));
    CHECK(at(l, 96, 0, 0, 0) && at(l, 96 + 864, 540, 160, 100) && at(l, 1824, 1080, 320, 200));
    // Beyond the picture's edges isn't brought in.
    CHECK(at(l, 0, 0, -96 / 5.4f, 0));
    // Nothing to draw.
    CHECK(layoutPicture(0, 200, 1280, 800, d).empty() && layoutPicture(320, 200, 0, 800, d).empty());
    CHECK(layoutPicture(320, 200, 0, 0, d).scaleX() == 1);
}

void testFillAndStretch() {
    DisplayOptions d;
    d.fit = DisplayOptions::Fit::kFill;
    // Five times, 1600 across in 1000: 60 of the picture's pixels cut off each side.
    PictureLayout l = layoutPicture(320, 200, 1000, 1000, d);
    CHECK(l.dest == (PictureRect{0, 0, 1000, 1000}) && l.source == (PictureRect{60, 0, 200, 200}));
    CHECK(at(l, 0, 0, 60, 0) && at(l, 500, 500, 160, 100));
    d.fit = DisplayOptions::Fit::kStretch;
    l = layoutPicture(320, 200, 1000, 1000, d);
    CHECK(l.source == (PictureRect{0, 0, 320, 200}) && l.dest == (PictureRect{0, 0, 1000, 1000}));
    CHECK(near(l.scaleX(), 3.125f) && near(l.scaleY(), 5) && at(l, 500, 500, 160, 100));
}

void testShape() {
    using Aspect = DisplayOptions::Aspect;
    CHECK(tubeMode(320, 200) && tubeMode(640, 350) && tubeMode(720, 400) && tubeMode(360, 480));
    CHECK(!tubeMode(640, 480) && !tubeMode(320, 240) && !tubeMode(1024, 768));
    CHECK(near(pictureAspect(320, 200, Aspect::kSquare), 1.6f) &&
          near(pictureAspect(320, 200, Aspect::kAuto), 4 / 3.0f));
    CHECK(near(pictureAspect(800, 600, Aspect::kAuto), 4 / 3.0f) &&
          near(pictureAspect(1280, 720, Aspect::kAuto), 16 / 9.0f));
    CHECK(near(pictureAspect(1280, 720, Aspect::k4x3), 4 / 3.0f));
    // What the game says wins with auto alone.
    CHECK(near(pictureAspect(640, 480, Aspect::kAuto, 16 / 9.0f), 16 / 9.0f));
    CHECK(near(pictureAspect(640, 480, Aspect::kSquare, 16 / 9.0f), 4 / 3.0f));

    DisplayOptions d;
    d.aspect = Aspect::kAuto;
    // 320x200 as a tube showed it: 1440 across at 1080 down.
    PictureLayout l = layoutPicture(320, 200, 1920, 1080, d);
    CHECK(l.dest == (PictureRect{240, 0, 1440, 1080}) && near(l.scaleX(), 4.5f) && near(l.scaleY(), 5.4f));
    CHECK(at(l, 240 + 720, 540, 160, 100));
    // A pixel's edge maps to it exactly, though the scale (2.4) has no exact float.
    l = layoutPicture(320, 200, 640, 480, d);
    float px = 0;
    float py = 0;
    l.toPicture(320, 240, px, py);
    CHECK(px == 160 && py == 100);
    l = layoutPicture(640, 480, 1920, 1080, d, 16 / 9.0f);
    CHECK(l.dest == (PictureRect{0, 0, 1920, 1080}));
}

void testWhole() {
    DisplayOptions d;
    d.integerScaling = DisplayOptions::Whole::kBoth;
    PictureLayout l = layoutPicture(320, 200, 1920, 1080, d);
    CHECK(l.dest == (PictureRect{160, 40, 1600, 1000}) && l.scaleX() == 5 && l.scaleY() == 5);
    // Over fit.
    d.fit = DisplayOptions::Fit::kFill;
    CHECK(layoutPicture(320, 200, 1920, 1080, d).dest == l.dest);
    // At a tube's shape, the nearest whole multiple across: 4 for 4.17.
    d.aspect = DisplayOptions::Aspect::kAuto;
    l = layoutPicture(320, 200, 1920, 1080, d);
    CHECK(l.dest == (PictureRect{320, 40, 1280, 1000}) && l.scaleX() == 4 && l.scaleY() == 5);
    // Down only: across as the shape says, to the whole pixel.
    d.integerScaling = DisplayOptions::Whole::kVertical;
    l = layoutPicture(320, 200, 1920, 1080, d);
    CHECK(l.dest == (PictureRect{293, 40, 1333, 1000}) && l.scaleY() == 5);
    // A window smaller than the picture: fitted as with any size.
    d.integerScaling = DisplayOptions::Whole::kBoth;
    d.aspect = DisplayOptions::Aspect::kSquare;
    d.fit = DisplayOptions::Fit::kLetterbox;
    l = layoutPicture(320, 200, 300, 200, d);
    CHECK(l.dest == (PictureRect{0, 6, 300, 188}));
}

void testOverscanAndZoom() {
    DisplayOptions d;
    d.overscan = 5;
    // 16 and 10 of the picture's pixels off each edge, the rest five times.
    PictureLayout l = layoutPicture(320, 200, 1440, 900, d);
    CHECK(l.source == (PictureRect{16, 10, 288, 180}) && l.dest == (PictureRect{0, 0, 1440, 900}));
    CHECK(at(l, 0, 0, 16, 10) && at(l, 720, 450, 160, 100));
    d.overscan = 40; // at most ten
    CHECK(layoutPicture(320, 200, 1280, 800, d).source == (PictureRect{32, 20, 256, 160}));
    d.overscan = 0;
    d.zoom = 200;
    // Twice the fitted size about the centre: the middle half each way.
    l = layoutPicture(320, 200, 1280, 800, d);
    CHECK(l.source == (PictureRect{80, 50, 160, 100}) && l.dest == (PictureRect{0, 0, 1280, 800}));
    CHECK(at(l, 640, 400, 160, 100) && l.scaleX() == 8);
    d.zoom = 50; // at least 100
    CHECK(layoutPicture(320, 200, 1280, 800, d).source == (PictureRect{0, 0, 320, 200}));
}

void testWindowSize() {
    DisplayOptions d;
    int w = 0;
    int h = 0;
    scaledWindowSize(320, 200, 2, d, 0, w, h);
    CHECK(w == 640 && h == 400);
    d.aspect = DisplayOptions::Aspect::kAuto;
    scaledWindowSize(320, 200, 2, d, 0, w, h);
    CHECK(w == 640 && h == 480);
    // Pixels wider than tall: 160x200 at 4:3.
    scaledWindowSize(160, 200, 2, d, 0, w, h);
    CHECK(w == 533 && h == 400);
    d.integerScaling = DisplayOptions::Whole::kBoth;
    scaledWindowSize(160, 200, 2, d, 0, w, h);
    CHECK(w == 480 && h == 400);
    d.overscan = 5;
    d.aspect = DisplayOptions::Aspect::kSquare;
    scaledWindowSize(320, 200, 3, d, 0, w, h);
    CHECK(w == 864 && h == 540);
    scaledWindowSize(320, 200, 0, d, 0, w, h);
    CHECK(w == 0 && h == 0);
}

} // namespace

static const test::Suite kSuite("common.unit.picture_layout",
                                {{"letterbox", [](const std::filesystem::path &) { testLetterbox(); }},
                                 {"fill and stretch", [](const std::filesystem::path &) { testFillAndStretch(); }},
                                 {"shape", [](const std::filesystem::path &) { testShape(); }},
                                 {"whole", [](const std::filesystem::path &) { testWhole(); }},
                                 {"overscan and zoom", [](const std::filesystem::path &) { testOverscanAndZoom(); }},
                                 {"window size", [](const std::filesystem::path &) { testWindowSize(); }}});
