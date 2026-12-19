// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: the messages, written in the game's font into
// its frame, wrapped by words, shown for a time and drawn in the bottom
// right.

#include "engines/phoenixvr/game/messages.h"

#include "tests/support/test.h"

#include <utility>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

image::Image solid(int w, int h, uint8_t grey, uint8_t alpha) {
    image::Image img{w, h, std::vector<uint8_t>(size_t(w) * h * 4)};
    for (size_t i = 0; i < img.rgba.size(); i += 4) {
        img.rgba[i] = img.rgba[i + 1] = img.rgba[i + 2] = grey;
        img.rgba[i + 3] = alpha;
    }
    return img;
}

// A font of 2 x 2 cells, two across: '!' to '$', each cell's top left
// pixel inked (127 in its grey and its alpha), the rest blank.
Font tiny() {
    Font f;
    f.cellWidth = 2;
    f.cellHeight = 2;
    f.last = 36;
    f.picture = solid(4, 4, 0, 0);
    for (int cell = 0; cell < 4; cell++) {
        uint8_t *p = f.picture.pixel(cell % 2 * 2, cell / 2 * 2);
        p[0] = p[1] = p[2] = p[3] = 127;
    }
    return f;
}

// Whether a character's ink is at (x, y): its alpha the font's.
bool inked(const image::Image &img, int x, int y) {
    return img.pixel(x, y)[3] == 127;
}

void testWrap() {
    const Font f = tiny();
    // 12 wide, 2 in from each side: 8 for the text, four characters a line.
    image::Image page = solid(12, 8, 0, 255);
    drawText(page, f, "!! !!! !", 0xffffff, 2, 2);
    CHECK(inked(page, 2, 2) && inked(page, 4, 2) && !inked(page, 6, 2));
    CHECK(inked(page, 2, 4) && inked(page, 4, 4) && inked(page, 6, 4) && !inked(page, 8, 4)); // "!!!" didn't fit
    CHECK(inked(page, 2, 6));
    // A word that ends at the margin fits.
    image::Image second = solid(12, 8, 0, 255);
    drawText(second, f, "!! !", 0xffffff, 2, 2);
    CHECK(inked(second, 8, 2) && !inked(second, 2, 4));
    // '\n' starts a line; a character without a cell takes no room; lines past the bottom are left out.
    image::Image third = solid(16, 6, 0, 255); // the last word measured to the end, "\n"s and all
    drawText(third, f, "!\x7f!\n!\n!", 0xffffff, 0, 0);
    CHECK(inked(third, 0, 0) && inked(third, 2, 0) && inked(third, 0, 2) && inked(third, 0, 4));
    image::Image fourth = solid(12, 4, 0, 255);
    drawText(fourth, f, "!\n!\n!", 0xffffff, 0, 0);
    CHECK(inked(fourth, 0, 0) && inked(fourth, 0, 2));
    // A word longer than a line starts a line at each letter until the rest of it fits.
    image::Image fifth = solid(4, 8, 0, 255);
    drawText(fifth, f, "!!!", 0xffffff, 0, 0);
    CHECK(!inked(fifth, 0, 0) && inked(fifth, 0, 2) && inked(fifth, 0, 4) && inked(fifth, 2, 4));
    // Each character's own cell: '"' is the second.
    image::Image sixth = solid(4, 2, 0, 255);
    drawText(sixth, f, "\"", 0xffffff, 0, 0);
    CHECK(inked(sixth, 0, 0) && !inked(sixth, 1, 0));
}

void testInk() {
    const Font f = tiny();
    // The colour added to the picture's, weighed by its alpha.
    image::Image page = solid(2, 2, 100, 128);
    drawText(page, f, "!", 0x204060, 0, 0);
    const uint8_t *p = page.pixel(0, 0);
    CHECK(p[0] == 50 + 0x20 && p[1] == 50 + 0x40 && p[2] == 50 + 0x60 && p[3] == 127);
    CHECK(page.pixel(1, 0)[0] == 100 && page.pixel(1, 0)[3] == 128);
    image::Image bright = solid(2, 2, 200, 255);
    drawText(bright, f, "!", 0xffffff, 0, 0);
    CHECK(bright.pixel(0, 0)[0] == 255);
    CHECK(messageColour(0) == 0xffffff && messageColour(1) == 0 && messageColour(3) == 0x00ff00);
    CHECK(messageColour(4) == 0xff0000 && messageColour(9) == 0x00ff00 && messageColour(-1) == 0x00ff00);
}

void testShown() {
    Messages m;
    m.set(tiny(), solid(327, 122, 40, 255));
    CHECK(m.text().empty());
    m.show("!", 2);
    CHECK(m.shown() && m.shown()->w == 327 && inked(*m.shown(), 24, 42) && m.text() == "!");
    m.step(1.5f);
    CHECK(m.shown());
    m.step(0.6f);
    CHECK(!m.shown() && m.text().empty());
    m.show("!", 0);
    m.step(100);
    CHECK(m.shown());
    m.show("", 5);
    CHECK(!m.shown());
    // Hidden by a panel, its time still counts for the items' messages.
    m.show("!", 2);
    m.step(1);
    m.hide();
    CHECK(!m.shown() && m.text().empty());
    m.replace("$");
    m.step(0.9f);
    CHECK(m.shown() && m.text() == "$");
    m.step(0.2f);
    CHECK(!m.shown());
    // With no time going, one stays until another takes its place.
    m.replace("$");
    m.step(100);
    CHECK(m.shown() && m.text() == "$");
    m.show("!", 0);
    m.replace("$");
    m.step(100);
    CHECK(m.shown() && m.text() == "$");
    // In the bottom right of a window twice the size.
    m.show("$", 5);
    Surface out;
    out.create(1280, 960, PixelFormat::kRGBA32);
    m.draw(out);
    const auto at = [&](int x, int y) { return out.pixels[(size_t(y) * size_t(out.w) + size_t(x)) * 4]; };
    // Shown reduced as the game reads it back (reduceAsWritten): 40's red is 5-6-5's 41.
    CHECK(at(625, 714) == 0 && at(626, 714) == 41 && at(1279, 957) == 41 && at(1279, 958) == 0);
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.messages",
                                        {
                                            {"wrap", [](const std::filesystem::path &) { testWrap(); }},
                                            {"ink", [](const std::filesystem::path &) { testInk(); }},
                                            {"shown", [](const std::filesystem::path &) { testShown(); }},
                                        });
