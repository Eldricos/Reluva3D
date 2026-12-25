// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu's unit tests: Part 1's saved games, written and read back.

#include "engines/paganitzu/formats/saves.h"
#include "engines/paganitzu/game/save_slots.h"
#include "engines/paganitzu/part1/rules.h"
#include "engines/paganitzu/part1/show.h"
#include "engines/paganitzu/part1/state.h"

#include "common/bytes.h"
#include "tests/engines/paganitzu/files.h"
#include "tests/support/test.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

using namespace reluva;
using namespace reluva::paganitzu;
using namespace reluva::paganitzu::part1;

namespace {

namespace thing = part1::thing;

constexpr size_t kWords = 815;
constexpr size_t kHeader = 7;

/** A game some way into room 8, with some of everything. */
struct Midway {
    Rooms rooms;
    State state;
    Show show;

    Midway() {
        std::vector<Room> all(9);
        all[8] = test::makeRoom({"A.kgp~~", "SO..p.#", "D..^..Z", "k.#...."});
        CHECK(!rooms.read(test::makeBsave(test::makeRooms(all))));
        state.roomNumber = 8;
        Rules rules(state, rooms, show, 1);
        rules.startRoom();
        play(rules);
        state.score = 123456;
        state.lives = 12;
        state.hair = Hair::kBald;
        state.wigCell = 60;
        state.dark = true;
    }

    static void play(Rules &rules) {
        rules.beginPass();
        for (const bool second : {false, true})
            if ((second ? rules.secondHalf(kStepLeft) : rules.firstHalf(kStepRight)) != Outcome::kGoesOn)
                return;
        rules.endPass();
    }
};

void testWriting() {
    const Midway game;
    const std::vector<uint8_t> file = game.state.save();
    CHECK(file.size() == kHeader + kWords * 2);
    const auto word = [&](size_t at) { return readLE16(&file[kHeader + at * 2]); };
    CHECK(word(1) == game.state.al && word(3) == 8 && word(7) == 6 && word(12) == 1 && word(776) == 2);
    CHECK(word(17 + size_t(game.state.al - 1)) == thing::kAlStands);
    // What the data viewer reads of it.
    SavedGame seen;
    CHECK(!readSavedGame(file, 1, seen));
    CHECK(seen.roomNumber == 8 && seen.player == game.state.al - 1 && seen.exit == 49 && seen.score == 123456);
}

void testReading() {
    const Midway game;
    const std::vector<uint8_t> file = game.state.save();
    State read;
    CHECK(!read.load(file));
    CHECK(read.save() == file);
    CHECK(read.lives == 12 && read.score == 123456 && read.hair == Hair::kBald && read.wigCell == 60 && read.dark);
    CHECK(read.creatureCount == 3 && read.creatures[0].kind == game.state.creatures[0].kind);
    CHECK(read.pads[0].first == game.state.pads[0].first && read.flowCount == 2 && read.keys == 2);

    State kept;
    kept.score = 5;
    CHECK(kept.load({}) && kept.load(std::span(file).first(file.size() - 2)));
    CHECK(kept.load(test::makeBsave(std::vector<uint8_t>(100))) && kept.score == 5);
}

// Whatever a word of the file holds, it's refused, or the game plays on.
void testDamaged() {
    const Midway game;
    const std::vector<uint8_t> good = game.state.save();
    Show show;
    for (size_t at = 0; at < kWords; ++at)
        for (const int value : {-32768, -1, 0, 1, 100, 193, 32767}) {
            std::vector<uint8_t> file = good;
            file[kHeader + at * 2] = uint8_t(value);
            file[kHeader + at * 2 + 1] = uint8_t(value >> 8);
            State state;
            if (state.load(file))
                continue;
            Rules rules(state, game.rooms, show, 1);
            rules.resume();
            for (int i = 0; i < 20 && !state.dead; ++i) {
                Midway::play(rules);
                rules.flow();
            }
            CHECK(state.al >= 1 && state.al <= kCells);
        }
}

void testSlots(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    const std::filesystem::path saves = tmp / "saves";
    std::filesystem::create_directories(game);
    std::filesystem::create_directories(saves);
    const SaveSlots slots(1, saves, game);
    State state;
    CHECK(!slots.find(1) && slots.load(1, state));

    // The original's own is read where it is, and never written over.
    State original;
    original.score = 111;
    CHECK(!SaveSlots(1, game, {}).save(1, original));
    CHECK(!slots.load(1, state) && state.score == 111);
    State ours;
    ours.score = 222;
    CHECK(!slots.save(1, ours));
    CHECK(!slots.load(1, state) && state.score == 222);
    CHECK(!SaveSlots(1, game, {}).load(1, state) && state.score == 111);
    CHECK(slots.fileName(5) == "P1_GAME5.SAV" && std::filesystem::exists(saves / "P1_GAME1.SAV"));

    std::ofstream(saves / slots.fileName(2)) << "something else";
    CHECK(slots.find(2) && slots.load(2, state) && state.score == 111);
}

} // namespace

static const reluva::test::Suite kSuite("paganitzu.unit.saved_games",
                                        {
                                            {"writing", [](const std::filesystem::path &) { testWriting(); }},
                                            {"reading", [](const std::filesystem::path &) { testReading(); }},
                                            {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                            {"slots", [](const std::filesystem::path &tmp) { testSlots(tmp); }},
                                        });
