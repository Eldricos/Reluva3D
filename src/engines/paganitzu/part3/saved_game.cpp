// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Part 3's saved games, every variable known
// (docs/engines/paganitzu/formats/saves.md).

#include "engines/paganitzu/formats/saved_words.h"
#include "engines/paganitzu/part3/state.h"

#include <algorithm>
#include <cstddef>

namespace reluva::paganitzu::part3 {

namespace {

constexpr size_t kWords = 1487;
constexpr uint16_t kSegment = 0x2227;

// Where the variables are, in words from the first. A list's is its number 1's.
constexpr size_t kAlAt = 1;
constexpr size_t kExitAt = 2;
constexpr size_t kRoomNumberAt = 3;
constexpr size_t kCreatureCountAt = 5;
constexpr size_t kScoreAt = 7;
constexpr size_t kLivesAt = 14;
constexpr size_t kRoomDigitsAt = 17;
constexpr size_t kCellsAt = 20;
constexpr size_t kCreatureCellsAt = 246;
constexpr size_t kSidesAt = 262;
constexpr size_t kWaysAt = 278;
constexpr size_t kKindsAt = 294;
constexpr size_t kHalfWayAt = 310;
constexpr size_t kGemsAt = 326;
constexpr size_t kFlowsAt = 519;
constexpr size_t kBonusDigitsAt = 712;
constexpr size_t kKeysAt = 716;
constexpr size_t kGemCountAt = 724;
constexpr size_t kFlowCountAt = 725;
constexpr size_t kStatueCountAt = 726;
constexpr size_t kOneWayCountAt = 727;
constexpr size_t kBonusAt = 728;
constexpr size_t kAlStateAt = 729;
constexpr size_t kFlowShownAt = 730;
constexpr size_t kEventAt = 732;
constexpr size_t kLooksRightAt = 733;
constexpr size_t kStepAt = 734;
constexpr size_t kPlacesAt = 736; // on the screen, a column and a row for each of the last three, 16 words apart
constexpr size_t kTailsAt = 832;
constexpr size_t kStatuesAt = 880;
constexpr size_t kOneWaysAt = 1073;
constexpr size_t kOneWaysWaysAt = 1266;
constexpr size_t kWorldAt = 1458;
constexpr size_t kRedBallAt = 1459;
constexpr size_t kBlueBallAt = 1460;
constexpr size_t kCurseAt = 1461;
constexpr size_t kCurseCountAt = 1462;
constexpr size_t kBlocksAt = 1465;
constexpr size_t kOldBlocksAt = 1476;
constexpr size_t kPassesAt = 1486;

constexpr size_t kBetweenLists = 16;
constexpr int kDead = 100; // Al's state, as the program numbers it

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
    words.put(kCellsAt + size_t(al - 1), paganitzu::thing::kAlStands);

    words.put(kCreatureCountAt, creatureCount);
    for (size_t i = 0; i < creatures.size(); ++i) {
        const Creature &creature = creatures.at(i);
        words.put(kCreatureCellsAt + i, creature.cell);
        words.put(kSidesAt + i, creature.side);
        words.put(kWaysAt + i, creature.way);
        words.put(kKindsAt + i, int(creature.kind));
        words.put(kHalfWayAt + i, creature.halfWay);
        for (size_t j = 0; j < creature.was.size(); ++j) {
            const int was = creature.was.at(j);
            const size_t at = kPlacesAt + i + j * 2 * kBetweenLists;
            words.put(at, was ? kRoomLeft + columnOf(was) * kCellSize : 0);
            words.put(at + kBetweenLists, was ? rowOf(was) * kCellSize : 0);
            words.put(kTailsAt + i + j * kBetweenLists, creature.tail.at(j));
        }
    }
    words.put(kGemCountAt, gemCount);
    words.putList(kGemsAt, gems);
    words.put(kFlowCountAt, flowCount);
    words.putList(kFlowsAt, flows);
    words.putList(kFlowShownAt, flowShown);
    words.put(kStatueCountAt, statueCount);
    words.putList(kStatuesAt, statues);
    words.put(kOneWayCountAt, oneWayCount);
    for (size_t i = 0; i < oneWays.size(); ++i) {
        words.put(kOneWaysAt + i, oneWays.at(i).cell);
        words.put(kOneWaysWaysAt + i, oneWays.at(i).way);
    }

