// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: the griddlers' cells set, dragged and undone,
// solved and drawn; their picture read from a game.exe made here; and the
// puzzle played through a script.

#include "engines/phoenixvr/game/game.h"
#include "engines/phoenixvr/game/griddlers.h"
#include "engines/phoenixvr/game/pointers.h"

#include "tests/support/test.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

constexpr int kW = Griddlers::kColumns;
constexpr int kH = Griddlers::kRows;

// A picture of the top row filled and the rest left out.
std::vector<std::string> topRow() {
    std::vector<std::string> rows(size_t(kH), std::string(size_t(kW), ' '));
    rows[0] = std::string(size_t(kW), '#');
    return rows;
}

// The screen's middle of a cell.
int middleX(int column) {
    return Griddlers::kLeft + column * Griddlers::kCell + 5;
}
int middleY(int row) {
    return Griddlers::kTop + row * Griddlers::kCell + 5;
}

void testClicks() {
    Griddlers g;
    g.setPattern(topRow());
    g.open();
    // Filled, then marked: set, not toggled.
    CHECK(g.click(Griddlers::kFill, middleX(3), middleY(4), true) && g.cell(3, 4) == Griddlers::kFilled);
    CHECK(!g.click(Griddlers::kFill, middleX(3), middleY(4), true));
    CHECK(g.click(Griddlers::kMark, middleX(3), middleY(4), true) && g.cell(3, 4) == Griddlers::kMarked);
    // Any other mode empties it.
    CHECK(g.click(1, middleX(3), middleY(4), true) && g.cell(3, 4) == Griddlers::kEmpty);
    // The undo takes it back to before its last change, once.
    CHECK(g.click(Griddlers::kUndo, middleX(3), middleY(4), true) && g.cell(3, 4) == Griddlers::kMarked);
    CHECK(!g.click(Griddlers::kUndo, middleX(3), middleY(4), true));
    CHECK(g.dragging() && g.dragMode() == Griddlers::kUndo);

    // With no button held the drag ends and nothing is set.
    CHECK(!g.click(Griddlers::kFill, middleX(5), middleY(5), false) && !g.dragging() &&
          g.cell(5, 5) == Griddlers::kEmpty);

    // Divided towards 0: the 9 pixels before the grid are its first cells, and past it nothing.
    CHECK(g.click(Griddlers::kFill, Griddlers::kLeft - 9, Griddlers::kTop - 9, true) &&
          g.cell(0, 0) == Griddlers::kFilled);
    CHECK(!g.click(Griddlers::kFill, Griddlers::kLeft - 10, middleY(0), true));
    CHECK(!g.click(Griddlers::kFill, middleX(kW), middleY(0), true));

    // Opened again, all clear.
    g.open();
    CHECK(g.cell(0, 0) == Griddlers::kEmpty && !g.dragging());
}

void testDrag() {
    Griddlers g;
    g.setPattern(topRow());
    g.open();
    // Along a row, the cells passed over are set, either way.
    CHECK(g.click(Griddlers::kFill, middleX(2), middleY(1), true));
    CHECK(g.click(Griddlers::kFill, middleX(6), middleY(1), true, false));
    for (int c = 2; c <= 6; c++)
        CHECK(g.cell(c, 1) == Griddlers::kFilled);
    CHECK(g.cell(1, 1) == Griddlers::kEmpty && g.cell(7, 1) == Griddlers::kEmpty);
    // Down a column from there.
    CHECK(g.click(Griddlers::kFill, middleX(6), middleY(5), true, false));
    for (int r = 1; r <= 5; r++)
        CHECK(g.cell(6, r) == Griddlers::kFilled);
    // On a slant only the cell reached.
    CHECK(g.click(Griddlers::kFill, middleX(9), middleY(8), true, false));
    CHECK(g.cell(9, 8) == Griddlers::kFilled && g.cell(7, 6) == Griddlers::kEmpty && g.cell(8, 7) == Griddlers::kEmpty);
    // Back up a column, to row 6.
    CHECK(g.click(Griddlers::kMark, middleX(9), middleY(6), true, false));
    CHECK(g.cell(9, 8) == Griddlers::kMarked && g.cell(9, 7) == Griddlers::kMarked &&
          g.cell(9, 6) == Griddlers::kMarked);
    // A new press starts from its own cell, not the last one.
    CHECK(g.click(Griddlers::kFill, middleX(0), middleY(6), true));
    CHECK(g.cell(0, 6) == Griddlers::kFilled && g.cell(5, 6) == Griddlers::kEmpty);
}

