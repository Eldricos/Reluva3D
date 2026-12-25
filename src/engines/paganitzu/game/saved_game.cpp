// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/game/saved_game.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/save_replace.h"
#include "common/stream.h"
#include "engines/paganitzu/formats/bsave.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace reluva::paganitzu {

namespace {

constexpr size_t kWords = 815;
using Words = std::array<int16_t, kWords>;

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

// Where BASIC says the memory came from; the original puts it at its own address all the same.
constexpr uint8_t kBsaveMark = 0xfd;
constexpr uint16_t kSegment = 0x1f9f;
constexpr uint16_t kOffset = 0x3618;

/** A number as the program keeps it: a digit to a word, the ones first. */
///@{
void putDigits(Words &words, size_t at, int count, int number) {
    for (int i = 0; i < count; ++i, number /= 10)
        words.at(at + size_t(i)) = int16_t(number % 10);
}

int digits(const Words &words, size_t at, int count) {
    int number = 0;
    for (int i = count; i-- > 0;)
        number = number * 10 + words.at(at + size_t(i));
    return number;
}
///@}

bool isCell(int number) {
    return number >= 1 && number <= kCells;
}

} // namespace

std::vector<uint8_t> writeState(const State &state) {
    Words words{};
    const auto put = [&](size_t at, int value) { words.at(at) = int16_t(value); };
    put(kAlAt, state.al);
    put(kExitAt, state.exit);
    put(kRoomNumberAt, state.roomNumber);
    putDigits(words, kRoomDigitsAt, kTwoDigits, state.roomNumber);
    putDigits(words, kScoreAt, kScoreDigits, state.score);
    putDigits(words, kLivesAt, kTwoDigits, std::max(state.lives, 0));
    putDigits(words, kBonusDigitsAt, kBonusDigits, state.bonus);
    put(kBonusAt, state.bonus);
    putDigits(words, kKeysAt, kTwoDigits, std::max(state.keys, 0));
    std::ranges::copy(state.room(), words.begin() + kCellsAt);
    put(kCellsAt + size_t(state.al - 1), thing::kAlStands); // dead or not (0x1590)

    put(kCreatureCountAt, state.creatureCount);
    for (size_t i = 0; i < state.creatures.size(); ++i) {
        const Creature &creature = state.creatures.at(i);
        put(kCreatureCellsAt + i, creature.cell);
        put(kSidesAt + i, creature.side);
        put(kWaysAt + i, creature.way);
        put(kKindsAt + i, int(creature.kind));
        put(kHalfWayAt + i, creature.halfWay);
        if (i < State::kMostSpikes) {
            put(kSpearsRisingAt + i, creature.spearRising);
            put(kSpearsAt + i, creature.spear);
        }
    }
    put(kGemCountAt, state.gemCount);
    std::ranges::copy(state.gems, words.begin() + kGemsAt);
    put(kWaterCountAt, state.waterCount);
    std::ranges::copy(state.waters, words.begin() + kWatersAt);
    std::ranges::copy(state.waterShown, words.begin() + kWaterShownAt);
    for (size_t i = 0; i < state.pads.size(); ++i) {
        put(kFirstPadsAt + i, state.pads.at(i).first);
        put(kSecondPadsAt + i, state.pads.at(i).second);
    }

    put(kHairAt, int(state.hair));
    put(kWigCellAt, state.wigCell);
    put(kDarkAt, state.dark);
    put(kAlStateAt, state.dead ? kDead : state.moved ? kMoved : 0);
    put(kLooksRightAt, state.looksRight);
    put(kStepAt, state.step);
    put(kHintStageAt, state.hintStage);
    put(kInscriptionStageAt, state.inscriptionStage);
    put(kPassesAt, state.passes);

    std::vector<uint8_t> file{kBsaveMark};
    const auto add16 = [&](uint16_t value) {
        file.push_back(uint8_t(value));
        file.push_back(uint8_t(value >> 8));
    };
    add16(kSegment);
    add16(kOffset);
    add16(uint16_t(kWords * 2));
    for (const int16_t word : words)
        add16(uint16_t(word));
    return file;
}

