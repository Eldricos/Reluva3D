// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: the screen, its letters and its windows.

#include "engines/agi/graphics/screen.h"
#include "graphics/cell_font.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

constexpr uint8_t kBlack = 0;
constexpr uint8_t kRed = 4;
constexpr uint8_t kWhite = 15;

int pixel(const Screen &screen, int x, int y) {
    return screen.surface().row(y)[x];
}

/** Whether a cell has a letter in it, in these colours. */
bool hasLetter(const Screen &screen, int row, int column, char letter, uint8_t ink, uint8_t paper) {
    const cell_font::Cell &cell = cell_font::cell(uint8_t(letter));
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            if (pixel(screen, column * 8 + x, row * 8 + y) != (cell[size_t(y)] & 0x80 >> x ? ink : paper))
                return false;
    return true;
}

/** A canvas with a green pixel of priority 9 at (3, 2). */
Canvas greenDot() {
    Picture picture;
    picture.steps = {
        {PictureOp::kColour, 2, {}, {}}, {PictureOp::kPriority, 9, {}, {}}, {PictureOp::kLines, 0, {{3, 2}}, {}}};
    Canvas canvas;
    canvas.draw(picture);
    return canvas;
}

void testPicture() {
    Screen screen;
    CHECK(screen.surface().w == 320 && screen.surface().h == 200 && pixel(screen, 100, 100) == kBlack);
    screen.setPictureRow(1);
    screen.showPicture(greenDot());
    CHECK(pixel(screen, 6, 10) == 2 && pixel(screen, 7, 10) == 2 && pixel(screen, 8, 10) == kWhite);
    CHECK(pixel(screen, 0, 7) == kBlack && pixel(screen, 319, 175) == kWhite && pixel(screen, 0, 176) == kBlack);
    screen.showPicture(greenDot(), Screen::Shown::kPriorities);
    CHECK(pixel(screen, 6, 10) == 9 && pixel(screen, 8, 10) == 4);
    // Lower down, what doesn't fit isn't shown.
    screen.setPictureRow(20);
    screen.showPicture(greenDot());
    CHECK(pixel(screen, 0, 199) == kWhite);
}

void testLetters() {
    Screen screen;
    screen.setTextColours(12, 0);
    screen.write(2, 38, "ABC\nD");
    CHECK(hasLetter(screen, 2, 38, 'A', 12, kBlack) && hasLetter(screen, 2, 39, 'B', 12, kBlack));
    CHECK(hasLetter(screen, 3, 0, 'C', 12, kBlack) && hasLetter(screen, 4, 0, 'D', 12, kBlack));
    // Any background is white over a picture, and its letters black.
    screen.setTextColours(3, 7);
    screen.write(24, 39, "xy");
    CHECK(hasLetter(screen, 24, 39, 'x', kBlack, kWhite) && hasLetter(screen, 24, 0, 'y', kBlack, kWhite));
    screen.clearCells(2, 38, 3, 39, 5);
    CHECK(pixel(screen, 38 * 8, 16) == kWhite && pixel(screen, 319, 31) == kWhite && pixel(screen, 319, 32) == kBlack);
    CHECK(hasLetter(screen, 3, 0, 'C', 12, kBlack));
    screen.clearCells(2, 38, 3, 39, 0);
    CHECK(pixel(screen, 319, 31) == kBlack);
}

void testWindow() {
    Screen screen;
    const Canvas canvas;
    screen.setPictureRow(1);
    screen.showPicture(canvas);
    screen.setTextColours(12, 0);
    CHECK(!screen.windowOpen());
    screen.openWindow("Little\nlamb", {}, TextValues());
    CHECK(screen.windowOpen());
    // Two lines of six: from row 9 of the picture, column 17.
    CHECK(hasLetter(screen, 10, 17, 'L', kBlack, kWhite) && hasLetter(screen, 11, 17, 'l', kBlack, kWhite));
    // Its edge is 10 pixels out at the sides, 5 above and below; the red
    // line is a pixel of the picture's in from there.
    const int left = 17 * 8 - 10;
    const int right = 23 * 8 + 9;
    CHECK(pixel(screen, left, 75) == kWhite && pixel(screen, left + 2, 76) == kRed);
    CHECK(pixel(screen, left + 1, 80) == kWhite && pixel(screen, left + 3, 80) == kRed);
    CHECK(pixel(screen, right - 2, 99) == kRed && pixel(screen, right - 2, 100) == kWhite);
    // The letters elsewhere keep their colours, and closing shows the picture again.
    screen.closeWindow(greenDot());
    CHECK(!screen.windowOpen() && pixel(screen, left + 2, 76) == kWhite);
    screen.write(20, 0, "a");
    CHECK(hasLetter(screen, 20, 0, 'a', 12, kBlack));
}