void testSolved() {
    Griddlers g;
    CHECK(!g.solved()); // no picture
    g.setPattern(topRow());
    g.open();
    CHECK(!g.solved());
    g.click(Griddlers::kFill, middleX(0), middleY(0), true);
    g.click(Griddlers::kFill, middleX(kW - 1), middleY(0), true, false);
    // A cell left empty isn't done.
    CHECK(!g.solved());
    for (int r = 1; r < kH; r++) {
        g.click(Griddlers::kMark, middleX(0), middleY(r), true);
        g.click(Griddlers::kMark, middleX(kW - 1), middleY(r), true, false);
    }
    CHECK(g.solved());
    // One filled too many.
    g.click(Griddlers::kFill, middleX(4), middleY(9), true);
    CHECK(!g.solved());

    // The cheat sets each cell right that its random number, of 100, puts over 60.
    g.open();
    int n = 0;
    g.cheat([&] { return n++ % 2 ? 161 : 60; });
    CHECK(n == kW * kH);
    CHECK(g.cell(0, 0) == Griddlers::kEmpty && g.cell(1, 0) == Griddlers::kFilled);
    CHECK(g.cell(0, 1) == Griddlers::kMarked && g.cell(1, 1) == Griddlers::kEmpty); // 29 a row: odd
    g.cheat([] { return 99; });
    CHECK(g.solved());
}

// A 9 x 9 piece, each pixel's red its index.
image::Image piece(uint8_t green) {
    image::Image p{9, 9, std::vector<uint8_t>(9 * 9 * 4)};
    for (int i = 0; i < 81; i++) {
        p.rgba[size_t(i) * 4] = uint8_t(i);
        p.rgba[size_t(i) * 4 + 1] = green;
        p.rgba[size_t(i) * 4 + 3] = 255;
    }
    return p;
}

void testDraw() {
    Griddlers g;
    g.setPattern(topRow());
    g.open();
    g.click(Griddlers::kMark, middleX(0), middleY(0), true);
    g.click(Griddlers::kFill, middleX(1), middleY(1), true);
    const image::Image out = g.draw(piece(1), piece(2));
    CHECK(out.w == kW * Griddlers::kCell && out.h == kH * Griddlers::kCell &&
          out.rgba.size() == size_t(out.w * out.h * 4));
    // The marked cell's pixels are the first piece's, ten to a row.
    CHECK(out.pixel(0, 0)[0] == 0 && out.pixel(0, 0)[1] == 1 && out.pixel(0, 0)[3] == 255);
    CHECK(out.pixel(8, 0)[0] == 8 && out.pixel(0, 1)[0] == 9);
    // Its tenth column is the next row's first pixel.
    CHECK(out.pixel(9, 0)[0] == 9 && out.pixel(9, 1)[0] == 18);
    // Its last row runs past the piece: clear up to 16 bytes, then the second piece.
    CHECK(out.pixel(0, 8)[0] == 72 && out.pixel(8, 8)[0] == 80 && out.pixel(9, 8)[3] == 0);
    CHECK(out.pixel(0, 9)[3] == 0 && out.pixel(2, 9)[3] == 0);
    CHECK(out.pixel(3, 9)[0] == 0 && out.pixel(3, 9)[1] == 2 && out.pixel(9, 9)[0] == 6);
    // The filled cell's are the second's, clear past it; an empty cell is clear.
    CHECK(out.pixel(10, 10)[1] == 2 && out.pixel(13, 12)[0] == 21);
    CHECK(out.pixel(13, 19)[3] == 0 && out.pixel(19, 19)[3] == 0);
    CHECK(out.pixel(10, 0)[3] == 0 && out.pixel(25, 25)[3] == 0);
}

