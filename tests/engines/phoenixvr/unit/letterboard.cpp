// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: level 4's letters' board, its boxes and sentence
// read from a game.exe made here, and letters put in it through a script.

#include "engines/phoenixvr/game/game.h"
#include "engines/phoenixvr/game/letterboard.h"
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

void put32(std::vector<uint8_t> &f, size_t at, uint32_t v) {
    for (int b = 0; b < 4; b++)
        f[at + size_t(b)] = uint8_t(v >> (8 * b));
}

// Boxes of 30 x 20 in rows of 16 from (20, 100), and a sentence of A in the first and B in the second.
LetterBoard::Box boxOf(int n) {
    const int left = 20 + 32 * (n % 16);
    const int top = 100 + 24 * (n / 16);
    return {left, top, left + 30, top + 20};
}

// A game.exe of one section at 0x47f000: the sentence at 0x47f8b8, the table of the languages' sentences
// at 0x480038 and the boxes at 0x48004c.
std::vector<uint8_t> gameExe(int boxes = LetterBoard::kBoxes, int second = 1) {
    std::vector<uint8_t> f(0x2200, 0);
    f[0] = 'M';
    f[1] = 'Z';
    put32(f, 0x3c, 0x40);
    put32(f, 0x40, 0x00004550);
    f[0x44] = 0x4c; // i386
    f[0x45] = 0x01;
    f[0x46] = 1;   // a section
    f[0x54] = 224; // the optional header's size
    const size_t opt = 0x58;
    f[opt] = 0x0b; // PE32
    f[opt + 1] = 0x01;
    put32(f, opt + 28, 0x400000);
    put32(f, opt + 60, 0x200); // the headers' size
    put32(f, opt + 92, 16);    // data directories
    const size_t sec = opt + 224;
    std::memcpy(&f[sec], ".data", 5);
    put32(f, sec + 8, 0x2000);
    put32(f, sec + 12, 0x7f000);
    put32(f, sec + 16, 0x2000);
    put32(f, sec + 20, 0x200);
    const auto at = [](uint32_t address) { return size_t(0x200 + address - 0x47f000); };
    for (int n = 0; n < LetterBoard::kBoxes; n++)
        put32(f, at(0x47f8b8) + size_t(4 * n), n == 0 ? 0 : n == 1 ? uint32_t(second) : 0xffffffff);
    put32(f, at(0x480038), 0x47f8b8);
    for (int n = 0; n < boxes; n++) {
        const LetterBoard::Box b = boxOf(n);
        const int sides[] = {b.left, b.top, b.right, b.bottom};
        for (int s = 0; s < 4; s++)
            put32(f, at(0x48004c) + size_t(16 * n + 4 * s), uint32_t(sides[s]));
    }
    return f;
}

void testRead() {
    LetterBoard board;
    CHECK(board.boxAt(25, 105) == -1 && !board.solved()); // nothing read
    CHECK(!board.read(gameExe()) && board.hasBoxes());
    CHECK(board.boxAt(25, 105) == 0 && board.boxAt(50, 120) == 0 && board.boxAt(51, 105) == -1);
    CHECK(board.boxAt(55, 105) == 1 && board.boxAt(20 + 32 * 15, 100 + 24 * 5) == 95);
    CHECK(board.boxAt(10, 10) == -1);
    board.set(0, 0);
    CHECK(!board.solved());
    board.set(1, 1);
    CHECK(board.solved());
    board.set(2, 4); // a letter where the sentence has a gap
    CHECK(!board.solved());
    board.set(2, -1);
    CHECK(board.solved());
    board.clear();
    CHECK(board.at(0) == -1 && !board.solved());

    // Another release, or not game.exe at all.
    LetterBoard other;
    CHECK(other.read(gameExe(10)) && !other.hasBoxes()); // the boxes past the tenth all 0
    CHECK(other.read(gameExe(LetterBoard::kBoxes, 26)) && !other.hasBoxes());
    CHECK(other.read(std::vector<uint8_t>(64, 0)) && !other.hasBoxes());
}

void write(const std::filesystem::path &file, const void *data, size_t size) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary).write(static_cast<const char *>(data), std::streamsize(size));
}

// A 3 x 3 Targa picture, 32 bits.
std::vector<uint8_t> targa() {
    std::vector<uint8_t> t = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 3, 0, 32, 0x28};
    for (int i = 0; i < 9; i++)
        t.insert(t.end(), {1, 2, 3, 255});
    return t;
}