void testPlacedWindow() {
    Screen screen;
    const Canvas canvas = greenDot();
    screen.setPictureRow(1);
    screen.showPicture(canvas);
    // At the picture's first row, some of it is above.
    screen.openWindow("one two three", {0, 2, 9}, TextValues());
    CHECK(hasLetter(screen, 1, 2, 'o', kBlack, kWhite) && hasLetter(screen, 2, 2, 't', kBlack, kWhite));
    CHECK(pixel(screen, 20, 3) == kWhite && pixel(screen, 20, 4) == kRed && pixel(screen, 20, 2) == kBlack);
    screen.closeWindow(canvas);
    CHECK(pixel(screen, 20, 3) == kBlack && pixel(screen, 6, 10) == 2);
    // A width of 0 is the usual one; and one that's too long is cut.
    screen.openWindow(std::string(12, 'w') + " " + std::string(12, 'w'), {3, 5, 0}, TextValues());
    CHECK(hasLetter(screen, 4, 5 + 24, 'w', kBlack, kWhite));
    screen.openWindow(std::string(40, '\n'), {}, TextValues());
    CHECK(screen.windowOpen() && pixel(screen, 160, 176) == kBlack);
}

void testTextScreen() {
    constexpr uint8_t kGrey = 7;
    Screen screen;
    const Canvas canvas = greenDot();
    screen.showPicture(canvas);
    screen.setTextColours(kBlack, kWhite);
    screen.openTextScreen();
    // White is light grey there, for what's behind the letters.
    CHECK(screen.textScreenOpen() && pixel(screen, 0, 0) == kGrey && pixel(screen, 319, 199) == kGrey);
    screen.write(3, 4, "a");
    CHECK(hasLetter(screen, 3, 4, 'a', kBlack, kGrey));
    screen.clearCell(3, 4);
    CHECK(!hasLetter(screen, 3, 4, 'a', kBlack, kGrey));
    // The picture stays away until it's gone.
    screen.showPart(canvas, {0, 0, 10, 10});
    CHECK(pixel(screen, 6, 2) == kGrey);
    screen.closeTextScreen(canvas);
    CHECK(!screen.textScreenOpen() && pixel(screen, 6, 2) == 2 && pixel(screen, 100, 190) == kBlack);
}

void testBox() {
    Screen screen;
    const Canvas canvas = greenDot();
    screen.setPictureRow(1);
    screen.showPicture(canvas);
    screen.setTextColours(kRed, kBlack);
    const std::vector<uint8_t> before = screen.surface().pixels;
    screen.drawBox({0, 1, 4, 3});
    CHECK(pixel(screen, 0, 8) == kWhite && pixel(screen, 6, 10) != 2);
    // Its line is black all the way round, inside its edge.
    CHECK(pixel(screen, 2, 16) == kBlack && pixel(screen, 29, 16) == kBlack);
    CHECK(pixel(screen, 16, 9) == kBlack && pixel(screen, 16, 22) == kBlack && pixel(screen, 16, 16) == kWhite);
    screen.eraseBox({0, 1, 4, 3}, canvas);
    CHECK(screen.surface().pixels == before && screen.textColours().foreground == kRed);
}

void testFaintLetters() {
    Screen screen;
    screen.setTextColours(kBlack, kWhite);
    screen.writeFaint(0, 0, "M");
    Screen plain;
    plain.setTextColours(kBlack, kWhite);
    plain.write(0, 0, "M");
    int faint = 0;
    int full = 0;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            faint += pixel(screen, x, y) == kBlack;
            full += pixel(plain, x, y) == kBlack;
            CHECK(pixel(screen, x, y) == kWhite || pixel(plain, x, y) == kBlack);
        }
    }
    CHECK(faint > 0 && faint < full);
}

} // namespace

static const reluva::test::Suite
    kSuite("agi.unit.screen", {
                                  {"picture", [](const std::filesystem::path &) { testPicture(); }},
                                  {"letters", [](const std::filesystem::path &) { testLetters(); }},
                                  {"window", [](const std::filesystem::path &) { testWindow(); }},
                                  {"placed window", [](const std::filesystem::path &) { testPlacedWindow(); }},
                                  {"text screen", [](const std::filesystem::path &) { testTextScreen(); }},
                                  {"box", [](const std::filesystem::path &) { testBox(); }},
                                  {"faint letters", [](const std::filesystem::path &) { testFaintLetters(); }},
                              });