void put16(std::vector<uint8_t> &f, size_t at, uint32_t v) {
    f[at] = uint8_t(v);
    f[at + 1] = uint8_t(v >> 8);
}

void put32(std::vector<uint8_t> &f, size_t at, uint32_t v) {
    put16(f, at, v & 0xffff);
    put16(f, at + 2, v >> 16);
}

// A game.exe of one section at 0x47d000, holding the table of row pointers at
// 0x47df14 and the rows from 0x47e000.
std::vector<uint8_t> gameExe(const std::vector<std::string> &rows) {
    std::vector<uint8_t> f(0x2200, 0);
    f[0] = 'M';
    f[1] = 'Z';
    put32(f, 0x3c, 0x40);
    put32(f, 0x40, 0x00004550);
    put16(f, 0x44, 0x14c); // i386
    put16(f, 0x46, 1);     // a section
    put16(f, 0x54, 224);   // the optional header's size
    const size_t opt = 0x58;
    put16(f, opt, 0x10b); // PE32
    put32(f, opt + 28, 0x400000);
    put32(f, opt + 60, 0x200); // the headers' size
    put32(f, opt + 92, 16);    // data directories
    const size_t sec = opt + 224;
    std::memcpy(&f[sec], ".data", 5);
    put32(f, sec + 8, 0x2000);
    put32(f, sec + 12, 0x7d000);
    put32(f, sec + 16, 0x2000);
    put32(f, sec + 20, 0x200);
    for (size_t r = 0; r < rows.size(); r++) {
        put32(f, 0x200 + 0xf14 + 4 * r, uint32_t(0x47e000 + 32 * r));
        std::memcpy(&f[0x1200 + 32 * r], rows[r].data(), rows[r].size());
    }
    return f;
}

void testReadPattern() {
    std::vector<std::string> rows = topRow();
    rows[30][28] = '#';
    Griddlers g;
    CHECK(!g.readPattern(gameExe(rows)) && g.hasPattern());
    g.open();
    g.cheat([] { return 99; });
    CHECK(g.cell(0, 0) == Griddlers::kFilled && g.cell(28, 30) == Griddlers::kFilled &&
          g.cell(27, 30) == Griddlers::kMarked);

    // Not a picture: another release, or not game.exe at all.
    Griddlers h;
    std::vector<std::string> other = rows;
    other[3][3] = 'x';
    CHECK(h.readPattern(gameExe(other)) && !h.hasPattern());
    other = rows;
    other[5] += "#"; // its NUL a column late
    CHECK(h.readPattern(gameExe(other)) && !h.hasPattern());
    CHECK(h.readPattern(gameExe({})) && !h.hasPattern());
    CHECK(h.readPattern(std::vector<uint8_t>(64, 0)) && !h.hasPattern());
}

void write(const std::filesystem::path &file, const void *data, size_t size) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary).write(static_cast<const char *>(data), std::streamsize(size));
}

// A 9 x 9 Targa picture, 32 bits, its rows from the top, all of one colour.
std::vector<uint8_t> targa(uint8_t blue) {
    std::vector<uint8_t> t = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 9, 0, 9, 0, 32, 0x28};
    for (int i = 0; i < 81; i++)
        t.insert(t.end(), {blue, 0, 0, 255});
    return t;
}

