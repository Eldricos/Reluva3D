// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: a mystery set up at each level, and a game's
// state saved, listed and loaded back, on clues and saves built here.
//
//   reluva-tests scoobydoo.unit.progress

#include "engines/scoobydoo/game/progress.h"

#include "common/stream.h"
#include "tests/support/test.h"

#include <algorithm>
#include <set>
#include <string>

using namespace reluva;
using namespace reluva::scoobydoo;

namespace {

namespace stdfs = std::filesystem;

// Six clues for each suspect, numbered suspect × 10 + 0 to 5: the first
// only at Spooky, the second only above it; and the treasure's.
std::vector<Clue> clues() {
    std::vector<Clue> out;
    for (uint32_t suspect = 0; suspect < 5; ++suspect)
        for (uint32_t n = 0; n < 6; ++n) {
            Clue c;
            c.id = suspect * 10 + n;
            c.suspect = suspect;
            c.levels = n == 0 ? 1 : n == 1 ? 2 : 0;
            out.push_back(c);
        }
    Clue treasure;
    treasure.id = 8;
    treasure.suspect = 5;
    out.push_back(treasure);
    return out;
}

void testMystery(const stdfs::path &) {
    for (int32_t level = 0; level < 3; ++level)
        for (uint32_t seed = 1; seed <= 20; ++seed) {
            ScenePlayer game;
            game.setVariable(kLevel, level);
            setUpMystery(game, clues(), std::nullopt, seed);
            const int32_t culprit = game.variable(kCulprit);
            CHECK(culprit >= 0 && culprit < 5);
            CHECK(game.variable(8) == 5 && game.variable(kFinalClue) == 8);
            std::set<int32_t> given;
            int theirs = 0;
            for (uint32_t v = kFirstClue; v < kFirstClue + 5; ++v) {
                const int32_t id = game.variable(v);
                given.insert(id);
                theirs += id / 10 == culprit;
                // Kept to its level, and never the treasure's.
                CHECK(id % 10 != (level == 0 ? 1 : 0) && id != 8);
            }
            CHECK(given.size() == 5);
            CHECK(theirs == (level == 0 ? 4 : 3));
            // The flagstones taken away, and one of the rest marked.
            const int32_t gone1 = game.variable(16);
            const int32_t gone2 = game.variable(17);
            CHECK(gone1 == (level == 0 ? 3 : level == 1 ? 4 : 5) && gone2 == (level == 0 ? 4 : 5));
            const int32_t marked = game.variable(kMarkedFlagstone);
            CHECK(marked >= 0 && marked < 4 && marked != gone1 && marked != gone2);
            CHECK(game.variable(kPyramidSnacksNeeded) == level + 2 && game.variable(kSnacksNeeded) == level + 2);
        }
    // Scooby.ini's culprit, and the same draws for the same seed.
    ScenePlayer a;
    ScenePlayer b;
    setUpMystery(a, clues(), 3, 7);
    setUpMystery(b, clues(), 3, 7);
    CHECK(a.variable(kCulprit) == 3);
    for (uint32_t v = 0; v < 26; ++v)
        CHECK(a.variable(v) == b.variable(v));
}

void testSaveAndLoad(const stdfs::path &tmp) {
    const ScriptFile none;
    ScenePlayer game;
    std::set<uint32_t> seen;
    CHECK(!loadGame(none, newSavedGame("fred"), game, seen));
    CHECK(game.variable(kSnacks) == 1 && game.variable(kScene) == 12 && seen.empty());
    game.setFlag(87, true);
    game.setItem(4, true);
    game.setItem(7, true);
    game.setVariable(kScene, 21);
    seen = {12, 21};
    SavedGame save;
    CHECK(!saveGame(none, game, "fred", seen, save));
    CHECK(save.name == "fred" && save.flags[87] == 1 && save.items == std::vector<uint32_t>({4, 7}));
    CHECK(save.scenesSeen[12] == 1 && save.scenesSeen[21] == 1 && save.scenesSeen[13] == 0);
    CHECK(save.hieroglyphs == std::vector<int32_t>(5, -1));

    // Into another game, in place of all it had.
    ScenePlayer other;
    other.setFlag(3, true);
    other.setItem(9, true);
    other.setVariable(kSnacks, 5);
    std::set<uint32_t> otherSeen = {33};
    CHECK(!loadGame(none, save, other, otherSeen));
    CHECK(other.flag(87) && !other.flag(3) && other.items() == std::vector<uint32_t>({4, 7}));
    CHECK(other.variable(kSnacks) == 1 && other.variable(kScene) == 21 && otherSeen == seen);

    // Listed from the folder by name, with the place each goes back to.
    const stdfs::path folder = saveFolder(tmp);
    CHECK(folder == tmp / "My Documents" / "The Learning Company" / "Jinx At The Sphinx");
    stdfs::create_directories(folder);
    std::vector<uint8_t> bytes;
    CHECK(!writeSavedGame(save, bytes));
    CHECK(writeFile(savePath(folder, "fred"), bytes));
    CHECK(!writeSavedGame(newSavedGame("bob"), bytes));
    CHECK(writeFile(savePath(folder, "bob"), bytes));
    CHECK(writeFile(folder / "broken.sav", {1, 2, 3}));
    CHECK(writeFile(folder / "notes.txt", bytes));
    const std::vector<SavedPlayer> players = savedPlayers(folder);
    CHECK(players.size() == 2 && players[0].name == "bob" && players[0].place == 12 && players[1].name == "fred" &&
          players[1].place == 21);
    CHECK(savedPlayers(tmp / "none").empty());
}

} // namespace

static const reluva::test::Suite kSuite("scoobydoo.unit.progress",
                                        {
                                            {"mystery", [](const stdfs::path &tmp) { testMystery(tmp); }},
                                            {"save and load", [](const stdfs::path &tmp) { testSaveAndLoad(tmp); }},
                                        });