Error readState(std::span<const uint8_t> file, State &out) {
    std::vector<uint8_t> data;
    if (Error err = readBsave(file, data))
        return err;
    if (data.size() != kWords * 2)
        return Error::fail("isn't a saved game of Part 1");
    Words words{};
    for (size_t i = 0; i < words.size(); ++i)
        words.at(i) = int16_t(readLE16(&data[i * 2]));
    const auto get = [&](size_t at) { return int(words.at(at)); };
    const auto count = [&](size_t at, size_t most) { return std::clamp(get(at), 0, int(most)); };

    State state;
    state.al = get(kAlAt);
    state.exit = get(kExitAt);
    if (!isCell(state.al) || !isCell(state.exit))
        return Error::fail("has something outside the room");
    state.roomNumber = get(kRoomNumberAt);
    state.score = digits(words, kScoreAt, kScoreDigits);
    state.lives = digits(words, kLivesAt, kTwoDigits);
    state.bonus = std::max(get(kBonusAt), 0);
    state.keys = digits(words, kKeysAt, kTwoDigits);
    for (int cell = 1; cell <= kCells; ++cell)
        state.setCell(cell, uint16_t(get(kCellsAt + size_t(cell - 1))));

    state.creatureCount = count(kCreatureCountAt, state.creatures.size());
    for (size_t i = 0; i < state.creatures.size(); ++i) {
        Creature &creature = state.creatures.at(i);
        creature.cell = get(kCreatureCellsAt + i);
        creature.side = get(kSidesAt + i);
        creature.way = get(kWaysAt + i);
        switch (const auto kind = Creature::Kind(uint8_t(get(kKindsAt + i)))) {
        case Creature::Kind::kNone:
        case Creature::Kind::kSpider:
        case Creature::Kind::kSnake:
        case Creature::Kind::kSpikes:
            creature.kind = isCell(creature.cell) ? kind : Creature::Kind::kNone;
            break;
        }
        creature.halfWay = get(kHalfWayAt + i) == 1;
        if (i < State::kMostSpikes) {
            creature.spearRising = get(kSpearsRisingAt + i) != 0;
            creature.spear = get(kSpearsAt + i);
        }
    }
    state.gemCount = count(kGemCountAt, state.gems.size());
    std::copy_n(words.begin() + kGemsAt, state.gems.size(), state.gems.begin());
    state.waterCount = count(kWaterCountAt, state.waters.size());
    std::copy_n(words.begin() + kWatersAt, state.waters.size(), state.waters.begin());
    std::copy_n(words.begin() + kWaterShownAt, state.waterShown.size(), state.waterShown.begin());
    for (size_t i = 0; i < state.pads.size(); ++i)
        state.pads.at(i) = {get(kFirstPadsAt + i), get(kSecondPadsAt + i)};

    state.hair = Hair(std::clamp(get(kHairAt), 0, int(Hair::kBald)));
    state.wigCell = isCell(get(kWigCellAt)) ? get(kWigCellAt) : 0;
    state.dark = get(kDarkAt) == 1;
    state.moved = get(kAlStateAt) == kMoved;
    state.dead = get(kAlStateAt) == kDead;
    state.looksRight = get(kLooksRightAt) != 0;
    state.step = get(kStepAt);
    state.hintStage = get(kHintStageAt);
    state.inscriptionStage = get(kInscriptionStageAt);
    state.passes = get(kPassesAt);
    out = state;
    return Error::success();
}

std::string SaveSlots::fileName(int slot) {
    return "P1_GAME" + std::to_string(slot) + ".SAV";
}

std::optional<std::filesystem::path> SaveSlots::find(int slot) const {
    for (const std::filesystem::path &folder : {_saves, _game})
        if (!folder.empty())
            if (auto file = fs::findFile(folder, fileName(slot)))
                return file;
    return std::nullopt;
}

Error SaveSlots::load(int slot, State &out) const {
    const auto file = find(slot);
    std::vector<uint8_t> data;
    if (!file || !readFile(*file, data))
        return Error::fail(fileName(slot) + " can't be read");
    if (Error err = readState(data, out))
        return Error::fail(fileName(slot) + " " + err.message);
    return Error::success();
}

Error SaveSlots::save(int slot, const State &state) const {
    // Over a file of that name in other letters, where the folder tells them apart.
    const auto file = fs::findFile(_saves, fileName(slot));
    return replaceSaveFile(file.value_or(_saves / fileName(slot)), writeState(state))
               ? Error::success()
               : Error::fail(fileName(slot) + " can't be written");
}

} // namespace reluva::paganitzu