const char *const kScript = "[var]:DRAW_MODE = 6\r\n"
                            "[var]:SOLVED = 0\r\n"
                            "[warp]:grid.vr, grid.tst\r\n"
                            "[test]:-1\r\n"
                            "\tCursor_Mode(_CURSOR_STATIC)\r\n"
                            "\tgriddlers_open()\r\n"
                            "[test]:0\r\n"
                            "\tgriddlers_click(DRAW_MODE)\r\n"
                            "[test]:33\r\n"
                            "\tgriddlers_close()\r\n"
                            "\tSOLVED = 1\r\n";

// The still's pointer moved to (x, y), the nearest it goes, for the next step.
void aim(Game &g, int x, int y) {
    const auto at = pointerPlace(g.look(), Game::kWidth, Game::kHeight);
    CHECK(at);
    g.moveMouse(int(std::lround((float(x) - at->first) / 1.6f)), int(std::lround((float(y) - at->second) / 1.2f)));
}

void testPlayed(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level5" / "script.lst", kScript, std::strlen(kScript));
    // One hot spot over the whole screen: the half of the view it looks into, as a wider one would turn round.
    const float spot[] = {3.2f, 6.28f, 0.05f, 3.1f};
    write(game / "level5" / "grid.tst", spot, sizeof(spot));
    const std::vector<uint8_t> marked = targa(10);
    const std::vector<uint8_t> filled = targa(20);
    write(game / "level5" / "piece0.tga", marked.data(), marked.size());
    write(game / "level5" / "piece1.tga", filled.data(), filled.size());
    std::vector<std::string> rows(size_t(kH), std::string(size_t(kW), '#'));
    const std::vector<uint8_t> exe = gameExe(rows);
    write(game / "GAME.EXE", exe.data(), exe.size());

    Game g;
    CHECK(!g.start(game, "level5"));
    CHECK(g.griddlers().hasPattern());
    g.step(false);
    CHECK(g.look().mode() == PointerMode::kStatic);

    // The left button fills a cell, and shows the grid on the screen.
    g.setButtons(true, false);
    aim(g, middleX(0), middleY(0));
    g.step(true);
    CHECK(g.griddlers().cell(0, 0) == Griddlers::kFilled);
    const Shown *shown = g.sprites().slot(false, 0);
    CHECK(shown && shown->sprite >= 0 && shown->x == float(Griddlers::kLeft) && shown->y == float(Griddlers::kTop));
    // The right one alone undoes.
    g.setButtons(false, true);
    g.step(true);
    CHECK(g.griddlers().cell(0, 0) == Griddlers::kEmpty);
    // Let go, the drag ends.
    g.setButtons(false, false);
    g.step(false);
    CHECK(!g.griddlers().dragging());

    // Dragged with the left over every row, there and back: solved.
    g.setButtons(true, false);
    g.step(true);
    for (int r = 0; r < kH; r++) {
        aim(g, middleX(r % 2 ? 0 : kW - 1), middleY(r));
        g.step(false);
        CHECK(g.griddlers().dragging());
        if (r + 1 < kH) {
            aim(g, middleX(r % 2 ? 0 : kW - 1), middleY(r + 1));
            g.step(false);
        }
    }
    CHECK(g.griddlers().solved() && g.interpreter().variable("SOLVED") == 1.0f);

    // Without game.exe there's no picture to make, said once.
    std::filesystem::remove(game / "GAME.EXE");
    Game h;
    CHECK(!h.start(game, "level5") && !h.griddlers().hasPattern());
    bool reported = false;
    for (const std::string &r : h.takeReports())
        reported = reported || r.find("no game.exe") != std::string::npos;
    CHECK(reported);
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.griddlers",
                                        {
                                            {"clicks", [](const std::filesystem::path &) { testClicks(); }},
                                            {"drag", [](const std::filesystem::path &) { testDrag(); }},
                                            {"solved", [](const std::filesystem::path &) { testSolved(); }},
                                            {"draw", [](const std::filesystem::path &) { testDraw(); }},
                                            {"read pattern", [](const std::filesystem::path &) { testReadPattern(); }},
                                            {"played", testPlayed},
                                        });
