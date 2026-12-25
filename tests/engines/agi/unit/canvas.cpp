// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: drawing pictures, and cels over them.

#include "engines/agi/graphics/canvas.h"

#include "tests/engines/agi/install.h"
#include "tests/support/test.h"

#include <string>

using namespace reluva;
using namespace reluva::agi;

namespace {

constexpr uint8_t kWhite = 15;

Canvas drawn(const test::Bytes &bytes) {
    Picture picture;
    CHECK(!parsePicture(bytes, picture));
    Canvas canvas;
    canvas.draw(picture);
    return canvas;
}

/** A part of a canvas's row, a letter a pixel: its colour, or its priority, in hexadecimal. */
std::string row(const Canvas &canvas, int y, int left, int count, bool priorities = false) {
    std::string out;
    for (int x = left; x < left + count; ++x)
        out += "0123456789abcdef"[priorities ? canvas.priority(x, y) : canvas.colour(x, y)];
    return out;
}

/** How many pixels aren't white. */
int coloured(const Canvas &canvas) {
    int count = 0;
    for (int y = 0; y < kPictureHeight; ++y)
        for (int x = 0; x < kPictureWidth; ++x)
            count += canvas.colour(x, y) != kWhite;
    return count;
}

void testBlank() {
    const Canvas canvas;
    CHECK(canvas.colour(0, 0) == kWhite && canvas.priority(0, 0) == 4);
    CHECK(canvas.colour(159, 167) == kWhite && canvas.priority(159, 167) == 4);
}

void testLines() {
    // Four across and one down: the step down comes half way.
    const Canvas slanted = drawn({0xf0, 1, 0xf6, 10, 20, 14, 21, 0xff});
    CHECK(row(slanted, 20, 9, 7) == "f11ffff");
    CHECK(row(slanted, 21, 9, 7) == "fff111f");
    // The same, only its priority drawn; and in both.
    const Canvas priority = drawn({0xf2, 9, 0xf6, 10, 20, 12, 20, 0xff});
    CHECK(coloured(priority) == 0 && row(priority, 20, 9, 5, true) == "49994");
    const Canvas both = drawn({0xf0, 2, 0xf2, 1, 0xf6, 10, 20, 10, 18, 0xff});
    CHECK(both.colour(10, 18) == 2 && both.priority(10, 18) == 1 && both.colour(10, 17) == kWhite);
    // With neither there's nothing to draw.
    CHECK(coloured(drawn({0xf0, 1, 0xf1, 0xf6, 10, 20, 14, 21, 0xff})) == 0);
}

void testLongLine() {
    // 150 across and 140 down: the sum for the way down goes past 255 and is
    // taken for a small one, so the line gets only to row 84. The next goes
    // on from there.
    const Canvas canvas = drawn({0xf0, 1, 0xf6, 0, 0, 150, 140, 0xff});
    CHECK(coloured(canvas) == 151 && canvas.colour(150, 84) == 1);
    const Canvas next = drawn({0xf0, 1, 0xf6, 0, 0, 150, 140, 158, 84, 0xff});
    CHECK(coloured(next) == 151 + 8 && row(next, 84, 150, 10) == "111111111f");
}

void testFill() {
    // A box from (10, 10) to (14, 13), filled, then its outside.
    const test::Bytes box = {0xf0, 1, 0xf4, 10, 10, 13, 14, 10, 10, 0xff};
    test::Bytes filled(box.begin(), box.end() - 1);
    filled.insert(filled.end(), {0xf0, 2, 0xf8, 12, 11, 0xff});
    const Canvas canvas = drawn(filled);
    CHECK(row(canvas, 11, 9, 7) == "f12221f");
    CHECK(coloured(canvas) == 5 * 4);
    // Only white is filled, and not with white.
    CHECK(coloured(drawn({0xf0, 1, 0xf6, 5, 5, 0xf0, 2, 0xf8, 5, 5, 0xff})) == 1);
    CHECK(coloured(drawn({0xf0, 1, 0xf8, 0, 0, 0xff})) == kPictureWidth * kPictureHeight);
    CHECK(coloured(drawn({0xf0, 15, 0xf8, 0, 0, 0xff})) == 0);
    // Without a colour it's the blank priority that is filled, whatever the colours.
    const Canvas priority = drawn({0xf0, 1, 0xf6, 5, 0, 5, 167, 0xf1, 0xf2, 8, 0xf8, 0, 0, 0xff});
    CHECK(priority.priority(159, 100) == 8 && priority.priority(5, 5) == 8);
}

void testPens() {
    // The smallest is a pixel. A size of 1 is two wide and three high.
    CHECK(coloured(drawn({0xf0, 1, 0xf9, 0, 0xfa, 50, 60, 0xff})) == 1);
    const Canvas small = drawn({0xf0, 1, 0xf9, 1, 0xfa, 50, 60, 0xff});
    CHECK(coloured(small) == 6 && row(small, 59, 48, 4) == "f11f" && row(small, 61, 48, 4) == "f11f");
    // Round and square.
    const Canvas round = drawn({0xf0, 1, 0xf9, 2, 0xfa, 50, 60, 0xff});
    CHECK(row(round, 58, 48, 5) == "ff1ff" && row(round, 60, 48, 5) == "f111f");
    CHECK(coloured(drawn({0xf0, 1, 0xf9, 0x12, 0xfa, 50, 60, 0xff})) == 3 * 5);
    // Kept in the picture; but at the right edge its last pixel is over it,
    // the first of the next row.
    const Canvas corner = drawn({0xf0, 1, 0xf9, 0x11, 0xfa, 0, 0, 0xff});
    CHECK(row(corner, 0, 0, 3) == "11f" && row(corner, 2, 0, 3) == "11f");
    const Canvas edge = drawn({0xf0, 1, 0xf9, 0x12, 0xfa, 159, 60, 0xff});
    CHECK(row(edge, 58, 157, 3) == "f11" && row(edge, 58, 0, 2) == "ff" && row(edge, 59, 0, 2) == "1f");
    // In the last corner, the pixel over the edge of the last row isn't in the picture at all.
    CHECK(coloured(drawn({0xf0, 1, 0xf9, 0x12, 0xfa, 159, 167, 0xff})) == 14);
}

void testTexture() {
    // A texture marks some of the square, each number others.
    const Canvas first = drawn({0xf0, 1, 0xf9, 0x37, 0xfa, 0x10, 50, 60, 0xff});
    const Canvas second = drawn({0xf0, 1, 0xf9, 0x37, 0xfa, 0x60, 50, 60, 0xff});
    CHECK(coloured(first) > 10 && coloured(first) < 60);
    bool same = true;
    for (int y = 0; y < kPictureHeight; ++y)
        same = same && row(first, y, 0, kPictureWidth) == row(second, y, 0, kPictureWidth);
    CHECK(!same);
}

/** A cel of colour 1 with colour 0 see-through: ".#", then "##". */
Cel smallCel() {
    Cel cel;
    cel.width = 2;
    cel.height = 2;
    cel.pixels = {0, 1, 1, 1};
    return cel;
}

void testCels() {
    Canvas canvas;
    CHECK(canvas.drawCel(smallCel(), 10, 20, 5));
    CHECK(row(canvas, 19, 9, 4) == "ff1f" && row(canvas, 20, 9, 4) == "f11f");
    CHECK(row(canvas, 20, 9, 4, true) == "4554");
    // Behind what has a higher priority, in front of the same.
    Cel other = smallCel();
    other.pixels = {2, 2, 2, 2};
    CHECK(canvas.drawCel(other, 11, 20, 4));
    CHECK(row(canvas, 20, 9, 5) == "f112f");
    CHECK(canvas.drawCel(other, 10, 20, 5) && row(canvas, 20, 9, 5) == "f222f");
    CHECK(!canvas.drawCel(smallCel(), 10, 20, 4));
    // Off the edges.
    CHECK(canvas.drawCel(smallCel(), -1, 0, 15) && canvas.colour(0, 0) == 1);
    CHECK(canvas.drawCel(smallCel(), 158, 168, 15) && canvas.colour(159, 167) == 1);
}

void testGroundMarks() {
    // A line of priority 1 over one of priority 10, and of 0 at the foot.
    Canvas canvas =
        drawn({0xf2, 10, 0xf6, 0, 22, 30, 22, 0xf2, 1, 0xf6, 0, 21, 30, 21, 0xf2, 0, 0xf6, 0, 167, 30, 167, 0xff});
    // At a mark, it's what is below that counts.
    CHECK(!canvas.drawCel(smallCel(), 5, 22, 9));
    CHECK(canvas.drawCel(smallCel(), 5, 22, 10));
    // The mark stays, under the cel's colour.
    CHECK(row(canvas, 21, 4, 4) == "ff1f" && row(canvas, 21, 4, 4, true) == "1111");
    CHECK(row(canvas, 22, 4, 4, true) == "aaaa");
    // Nothing is below the last row, so everything is in front.
    CHECK(canvas.drawCel(smallCel(), 5, 167, 4) && row(canvas, 167, 4, 4) == "f11f");
}

void testAddToPicture() {
    Cel cel;
    cel.width = 4;
    cel.height = 20;
    cel.pixels.assign(80, 3);
    cel.transparent = 0;
    // Its priority by the row of its feet, and a box round them, as high
    // as that priority's rows.
    Canvas canvas;
    canvas.addToPicture(cel, 10, 64, 0, 2);
    CHECK(canvas.priority(11, 50) == 6);
    CHECK(row(canvas, 64, 9, 6, true) == "422224");
    CHECK(row(canvas, 62, 9, 6, true) == "426624" && row(canvas, 60, 9, 6, true) == "422224");
    CHECK(row(canvas, 59, 9, 6, true) == "466664");
    // A priority of its own, and no box.
    canvas.clear();
    canvas.addToPicture(cel, 10, 64, 12, 4);
    CHECK(row(canvas, 64, 9, 6, true) == "4cccc4");
    // What is over an edge isn't drawn, nor its box.
    canvas.clear();
    canvas.addToPicture(cel, 158, 170, 0, 1);
    CHECK(canvas.priority(158, 160) == 1 && canvas.priority(159, 160) == 14 && canvas.priority(0, 161) == 4);
}

void testDepths() {
    CHECK(Canvas::depthOfRow(0) == 4 && Canvas::depthOfRow(47) == 4);
    CHECK(Canvas::depthOfRow(48) == 5 && Canvas::depthOfRow(59) == 5 && Canvas::depthOfRow(60) == 6);
    CHECK(Canvas::depthOfRow(167) == 14);
}

} // namespace

static const reluva::test::Suite
    kSuite("agi.unit.canvas", {
                                  {"blank", [](const std::filesystem::path &) { testBlank(); }},
                                  {"lines", [](const std::filesystem::path &) { testLines(); }},
                                  {"a long line", [](const std::filesystem::path &) { testLongLine(); }},
                                  {"fill", [](const std::filesystem::path &) { testFill(); }},
                                  {"pens", [](const std::filesystem::path &) { testPens(); }},
                                  {"texture", [](const std::filesystem::path &) { testTexture(); }},
                                  {"cels", [](const std::filesystem::path &) { testCels(); }},
                                  {"ground marks", [](const std::filesystem::path &) { testGroundMarks(); }},
                                  {"add to picture", [](const std::filesystem::path &) { testAddToPicture(); }},
                                  {"depths", [](const std::filesystem::path &) { testDepths(); }},
                              });