    words.put(kWorldAt, int(world));
    words.put(kEventAt, event);
    words.put(kRedBallAt, hasRedBall);
    words.put(kBlueBallAt, hasBlueBall);
    words.put(kCurseAt, int(curse));
    words.put(kCurseCountAt, curseCount);
    words.putList(kBlocksAt, blocks);
    words.putList(kOldBlocksAt, oldBlocks);
    words.put(kAlStateAt, dead ? kDead : 0);
    words.put(kLooksRightAt, looksRight);
    words.put(kStepAt, step);
    words.put(kPassesAt, passes);
    return words.write(kSegment);
}

Error State::load(std::span<const uint8_t> file) {
    SavedWords words(kWords);
    if (Error err = words.read(file))
        return err;
    const auto count = [&](size_t at, size_t most) { return std::clamp(words.get(at), 0, int(most)); };
    const auto cellAt = [&](size_t at) { return isCell(words.get(at)) ? words.get(at) : 0; };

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
        case Creature::Kind::kWorm:
        case Creature::Kind::kShooter:
        case Creature::Kind::kDevil:
        case Creature::Kind::kStuckWorm:
            creature.kind = isCell(creature.cell) ? kind : Creature::Kind::kNone;
            break;
        }
        creature.halfWay = words.get(kHalfWayAt + i) == 1;
        for (size_t j = 0; j < creature.was.size(); ++j) {
            const size_t at = kPlacesAt + i + j * 2 * kBetweenLists;
            const int column = (words.get(at) - kRoomLeft) / kCellSize;
            const int row = words.get(at + kBetweenLists) / kCellSize;
            const int cell = row * kRoomColumns + column + 1;
            creature.was.at(j) = words.get(at) && column >= 0 && column < kRoomColumns && isCell(cell) ? cell : 0;
            creature.tail.at(j) = cellAt(kTailsAt + i + j * kBetweenLists);
        }
    }
    state.gemCount = count(kGemCountAt, state.gems.size());
    words.getList(kGemsAt, state.gems);
    state.flowCount = count(kFlowCountAt, state.flows.size());
    words.getList(kFlowsAt, state.flows);
    words.getList(kFlowShownAt, state.flowShown);
    state.statueCount = count(kStatueCountAt, state.statues.size());
    words.getList(kStatuesAt, state.statues);
    state.oneWayCount = count(kOneWayCountAt, state.oneWays.size());
    for (size_t i = 0; i < state.oneWays.size(); ++i)
        state.oneWays.at(i) = {words.get(kOneWaysAt + i), words.get(kOneWaysWaysAt + i)};

    state.world = World(count(kWorldAt, size_t(World::kWon)));
    state.event = words.get(kEventAt);
    state.hasRedBall = words.get(kRedBallAt) != 0;
    state.hasBlueBall = words.get(kBlueBallAt) != 0;
    state.curse = Curse(count(kCurseAt, size_t(Curse::kStruckToo)));
    state.curseCount = words.get(kCurseCountAt);
    for (size_t i = 0; i < kMovingBlocks; ++i) {
        state.blocks.at(i) = cellAt(kBlocksAt + i);
        state.oldBlocks.at(i) = cellAt(kOldBlocksAt + i);
    }
    state.dead = words.get(kAlStateAt) == kDead;
    state.looksRight = words.get(kLooksRightAt) != 0;
    state.step = words.get(kStepAt);
    state.passes = words.get(kPassesAt);
    *this = state;
    return Error::success();
}

} // namespace reluva::paganitzu::part3
