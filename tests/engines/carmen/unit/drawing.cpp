// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's drawing: pictures on a canvas, and text broken into
// lines and set in its area.

#include "engines/carmen/render/canvas.h"
#include "engines/carmen/render/lettering.h"
#include "tests/support/test.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

int count(const Canvas &canvas, uint8_t color) {
    return int(std::ranges::count(canvas.surface().pixels, color));
}

void testCanvas() {
    Canvas canvas;
    CHECK(count(canvas, 0) == kScreenWidth * kScreenHeight);
    canvas.fill(kWholeScreen, 9);
    const Picture picture{2, 2, 4, 0, {0, 1, 2, 3}};

    canvas.picture(10, 20, picture);
    CHECK(canvas.at(10, 20) == 0 && canvas.at(11, 20) == 1 && canvas.at(10, 21) == 2 && canvas.at(11, 21) == 3);
    canvas.seeThrough(30, 20, picture);
    CHECK(canvas.at(30, 20) == 9 && canvas.at(31, 20) == 1);
    canvas.shape(50, 20, picture, 7);
    CHECK(canvas.at(50, 20) == 9 && canvas.at(51, 20) == 7 && canvas.at(50, 21) == 7);

    // Off each edge, and off the clip's.
    canvas.fill(kWholeScreen, 9);
    canvas.picture(-1, -1, picture);
    canvas.picture(kScreenWidth - 1, kScreenHeight - 1, picture);
    canvas.picture(kScreenWidth, 0, picture);
    CHECK(canvas.at(0, 0) == 3 && canvas.at(kScreenWidth - 1, kScreenHeight - 1) == 0);
    CHECK(count(canvas, 9) == kScreenWidth * kScreenHeight - 2);
    canvas.setClip({100, 100, 101, 400});
    canvas.fill(kWholeScreen, 4);
    CHECK(count(canvas, 4) == 100 && canvas.at(100, 199) == 4);
    canvas.clearClip();
    canvas.dot(5, 5, 4);
    CHECK(count(canvas, 4) == 101);

    canvas.fill(kWholeScreen, 0);
    canvas.frame({10, 10, 14, 13}, 5);
    CHECK(count(canvas, 5) == 10 && canvas.at(13, 12) == 5 && canvas.at(11, 11) == 0);
    Canvas other;
    other.fill(kWholeScreen, 6);
    canvas.copy(other, {0, 0, 12, 11});
    CHECK(count(canvas, 6) == 12 * 11 && canvas.at(12, 10) == 5 && canvas.at(10, 11) == 5);
}

// Every character is 4 x 2 with a space after it, and lines are 10 apart, as in the game.
Font plainFont() {
    Font font;
    font.ascent = 7;
    font.descent = 2;
    font.lineGap = 1;
    font.spacing = 1;
    font.first = ' ';
    font.characters.resize('z' - ' ' + 1, {4, 2, {0xf0, 0xf0}});
    font.characters[0] = {4, 0, {}};
    return font;
}

void testLines() {
    const Font font = plainFont();
    using Lines = std::vector<std::string_view>;
    const auto lines = [&](std::string_view text, int letters, Along across = Along::kStart) {
        return breakLines(font, text, letters * 5, across);
    };
    CHECK(lineWidth(font, "abc") == 15 && lineWidth(font, "a\x1f\x90") == 5); // two the font lacks
    CHECK(lines("one two", 7) == Lines({"one two"}));
    // The space it's broken at goes, but only from a line set at the left.
    CHECK(lines("one two", 6) == Lines({"one ", "two"}));
    // One that nothing but the space fits on is still a line.
    CHECK(lines("one two", 3) == Lines({"one", "", "two"}));
    CHECK(lines("one two", 3, Along::kCenter) == Lines({"one", " ", "two"}));
    CHECK(lines("one two ", 6, Along::kEnd) == Lines({"one", " two "}));
    CHECK(lines("one-two", 5) == Lines({"one-", "two"}));
    CHECK(lines("a\rb\r\rc", 9) == Lines({"a\r", "b\r", "\r", "c"}));
    // A word too long is cut; a letter wider than the area ends it.
    CHECK(lines("abcdef", 4) == Lines({"abcd", "ef"}));
    CHECK(lines("abc", 0).empty() && lines("", 5).empty());
    // Both spaces after a full stop.
    CHECK(lines("on.  u", 3) == Lines({"on.", "u"}) && lines("one  u", 3) == Lines({"one", " u"}));
}

// Where the letters' leftmost and highest pixel is.
Point corner(const Canvas &canvas) {
    Point found{kScreenWidth, kScreenHeight};
    for (int y = 0; y < kScreenHeight; ++y)
        for (int x = 0; x < kScreenWidth; ++x)
            if (canvas.at(x, y))
                found = {std::min(found.x, x), std::min(found.y, y)};
    return found;
}

void testWriting() {
    const Font font = plainFont();
    const Rect area{100, 50, 141, 90};
    const auto written = [&](std::string_view text, Along across, Along down) {
        Canvas canvas;
        write(canvas, font, text, area, across, down, 3);
        return canvas;
    };
    CHECK(corner(written("ab", Along::kStart, Along::kStart)) == Point(100, 50));
    CHECK(count(written("ab", Along::kStart, Along::kStart), 3) == 16);
    // Half of 41 less half of 10, and half of 40 less half of a line of 9, rounded up.
    CHECK(corner(written("ab", Along::kCenter, Along::kCenter)) == Point(115, 65));
    CHECK(corner(written("ab", Along::kEnd, Along::kEnd)) == Point(131, 81));
    CHECK(written("a\rb", Along::kStart, Along::kStart).at(100, 60) == 3);
    // What doesn't fit is cut off.
    const Canvas cut = written("a\ra\ra\ra\ra\ra", Along::kStart, Along::kStart);
    CHECK(cut.at(100, 80) == 3 && cut.at(100, 90) == 0);
}

} // namespace

static const test::Suite kSuite("carmen.unit.drawing",
                                {{"canvas", [](const std::filesystem::path &) { testCanvas(); }},
                                 {"lines", [](const std::filesystem::path &) { testLines(); }},
                                 {"writing", [](const std::filesystem::path &) { testWriting(); }}});
