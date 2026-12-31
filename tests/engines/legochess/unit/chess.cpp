// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The puzzles, the opening book and the saved games, on files built here.

#include "engines/legochess/formats/chess.h"
#include "tests/engines/legochess/unit/bytes.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::legochess;
using legochess_test::Bytes;

void testPuzzles() {
    // The first: a white pawn on e2 that may go to e4, all else "PM_Sideways"; the rest unused.
    Bytes b;
    b.data.assign(32, 0);
    b.data[52 / 2] = 0x10;
    b.u8({1, 0, 4, 6, 1, 4, 6});
    for (int square = 0; square < 64; square++)
        b.u8({square == 36 ? 0 : 1});
    b.data.resize(b.data.size() + size_t(127) * 37, 0);
    std::vector<Puzzle> puzzles;
    CHECK(!parsePuzzles(b.data, puzzles) && puzzles.size() == 128);
    const Puzzle &first = puzzles[0];
    CHECK(first.kind == Puzzle::Kind::kOnePiece && !first.black && first.x == 4 && first.y == 6);
    CHECK(Puzzle::pieceLetter(first.board[52]) == 'P' && Puzzle::pieceLetter(first.board[53]) == '.');
    CHECK(first.answers.size() == 1 && first.answers[0].right() == 1 && first.answers[0].squares[36] == 0);
    CHECK(squareName(36) == "e4" && squareName(0) == "a8" && squareName(63) == "h1");
    CHECK(puzzleHint(1) == std::string("PM_Sideways") && !puzzleHint(255));
    CHECK(puzzles[127].kind == Puzzle::Kind::kUnused);
    CHECK(Puzzle::pieceLetter(5) == 'K' && Puzzle::pieceLetter(14) == 'q');

    test::eachDamaged(b.data, 200, [&](const std::vector<uint8_t> &damaged) { (void)parsePuzzles(damaged, puzzles); });
    b.u8({0});
    CHECK(parsePuzzles(b.data, puzzles)); // more than its puzzles
    b.data.resize(100);
    CHECK(parsePuzzles(b.data, puzzles));
}

void testBook() {
    // e2e4, its answer e7e5, and d2d4 instead of it.
    Bytes b;
    b.u8({52, 36}).u16({27, 1, 1, 2});
    b.u8({12, 28}).u16({-5, 0, 0xffff, 0xffff});
    b.u8({51, 35}).u16({20, 0, 0xffff, 0xffff});
    OpeningBook book;
    CHECK(!book.parse(b.data) && book.moves.size() == 3);
    CHECK(book.moves[0].name() == "e2e4" && book.moves[0].reply == 1 && book.moves[0].next == 2);
    CHECK(book.moves[1].score == -5 && book.moves[1].reply == OpeningBook::kNone);
    test::eachDamaged(b.data, 400, [&](const std::vector<uint8_t> &damaged) { (void)book.parse(damaged); });
    std::vector<uint8_t> bad = b.data;
    bad[16] = 0; // e7e5's answer is e2e4
    bad[17] = 0;
    CHECK(book.parse(bad));
    bad = b.data;
    bad[0] = 64;
    CHECK(book.parse(bad));
    b.data.pop_back();
    CHECK(book.parse(b.data));
}

void testSavedGames() {
    constexpr size_t kPlace = 0x4a94;
    std::vector<uint8_t> file(10 * kPlace, 0xff);
    Bytes game;
    game.text("ada", 0x2a).u8({53, 45, 12, 0, 0, 0, 0, 0, 12, 28, 12, 0, 0, 0, 0, 0});
    std::copy(game.data.begin(), game.data.end(), file.begin() + kPlace);
    const std::vector<uint8_t> counts = Bytes().u32({2, 0}).data;
    std::copy(counts.begin(), counts.end(), file.begin() + kPlace + 0x402c);
    std::vector<SavedGame> games;
    CHECK(!parseSavedGames(file, games) && games.size() == 10);
    CHECK(!games[0].used && games[1].used && games[1].name == "ada" && games[1].moves.size() == 2);
    CHECK(squareName(games[1].moves[0].to) == "f3" && games[1].moves[1].taken == 12);
    file[kPlace + 0x402d] = 0x40; // more moves than there's room for
    CHECK(parseSavedGames(file, games));
    file.pop_back();
    CHECK(parseSavedGames(file, games));
}

} // namespace

static const reluva::test::Suite kSuite("legochess.unit.chess",
                                        {
                                            {"puzzles", [](const std::filesystem::path &) { testPuzzles(); }},
                                            {"book", [](const std::filesystem::path &) { testBook(); }},
                                            {"saves", [](const std::filesystem::path &) { testSavedGames(); }},
                                        });
