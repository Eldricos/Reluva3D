// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Clue: Master Detective draws in cells: letters, frames and boxes.

#include "engines/cluemd/render/canvas.h"
#include "tests/support/test.h"

#include <cstdint>
#include <vector>

using namespace reluva;
using namespace reluva::cluemd;

namespace {

// Each letter a dot at its number's place in the cell, so any two differ.
std::vector<Surface> dots() {
    std::vector<Surface> font(64);
    for (size_t c = 0; c < font.size(); ++c) {
        draw::create(font[c], kLetterSize, kLetterSize);
        font[c].row(int(c) / kLetterSize)[c % kLetterSize] = 1;
    }
    return font;
}

// The colour of a cell's dot `c`.
uint8_t dot(const Canvas &canvas, int column, int row, int c) {
    return canvas.surface().row(row * kLetterSize + c / kLetterSize)[column * kLetterSize + c % kLetterSize];
}

void testWriting() {
    const std::vector<Surface> font = dots();
    Canvas canvas(font, Display::kEga);
    Surface card;
    draw::create(card, kCardW, kCardH, 9);
    canvas.picture(card, 8, 8);
    canvas.write(1, 1, 5, "01");
    CHECK(dot(canvas, 1, 1, '0') == 5 && dot(canvas, 2, 1, '1') == 5);
    // Black behind each letter, and nothing touched beside them.
    CHECK(dot(canvas, 1, 1, '1') == 0 && dot(canvas, 3, 1, 0) == 9 && dot(canvas, 1, 2, 0) == 9);
    // Off the screen, and a letter the font hasn't.
    canvas.write(38, 24, 7, "2222");
    canvas.write(-1, 0, 7, "23");
    canvas.write(0, 25, 7, "2");
    canvas.write(5, 5, 7, "z");
    CHECK(dot(canvas, 39, 24, '2') == 7 && dot(canvas, 0, 0, '3') == 7 && dot(canvas, 0, 1, '2') == 0);
    CHECK(dot(canvas, 5, 5, 0) == 9);
}

void testBoxes() {
    const std::vector<Surface> font = dots();
    Canvas canvas(font, Display::kEga);
    const Cells box(2, 3, 5, 5);
    canvas.frame(box, Frame::kButton, 4);
    const auto piece = [&](int column, int row, int which) { return dot(canvas, column, row, 16 + which) == 4; };
    CHECK(piece(1, 2, 0) && piece(2, 2, 1) && piece(4, 2, 1) && piece(5, 2, 2));
    CHECK(piece(5, 3, 3) && piece(5, 4, 3) && piece(5, 5, 4) && piece(4, 5, 5) && piece(1, 5, 6));
    CHECK(piece(1, 3, 7) && piece(1, 4, 7));
    CHECK(dot(canvas, 2, 3, 16) == 0);
    canvas.frame({0, 0, kColumns, kRows}, Frame::kWindow, 4); // all of it off the screen

    canvas.invert(box);
    CHECK(dot(canvas, 2, 3, 0) == 15 && dot(canvas, 4, 4, 63) == 15);
    CHECK(dot(canvas, 5, 3, 0) == 0 && dot(canvas, 2, 5, 0) == 0);
    canvas.invert({38, 24, 45, 30});
    CHECK(dot(canvas, 39, 24, 63) == 15);
    canvas.clear(box);
    CHECK(dot(canvas, 2, 3, 0) == 0 && piece(1, 2, 0));
    canvas.clear();
    CHECK(!piece(1, 2, 0));
}

// The same letters in CGA's four colours.
void testCga() {
    const std::vector<Surface> font = dots();
    Canvas canvas(font, Display::kCga);
    const std::pair<uint8_t, uint8_t> colours[] = {{1, 1}, {2, 2}, {3, 3}, {4, 2}, {6, 3}, {7, 3}, {15, 2}};
    for (const auto &[ega, cga] : colours) {
        canvas.write(0, 0, ega, "2");
        CHECK(dot(canvas, 0, 0, '2') == cga);
    }
    canvas.invert({0, 0, 1, 1});
    CHECK(dot(canvas, 0, 0, '2') == 1 && dot(canvas, 0, 0, 0) == 3);
}

} // namespace

static const test::Suite kSuite("cluemd.unit.canvas",
                                {
                                    {"writing", [](const std::filesystem::path &) { testWriting(); }},
                                    {"boxes", [](const std::filesystem::path &) { testBoxes(); }},
                                    {"four colours", [](const std::filesystem::path &) { testCga(); }},
                                });
