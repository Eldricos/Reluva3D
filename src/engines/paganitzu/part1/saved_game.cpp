// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Part 1's saved games, every variable known
// (docs/engines/paganitzu/formats/saves.md).

#include "engines/paganitzu/formats/saved_words.h"
#include "engines/paganitzu/part1/state.h"

#include <algorithm>
#include <cstddef>

namespace reluva::paganitzu::part1 {

namespace {

constexpr size_t kWords = 815;
constexpr uint16_t kSegment = 0x1f9f;

// Where the variables are, in words from the first. A list's is its number 1's.
constexpr size_t kAlAt = 1;
constexpr size_t kExitAt = 2;
constexpr size_t kRoomNumberAt = 3;
constexpr size_t kCreatureCountAt = 5;
constexpr size_t kScoreAt = 7;
constexpr size_t kRoomDigitsAt = 14;
constexpr size_t kCellsAt = 17;
constexpr size_t kWigCellAt = 209;
constexpr size_t kHairAt = 210;
constexpr size_t kCreatureCellsAt = 245;
constexpr size_t kSidesAt = 261;
constexpr size_t kWaysAt = 277;
constexpr size_t kKindsAt = 293;
constexpr size_t kHalfWayAt = 309;
constexpr size_t kSpearsRisingAt = 325;
constexpr size_t kSpearsAt = 338;
constexpr size_t kGemsAt = 351;
constexpr size_t kWatersAt = 544;
constexpr size_t kDarkAt = 736;
constexpr size_t kBonusDigitsAt = 738;
constexpr size_t kKeysAt = 742;
constexpr size_t kLivesAt = 776;
constexpr size_t kFirstPadsAt = 779;
constexpr size_t kSecondPadsAt = 792;
constexpr size_t kGemCountAt = 804;
constexpr size_t kWaterCountAt = 805;
constexpr size_t kBonusAt = 806;
constexpr size_t kAlStateAt = 807;
constexpr size_t kWaterShownAt = 808;
constexpr size_t kHintStageAt = 810;
constexpr size_t kLooksRightAt = 811;
constexpr size_t kStepAt = 812;
constexpr size_t kInscriptionStageAt = 813;
constexpr size_t kPassesAt = 814;

// Al's state, as the program numbers it.
constexpr int kMoved = 1;
constexpr int kDead = 100;

constexpr int kScoreDigits = 6;
constexpr int kBonusDigits = 3;
constexpr int kTwoDigits = 2;

} // namespace

std::vector<uint8_t> State::save() const {
    SavedWords words(kWords);
    words.put(kAlAt, al);
    words.put(kExitAt, exit);
    words.put(kRoomNumberAt, roomNumber);
    words.putDigits(kRoomDigitsAt, kTwoDigits, roomNumber);
    words.putDigits(kScoreAt, kScoreDigits, score);
    words.putDigits(kLivesAt, kTwoDigits, std::max(lives, 0));
    words.putDigits(kBonusDigitsAt, kBonusDigits, bonus);
    words.put(kBonusAt, bonus);
    words.putDigits(kKeysAt, kTwoDigits, std::max(keys, 0));
    words.putList(kCellsAt, room());
    words.put(kCellsAt + size_t(al - 1), thing::kAlStands); // dead or not (0x1590)

    words.put(kCreatureCountAt, creatureCount);
    for (size_t i = 0; i < creatures.size(); ++i) {
        const Creature &creature = creatures.at(i);
        words.put(kCreatureCellsAt + i, creature.cell);
        words.put(kSidesAt + i, creature.side);
        words.put(kWaysAt + i, creature.way);
        words.put(kKindsAt + i, int(creature.kind));
        words.put(kHalfWayAt + i, creature.halfWay);
        if (i < kMostSpikes) {
            words.put(kSpearsRisingAt + i, creature.spearRising);
            words.put(kSpearsAt + i, creature.spear);
        }
    }
    words.put(kGemCountAt, gemCount);
    words.putList(kGemsAt, gems);
    words.put(kWaterCountAt, flowCount);
    words.putList(kWatersAt, flows);
    words.putList(kWaterShownAt, flowShown);
    for (size_t i = 0; i < pads.size(); ++i) {
        words.put(kFirstPadsAt + i, pads.at(i).first);
        words.put(kSecondPadsAt + i, pads.at(i).second);
    }

    words.put(kHairAt, int(hair));
    words.put(kWigCellAt, wigCell);
    words.put(kDarkAt, dark);
    words.put(kAlStateAt, dead ? kDead : moved ? kMoved : 0);
    words.put(kLooksRightAt, looksRight);
    words.put(kStepAt, step);
    words.put(kHintStageAt, hintStage);
    words.put(kInscriptionStageAt, inscriptionStage);
    words.put(kPassesAt, passes);
    return words.write(kSegment);
}

Error State::load(std::span<const uint8_t> file) {
    SavedWords words(kWords);
    if (Error err = words.read(file))
        return err;
    const auto count = [&](size_t at, size_t most) { return std::clamp(words.get(at), 0, int(most)); };

    State state;
    state.al = words.get(kAlAt);
    state.exit = words.get(kExitAt);
    if (!isCell(state.al) || !isCell(state.exit))
        return Error::fail("has something outside the room");
    state.roomNumber = words.get(kRoomNumberAt);
    state.score = words.digits(kScoreAt, kScoreDigits);
    state.lives = words.digits(kLivesAt, kTwoDigits);
    state.bonus = std::max(words.get(kBonusAt), 0);
    state.keys = words.digits(kKeysAt, kTwoDigits);
    Room cells;
    words.getList(kCellsAt, cells);
    state.setRoom(cells);

    state.creatureCount = count(kCreatureCountAt, state.creatures.size());
    for (size_t i = 0; i < state.creatures.size(); ++i) {
        Creature &creature = state.creatures.at(i);
        creature.cell = words.get(kCreatureCellsAt + i);
        creature.side = words.get(kSidesAt + i);
        creature.way = words.get(kWaysAt + i);
        switch (const auto kind = Creature::Kind(uint8_t(words.get(kKindsAt + i)))) {
        case Creature::Kind::kNone:
        case Creature::Kind::kSpider:
        case Creature::Kind::kSnake:
        case Creature::Kind::kSpikes:
            creature.kind = isCell(creature.cell) ? kind : Creature::Kind::kNone;
            break;
        }
        creature.halfWay = words.get(kHalfWayAt + i) == 1;
        if (i < kMostSpikes) {
            creature.spearRising = words.get(kSpearsRisingAt + i) != 0;
            creature.spear = words.get(kSpearsAt + i);
        }
    }
    state.gemCount = count(kGemCountAt, state.gems.size());
    words.getList(kGemsAt, state.gems);
    state.flowCount = count(kWaterCountAt, state.flows.size());
    words.getList(kWatersAt, state.flows);
    words.getList(kWaterShownAt, state.flowShown);
    for (size_t i = 0; i < state.pads.size(); ++i)
        state.pads.at(i) = {words.get(kFirstPadsAt + i), words.get(kSecondPadsAt + i)};

    state.hair = Hair(std::clamp(words.get(kHairAt), 0, int(Hair::kBald)));
    state.wigCell = isCell(words.get(kWigCellAt)) ? words.get(kWigCellAt) : 0;
    state.dark = words.get(kDarkAt) == 1;
    state.moved = words.get(kAlStateAt) == kMoved;
    state.dead = words.get(kAlStateAt) == kDead;
    state.looksRight = words.get(kLooksRightAt) != 0;
    state.step = words.get(kStepAt);
    state.hintStage = words.get(kHintStageAt);
    state.inscriptionStage = words.get(kInscriptionStageAt);
    state.passes = words.get(kPassesAt);
    *this = state;
    return Error::success();
}

} // namespace reluva::paganitzu::part1
