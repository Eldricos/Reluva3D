// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective's text, board and pointers, found in a program made up here
// (docs/engines/cluemd/formats/program-data.md).

#include "engines/cluemd/formats/pictures.h"
#include "engines/cluemd/formats/program_data.h"
#include "tests/engines/cluemd/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::cluemd;

namespace {

void testText() {
    ProgramData program;
    const Error err = readProgramData(test::cluemdProgram().file, Display::kEga, program);
    if (err)
        return test::fail(err.message);
    const GameText &text = program.text;
    const auto holds = [](const std::vector<std::string> &strings, size_t count, const std::string &name) {
        return strings.size() == count && strings.front() == name + " 0" &&
               strings.back() == name + " " + std::to_string(count - 1);
    };
    CHECK(holds(text.suspects, 10, "suspect") && holds(text.introductions, 10, "intro"));
    CHECK(holds(text.rooms, 13, "room") && holds(text.weapons, 8, "weapon"));
    CHECK(holds(text.players, 5, "player") && holds(text.prompts, 7, "prompt"));
    CHECK(holds(text.remarks, 8, "remark") && holds(text.about, 19, "about"));
    // Only what says something, in the program's order, and nothing from the board.
    CHECK(holds(text.messages, 45, "message"));

    CHECK(text.menus.size() == 4 && text.menus[0].title == " Menu 0" && text.menus[3].title == " Menu 3");
    CHECK(text.menus.size() == 4 && text.menus[1].items.size() == 5 && text.menus[1].items[0] == "Item 1" &&
          text.menus[3].items.back() == "Item 15");
}

void testBoard() {
    ProgramData program;
    CHECK(!readProgramData(test::cluemdProgram().file, Display::kEga, program));
    const Board &board = program.board;
    CHECK(board.places[5].position == 5 && board.places[5].ways == std::vector<uint8_t>{6});
    CHECK(board.places[191].ways == std::vector<uint8_t>{0});
    CHECK(board.standing[0][1] == 176 && board.standing[0][2] == 173 && board.standing[12][9] == 196);
    CHECK(board.areas[16].first == 416 && board.areas[16].last == 496);
    CHECK(board.views[11] == 511);
    CHECK(board.doors[35].place == 35 && board.doors[35].inside == 635);

    // A square by its position, a room and the rest by the corners of its area.
    CHECK(board.placeAt(174) == 174 && board.placeAt(400) == 175 && board.placeAt(496) == Board::kSuggestPanel);
    CHECK(board.placeAt(399) == -1 && board.placeAt(417) == -1 && board.placeAt(520) == -1);
}

void testPieces() {
    ProgramData program;
    CHECK(!readProgramData(test::cluemdProgram().file, Display::kEga, program));
    if (program.pieces.size() != size_t(kPieces))
        return test::fail("not all the pieces");
    for (int i = 0; i < kStepToCome; ++i) {
        const Surface &piece = program.pieces[size_t(i)];
        CHECK(piece.row(0)[0] == test::cluemdPieceColour(i));
        CHECK(piece.row(piece.h - 1)[piece.w - 1] == test::cluemdPieceColour(i));
    }
    const auto size = [&](int piece) {
        return std::pair(program.pieces[size_t(piece)].w, program.pieces[size_t(piece)].h);
    };
    CHECK(size(kToken) == std::pair(8, 8) && size(kDiceNumber) == std::pair(16, 10));
    CHECK(size(kSuggestPanel) == std::pair(64, 34) && size(kTurnDone) == std::pair(48, 26));
    const Surface &toCome = program.pieces[kStepToCome];
    CHECK(toCome.row(0)[0] == 0 && toCome.row(0)[7] == kSeeThrough && toCome.row(7)[0] == kSeeThrough);
    CHECK(program.pieces[kStepTaken].row(0)[7] == 0);
}

void testPointers() {
    ProgramData program;
    CHECK(!readProgramData(test::cluemdProgram().file, Display::kEga, program));
    const Surface &glass = program.pointers[kMagnifyingGlass];
    const Surface &arrow = program.pointers[kArrow];
    CHECK(glass.w == kPointerSize && glass.h == kPointerSize && arrow.w == kPointerSize);
    CHECK(glass.row(0)[0] == 6 && glass.row(0)[1] == kSeeThrough && glass.row(1)[0] == kSeeThrough);
    CHECK(arrow.row(0)[0] == 9 && arrow.row(0)[15] == 9 && arrow.row(1)[0] == kSeeThrough);
}

// CGACLUE.EXE's own pictures; the rest is as in the other.
void testCga() {
    ProgramData program;
    ProgramData ega;
    const std::vector<uint8_t> file = test::cluemdProgram(true).file;
    CHECK(!readProgramData(file, Display::kCga, program));
    CHECK(!readProgramData(test::cluemdProgram().file, Display::kEga, ega));
    if (program.pieces.size() != size_t(kPieces))
        return test::fail("not all the pieces");
    CHECK(program.text.messages == ega.text.messages && program.board.views == ega.board.views);
    for (int i = 0; i < kStepToCome; ++i) {
        const Surface &piece = program.pieces[size_t(i)];
        CHECK(piece.row(0)[0] == test::cluemdPieceColour(i, true));
        CHECK(piece.row(piece.h - 1)[piece.w - 1] == test::cluemdPieceColour(i, true));
    }
    CHECK(program.pieces[kRollingDice + 4].w == 40 && program.pieces[kTurnDone].w == 48);
    CHECK(program.pieces[kStepToCome].row(0)[0] == 0 && program.pieces[kStepToCome].row(0)[7] == kSeeThrough);
    CHECK(program.pieces[kStepTaken].row(0)[7] == 0 && program.pieces[kStepTaken].row(1)[7] == kSeeThrough);
    const Surface &glass = program.pointers[kMagnifyingGlass];
    CHECK(glass.w == 20 && glass.h == kPointerSize);
    CHECK(glass.row(0)[0] == 3 && glass.row(0)[16] == 3 && glass.row(0)[1] == kSeeThrough);
    CHECK(program.pointers[kArrow].row(0)[15] == 2 && program.pointers[kArrow].row(1)[0] == kSeeThrough);

    // Neither's pictures are the other's.
    CHECK(bool(readProgramData(file, Display::kEga, program)));
    CHECK(bool(readProgramData(test::cluemdProgram().file, Display::kCga, program)));
}

void testNotFound() {
    ProgramData out;
    const test::CluemdProgram program = test::cluemdProgram();
    const auto says = [&](const std::vector<uint8_t> &file) {
        return readProgramData(file, Display::kEga, out).message;
    };
    const auto changed = [&](size_t at, uint8_t value) {
        std::vector<uint8_t> file = program.file;
        file[at] = value;
        return file;
    };
    CHECK(says({}) == "Not a DOS program (no MZ header)");
    CHECK(says(changed(program.menusAt, 3)) == "Its menus aren't found");
    CHECK(says(changed(program.menusAt - 320 - 6, 0x90)) == "It doesn't start as the game does");
    // One relocation fewer: a table is cut in two.
    CHECK(says(changed(6, 83)) == "Its text isn't found");

    // Two places at one position, too many ways, a way to nowhere, and a door off the board.
    const size_t board0 = program.boardAt;
    CHECK(says(changed(board0 + 9, 0)) == "Its board isn't found");
    CHECK(says(changed(board0 + 2, 7)) == "Its board isn't found");
    CHECK(says(changed(board0 + 3, 192)) == "Its board isn't found");
    CHECK(says(changed(board0 + 5, 1)) == "Its board isn't found");
    CHECK(says(changed(board0 + 192 * 9 + 130 + 68 + 24 + 3, 4)) == "Its board isn't found");

    // No code that draws the pieces of 0x50 bytes.
    const auto code = std::ranges::search(program.file, std::initializer_list<uint8_t>{0xbb, 0x50, 0, 0xf7, 0xeb});
    CHECK(says(changed(size_t(code.begin() - program.file.begin()), 0xba)) ==
          "The board's small pictures aren't found");

    // Whatever byte is wrong, it's read or refused, never worse.
    for (size_t at = 0; at < program.file.size(); at += 13)
        says(changed(at, uint8_t(~program.file[at])));
}

} // namespace

static const test::Suite kSuite("cluemd.unit.program_data",
                                {
                                    {"text", [](const std::filesystem::path &) { testText(); }},
                                    {"board", [](const std::filesystem::path &) { testBoard(); }},
                                    {"pieces", [](const std::filesystem::path &) { testPieces(); }},
                                    {"pointers", [](const std::filesystem::path &) { testPointers(); }},
                                    {"CGA", [](const std::filesystem::path &) { testCga(); }},
                                    {"not found", [](const std::filesystem::path &) { testNotFound(); }},
                                });
