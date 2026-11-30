// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A player's input as steps waiting on the screen (src/devtools/input_script.h).

#include "devtools/input_script.h"

#include "tests/support/test.h"

#include <vector>

using reluva::tools::InputScript;
namespace image = reluva::image;

namespace {

image::Image blank(int w, int h) {
    image::Image img;
    img.w = w;
    img.h = h;
    img.rgba.assign(size_t(w) * size_t(h) * 4, 0);
    for (size_t i = 3; i < img.rgba.size(); i += 4)
        img.rgba[i] = 255;
    return img;
}

void paint(image::Image &img, int x0, int y0, int w, int h, uint8_t r, uint8_t g, uint8_t b) {
    for (int y = y0; y < y0 + h; ++y)
        for (int x = x0; x < x0 + w; ++x) {
            uint8_t *p = img.pixel(x, y);
            p[0] = r, p[1] = g, p[2] = b;
        }
}

// A box whose OK button turns gold once it's up: the click waits for it.
void testUntilPixel() {
    InputScript s;
    CHECK(!s.parse("until pixel 10 10 156 150 90\nclick 10 10\n", nullptr));
    image::Image screen = blank(32, 32);
    CHECK(s.step(0, &screen).empty() && s.watching(0));
    CHECK(s.step(5000, &screen).empty());
    paint(screen, 8, 8, 4, 4, 156, 150, 90);
    const auto first = s.step(6000, &screen);
    // Moved there and pressed at once, let go a tenth of a second on.
    CHECK(first.size() == 2 && first[0].kind == InputScript::Action::Kind::kMove && first[0].x == 10 &&
          first[1].kind == InputScript::Action::Kind::kDown);
    CHECK(s.step(6050, &screen).empty());
    const auto up = s.step(6100, &screen);
    CHECK(up.size() == 1 && up[0].kind == InputScript::Action::Kind::kUp);
    CHECK(s.step(6200, &screen).empty() && s.done());
}

// A ship found where the screen has it, the click on it, offset.
void testFind() {
    image::Image ship = blank(6, 4);
    paint(ship, 0, 0, 6, 4, 200, 200, 210);
    paint(ship, 2, 1, 2, 2, 30, 60, 200);
    InputScript s;
    CHECK(!s.parse("find ship.png\nrclick @+2 @-1\n", [&](const std::string &name, image::Image &out) {
        CHECK(name == "ship.png");
        out = ship;
        return reluva::Error::success();
    }));
    image::Image screen = blank(64, 48);
    paint(screen, 41, 20, 6, 4, 200, 200, 210);
    paint(screen, 43, 21, 2, 2, 30, 60, 200);
    const auto out = s.step(0, &screen);
    // Its middle (44, 22), and the offset.
    CHECK(out.size() == 2 && out[0].x == 46 && out[0].y == 21 && out[1].button == 1);
    InputScript lone;
    CHECK(!lone.parse("find ship.png\nclick @\n", [&](const std::string &, image::Image &out) {
        out = ship;
        return reluva::Error::success();
    }));
    const auto at = lone.step(0, &screen);
    CHECK(at.size() == 2 && at[0].x == 44 && at[0].y == 22 && at[1].kind == InputScript::Action::Kind::kDown);
}

// Not shown in time: it stops there, naming the line.
void testTimeout() {
    InputScript s;
    CHECK(!s.parse("timeout 1000\n\nuntil pixel 0 0 255 255 255\nkey escape\n", nullptr));
    image::Image screen = blank(4, 4);
    s.step(0, &screen);
    CHECK(s.failure().empty());
    s.step(1500, &screen);
    CHECK(s.failure() == "line 3: not seen in 1000 ms");
    CHECK(s.parse("until pixel 0 0\n", nullptr).message == "line 1: isn't understood");
}

// The original's mission pointer moves only by how far the mouse goes in
// a frame: a long move comes in pieces, the click after the last.
void testRelative() {
    InputScript s;
    s.setMotionStep(150, 110, 50);
    CHECK(!s.parse("move 317 292\npointer relative\nclick 124 454\n", nullptr));
    std::vector<InputScript::Action> all;
    for (uint64_t ms = 0; ms <= 1000; ms += 10)
        for (const auto &a : s.step(ms, nullptr))
            all.push_back(a);
    // From (317, 292) to (124, 454): -193 and 162, in two pieces.
    CHECK(all.size() == 5 && !all[0].relative && all[1].relative && all[1].dx == -150 && all[1].dy == 110 &&
          all[2].dx == -43 && all[2].dy == 52 && all[2].x == 124 && all[2].y == 454);
    CHECK(all[3].kind == InputScript::Action::Kind::kDown && all[4].kind == InputScript::Action::Kind::kUp);
    CHECK(s.done());
}

// A box that comes at no set time is closed whenever it shows, the
// pointer put back where the steps had it.
void testWhenever() {
    InputScript s;
    CHECK(!s.parse("move 5 5\nwhenever pixel 10 10 156 150 90 8 click 12 12\nwait 10000\n", nullptr));
    image::Image screen = blank(32, 32);
    std::vector<InputScript::Action> all;
    auto run = [&](uint64_t from, uint64_t to) {
        for (uint64_t ms = from; ms < to; ms += 10)
            for (const auto &a : s.step(ms, &screen))
                all.push_back(a);
    };
    run(0, 500);
    CHECK(all.size() == 1 && s.watching(1000) && !s.watching(500));
    paint(screen, 10, 10, 1, 1, 156, 150, 90);
    run(500, 800);
    CHECK(all.size() == 5 && all[1].x == 12 && all[2].kind == InputScript::Action::Kind::kDown &&
          all[3].kind == InputScript::Action::Kind::kUp && all[4].x == 5 && all[4].y == 5);
    // Still showing: not again within the second.
    run(800, 1400);
    CHECK(all.size() == 5);
}

} // namespace

static const reluva::test::Suite kSuite("devtools.unit.input_script",
                                        {
                                            {"until pixel", [](const std::filesystem::path &) { testUntilPixel(); }},
                                            {"find", [](const std::filesystem::path &) { testFind(); }},
                                            {"timeout", [](const std::filesystem::path &) { testTimeout(); }},
                                            {"relative", [](const std::filesystem::path &) { testRelative(); }},
                                            {"whenever", [](const std::filesystem::path &) { testWhenever(); }},
                                        });
