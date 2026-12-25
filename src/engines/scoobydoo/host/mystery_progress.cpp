// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/host/mystery_progress.h"

#include "engines/scoobydoo/formats/saves.h"

#include <algorithm>
#include <map>

namespace reluva::scoobydoo {

namespace {

// In the stage: the player's state and the place it is at (0x4027fa, 0x43ca30).
constexpr uint32_t kState = 0x180;
constexpr uint32_t kPlace = 0x184;
// In the state: its flags, a byte each, and its variables, 4 bytes each (0x430e40, 0x430e50).
constexpr uint32_t kFlags = 0x20;
constexpr uint32_t kVariables = 0x2c;

// Places by their numbers (formats/sav.md).
constexpr uint32_t kFruitStall = 19;
constexpr std::array<uint32_t, kPuzzles> kPuzzlePlaces = {37, 23, 29, 32, 26, 25};

constexpr uint32_t kStoryClues = 5; // the sixth is the treasure's
constexpr uint32_t kTreasureFlag = kFirstClueFound + kStoryClues;
constexpr uint32_t kSuspects = 5;
constexpr uint32_t kFirstPrize = 80;
constexpr uint32_t kPrizes = 4;
constexpr uint32_t kNamed = 8; // the variable of the suspect named
constexpr int64_t kTreasureClue = 8;

const std::map<std::string, uint32_t> &flagFacts() {
    static const std::map<std::string, uint32_t> kFacts = {
        {"map-traced", 1},           {"stone-found", 2}, {"diary-read", 4},        {"snack-given", 5},
        {"statue-given", 12},        {"sphinx-lit", 50}, {"door-open", kDoorOpen}, {"daphne-lost", kDaphneLost},
        {"scarab-won", kFirstPrize}, {"flashlight", 86}, {"statue-found", 87},     {"final-clue", kTreasureFlag},
    };
    return kFacts;
}

// Each 1 once won, and 2 once its clue has been given.
const std::map<std::string, uint32_t> &puzzleVariables() {
    static const std::map<std::string, uint32_t> kFacts = {
        {"bottles.won", 21}, {"computer.won", 22}, {"fish.won", 23}, {"rugs.won", 24}};
    return kFacts;
}

const std::map<std::string, Puzzle> &mistakeFacts() {
    static const std::map<std::string, Puzzle> kFacts = {
        {"computer.mistakes", Puzzle::kComputer}, {"rugs.mistakes", Puzzle::kRugs},
        {"fish.mistakes", Puzzle::kFish},         {"door.mistakes", Puzzle::kDoor},
        {"prizes.mistakes", Puzzle::kPrizes},     {"bottles.mistakes", Puzzle::kBottles}};
    return kFacts;
}

} // namespace

const std::vector<std::string> &MysteryProgress::facts() {
    static const std::vector<std::string> kFacts = [] {
        std::vector<std::string> names = {"level", "snacks", "fruit", "clues", "suspects", "prizes", "solved"};
        for (const auto &[name, number] : flagFacts())
            names.push_back(name);
        for (const auto &[name, number] : puzzleVariables())
            names.push_back(name);
        for (const auto &[name, puzzle] : mistakeFacts())
            names.push_back(name);
        return names;
    }();
    return kFacts;
}

uint32_t MysteryProgress::state() const {
    return _stage ? _cpu.read32(_stage + kState) : 0;
}

uint32_t MysteryProgress::place() const {
    return _cpu.read32(_stage + kPlace);
}

int64_t MysteryProgress::flag(uint32_t number) const {
    return _cpu.read8(_cpu.read32(state() + kFlags) + number) ? 1 : 0;
}

int64_t MysteryProgress::variable(uint32_t number) const {
    return int32_t(_cpu.read32(_cpu.read32(state() + kVariables) + number * 4));
}

int64_t MysteryProgress::flags(uint32_t first, uint32_t count) const {
    int64_t set = 0;
    for (uint32_t i = 0; i < count; ++i)
        set += flag(first + i);
    return set;
}

bool MysteryProgress::begun() const {
    // The level screen's code gives every mystery the treasure's clue (0x401814).
    return state() && variable(kFinalClue) == kTreasureClue;
}

void MysteryProgress::signingIn(uint32_t stage) {
    _stage = stage;
    _place = 0;
    _mistakes = {};
}

void MysteryProgress::update() {
    if (!begun() || place() == _place)
        return;
    _place = place();
    if (_place == kFruitStall)
        _snacksBefore = variable(kSnacks);
    const auto puzzle = std::find(kPuzzlePlaces.begin(), kPuzzlePlaces.end(), _place);
    if (puzzle != kPuzzlePlaces.end())
        _mistakes[size_t(puzzle - kPuzzlePlaces.begin())] = 0;
}

std::optional<int64_t> MysteryProgress::fact(const std::string &name) const {
    if (!begun())
        return std::nullopt;
    if (name == "level")
        return variable(kLevel);
    if (name == "snacks")
        return variable(kSnacks);
    if (name == "fruit") {
        if (_place != kFruitStall)
            return std::nullopt;
        return variable(kSnacks) - _snacksBefore;
    }
    if (name == "clues")
        return flags(kFirstClueFound, kStoryClues);
    if (name == "suspects")
        return flags(kFirstSuspectMet, kSuspects);
    if (name == "prizes")
        return flags(kFirstPrize, kPrizes);
    if (name == "solved")
        return variable(kNamed) == variable(kCulprit);
    if (const auto it = flagFacts().find(name); it != flagFacts().end())
        return flag(it->second);
    if (const auto it = puzzleVariables().find(name); it != puzzleVariables().end())
        return variable(it->second) != 0;
    if (const auto it = mistakeFacts().find(name); it != mistakeFacts().end())
        return _mistakes[size_t(it->second)];
    return std::nullopt;
}

} // namespace reluva::scoobydoo