const char *const kScript = "[var]:LETTER_NUMBER = -1\r\n"
                            "[var]:LETTER_VICTORY = 0\r\n"
                            "[warp]:board.vr, board.tst\r\n"
                            "[test]:-1\r\n"
                            "\tCursor_Mode(_CURSOR_STATIC)\r\n"
                            "\tSprite_Load(0, a.tga)\r\n"
                            "\tSprite_Load(1, b.tga)\r\n"
                            "[test]:0\r\n"
                            "\tLETTER_NUMBER = 0\r\n"
                            "\tSH_Sprite_Cursor(0, 40, 40, 0, 0, 0, 25)\r\n"
                            "[test]:1\r\n"
                            "\tLETTER_NUMBER = 1\r\n"
                            "[test]:2\r\n"
                            "\tMouse_Clip()\r\n"
                            "[test]:3\r\n"
                            "\tExit_Mouse_Clip()\r\n";

// The still's pointer moved to (x, y), the nearest it goes, for the next step.
void aim(Game &g, int x, int y) {
    const auto at = pointerPlace(g.look(), Game::kWidth, Game::kHeight);
    CHECK(at);
    g.moveMouse(int(std::lround((float(x) - at->first) / 1.6f)), int(std::lround((float(y) - at->second) / 1.2f)));
    g.step(false);
}

// The pointer's box now.
int pointed(const Game &g, const LetterBoard &board) {
    const auto at = pointerPlace(g.look(), Game::kWidth, Game::kHeight);
    return at ? board.boxAt(int(at->first), int(at->second)) : -1;
}

void run(Game &g, int test) {
    g.interpreter().event(*g.warp(), test, 2);
    g.step(false);
}

void testPlayed(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level4" / "script.lst", kScript, std::strlen(kScript));
    const std::vector<uint8_t> picture = targa();
    write(game / "level4" / "a.tga", picture.data(), picture.size());
    write(game / "level4" / "b.tga", picture.data(), picture.size());
    const std::vector<uint8_t> exe = gameExe();
    write(game / "GAME.EXE", exe.data(), exe.size());
    LetterBoard board;
    CHECK(!board.read(exe));

    Game g;
    CHECK(!g.start(game, "level4"));
    g.step(false);
    // A, carried, put in the first box: shown at its middle, and carried no more.
    run(g, 0);
    CHECK(g.carried() == "0");
    aim(g, 35, 110);
    CHECK(pointed(g, board) == 0);
    run(g, 2);
    const Shown *shown = g.sprites().slot(false, 0);
    CHECK(shown && shown->sprite >= 0 && shown->x == 35.0f && shown->y == 110.0f);
    CHECK(g.interpreter().variable("LETTER_NUMBER") == -1.0f && g.carried().empty());
    CHECK(g.interpreter().variable("LETTER_VICTORY") == 0.0f);
    // With nothing carried, a box emptied.
    run(g, 2);
    CHECK(g.sprites().slot(false, 0)->sprite < 0);
    // Away from the boxes, nothing; B in the second, and A back: the sentence made.
    run(g, 1);
    aim(g, 600, 20);
    CHECK(pointed(g, board) == -1);
    run(g, 2);
    CHECK(g.interpreter().variable("LETTER_NUMBER") == 1.0f);
    aim(g, 67, 110);
    CHECK(pointed(g, board) == 1);
    run(g, 2);
    run(g, 0);
    aim(g, 35, 110);
    run(g, 2);
    CHECK(g.interpreter().variable("LETTER_VICTORY") == 1.0f);
    // Exit_Mouse_Clip empties the board, its sprites left.
    run(g, 3);
    run(g, 1);
    aim(g, 67, 110);
    run(g, 2);
    CHECK(g.interpreter().variable("LETTER_VICTORY") == 1.0f && g.sprites().slot(false, 0)->sprite >= 0);

    // Without game.exe, said once.
    std::filesystem::remove(game / "GAME.EXE");
    Game h;
    CHECK(!h.start(game, "level4"));
    run(h, 2);
    bool reported = false;
    for (const std::string &r : h.takeReports())
        reported = reported || r.find("no game.exe") != std::string::npos;
    CHECK(reported);
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.letterboard",
                                        {
                                            {"read", [](const std::filesystem::path &) { testRead(); }},
                                            {"played", testPlayed},
                                        });
