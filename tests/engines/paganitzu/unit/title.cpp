// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu's unit tests: what Part 1's title needs, its texts, its table of
// scores and the ways its pictures appear.

#include "engines/paganitzu/formats/program.h"
#include "engines/paganitzu/formats/saves.h"
#include "engines/paganitzu/game/score_table.h"
#include "engines/paganitzu/render/reveal.h"

#include "tests/engines/paganitzu/files.h"
#include "tests/support/test.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::paganitzu;

namespace {

const std::array<std::string, 5> kFirstPlayers{"P", "Q", "R", "S", "T"};
const char *const kFileName = "P1_HIGH.SCO";

void testTexts() {
    TitleTexts texts;
    const std::vector<uint8_t> program = test::makeProgram1();
    CHECK(!texts.read(1, program));
    CHECK(texts.pressEnter == std::string(13, 'O') && texts.yourScore == std::string(15, 'U'));
    CHECK(texts.bestPlayers[0] == std::string(13, 'P') && texts.bestPlayers[4] == std::string(5, 'T'));
    CHECK(texts.read(1, std::span(program).first(0x500)));
    CHECK(texts.pressEnter.empty() && texts.bestPlayers[0].empty());
}

void testScoreTable(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    const std::filesystem::path saves = tmp / "saves";
    std::filesystem::create_directories(game);
    std::filesystem::create_directories(saves);
    ScoreTable table(1, saves, game);
    table.load(kFirstPlayers);
    CHECK(table.scores()[0] == HighScore("P", 5555) && table.scores()[4] == HighScore("T", 1111));
    CHECK(!table.takes(1111) && table.takes(1112) && !std::filesystem::exists(saves / kFileName));

    // Below an equal one, and what's last goes.
    CHECK(!table.add("SAME", 4444));
    CHECK(table.scores()[1].name == "Q" && table.scores()[2] == HighScore("SAME", 4444));
    CHECK(table.scores()[4].name == "S" && !table.takes(2222));
    CHECK(!table.add("", 60000));
    CHECK(table.scores()[0] == HighScore("", 60000) && table.scores()[1].name == "P");
    ScoreTable again(1, saves, game);
    again.load(kFirstPlayers);
    CHECK(again.scores() == table.scores());

    // The original's own, till there's one here that can be read; it's never written to.
    std::ofstream(game / kFileName, std::ios::binary) << "A\r\nB\r\nC\r\nD\r\nE\r\n 5 \r\n 4 \r\n 3 \r\n 2 \r\n 1 \r\n";
    again.load(kFirstPlayers);
    CHECK(again.scores()[0].score == 60000);
    std::ofstream(saves / kFileName) << "damaged";
    again.load(kFirstPlayers);
    CHECK(again.scores()[0] == HighScore("A", 5));
    CHECK(!again.add("Z", 9));
    ScoreTable originals(1, {}, game);
    originals.load(kFirstPlayers);
    CHECK(originals.scores()[0] == HighScore("A", 5));
    again.load(kFirstPlayers);
    CHECK(again.scores()[0] == HighScore("Z", 9) && again.scores()[4] == HighScore("D", 2));
}

/** How often each pixel of a picture is drawn where it belongs in the end, by its pieces. */
void checkWhole(const std::vector<RevealPiece> &pieces, int width, int height) {
    std::vector<Point> shown(size_t(width * height), Point(-1, -1));
    for (const auto &[part, at] : pieces) {
        CHECK(part.left >= 0 && part.top >= 0 && part.right <= width && part.bottom <= height);
        for (int y = 0; y < part.height(); ++y)
            for (int x = 0; x < part.width(); ++x)
                if (at.x + x < width && at.y + y < height)
                    shown.at(size_t((at.y + y) * width + at.x + x)) = {part.left + x, part.top + y};
    }
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            CHECK(shown.at(size_t(y * width + x)) == Point(x, y));
}

void testReveals() {
    std::mt19937 random(1);
    for (const auto &[width, height] : {std::pair{320, 192}, std::pair{239, 64}, std::pair{16, 80}, std::pair{5, 3}})
        for (const Reveal way : {Reveal::kFromRight, Reveal::kSpiral, Reveal::kScattered})
            for (const int grain : {8, 16}) {
                const std::vector<RevealPiece> pieces = revealPieces(way, width, height, grain, random);
                checkWhole(pieces, width, height);
                if (way != Reveal::kFromRight)
                    CHECK(int(pieces.size()) == ((width + grain - 1) / grain) * ((height + grain - 1) / grain));
            }
    // Its left edge comes in at the right one.
    const std::vector<RevealPiece> slide = revealPieces(Reveal::kFromRight, 20, 4, 8, random);
    CHECK(slide.size() == 3 && slide[0].part.width() == 8 && slide[0].at == Point(12, 0) && slide[2].at == Point());
    // The middle first, and the edges last.
    const std::vector<RevealPiece> spiral = revealPieces(Reveal::kSpiral, 40, 24, 8, random);
    CHECK(spiral.front().at.y == 8 && spiral.back().at == Point(0, 0));
    for (const Reveal way : {Reveal::kSpiral, Reveal::kScattered})
        CHECK(revealPieces(way, 0, 0, 8, random).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("paganitzu.unit.title", {
                                       {"texts", [](const std::filesystem::path &) { testTexts(); }},
                                       {"score table", [](const std::filesystem::path &tmp) { testScoreTable(tmp); }},
                                       {"reveals", [](const std::filesystem::path &) { testReveals(); }},
                                   });
