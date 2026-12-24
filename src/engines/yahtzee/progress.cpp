// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/yahtzee/progress.h"

#include <algorithm>
#include <map>

namespace reluva::yahtzee {

namespace {

// What each offset is, the same in all three editions:
// docs/engines/yahtzee/systems/achievements.md.

// In the match.
constexpr uint32_t kUndoPlayer = 0x94;
constexpr uint32_t kUndoRow = 0x9c;
constexpr uint32_t kUndoColumn = 0xa0;
constexpr uint32_t kUndoRoll = 0xb4;
constexpr uint32_t kUndoState = 0xb8;
constexpr uint32_t kMode = 0xc4;
constexpr uint32_t kFirstPlayer = 0x204; // of a list: the next one at +0, the player at +8

constexpr uint32_t kRollsOver = 6;   // the state once a turn's third roll has settled
constexpr uint32_t kFirstRolled = 2; // the roll the plaque shows once the first has
constexpr size_t kMostPlayers = 4;

// In a player.
constexpr uint32_t kKind = 0xc;
constexpr uint32_t kComputer = 0x10; // 0 for a person
constexpr uint32_t kScores = 0x14;   // from row 0, column 0, which isn't used
constexpr uint32_t kByBonus = 0x17c; // the same
constexpr uint32_t kColumns = 3;

constexpr uint32_t kMrYahtzee = 2;
constexpr uint32_t kMrDumb = 3;
constexpr uint32_t kMsLower = 4;
constexpr uint32_t kMsSmart = 5;

enum Mode : uint32_t { kTriple, kPainted, kClassic, kBattle, kPyramid };

// The scorecard's rows.
constexpr uint32_t kUpperBonus = 0x07;
constexpr uint32_t kColorBonus = 0x0e;
constexpr uint32_t kFullHouse = 0x12;
constexpr uint32_t kSmallStraight = 0x13;
constexpr uint32_t kLargeStraight = 0x14;
constexpr uint32_t kYahtzee = 0x15;
constexpr uint32_t kRainbow = 0x17;
constexpr uint32_t kFlush = 0x1a;
constexpr uint32_t kLesserPyramid = 0x1c;
constexpr uint32_t kGreaterPyramid = 0x1d;

const std::vector<uint32_t> &rows(uint32_t mode) {
    // As the program lists them for each mode (0x42c088, 0x42c300, 0x42da28), less its bonuses.
    static const std::vector<uint32_t> kStandard = {1, 2, 3, 4, 5, 6, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16};
    static const std::vector<uint32_t> kPyramidRows = {1, 2, 3, 4, 0x10, 0x11, 0x12, 0x15, 0x16, 0x1c, 0x1d};
    static const std::vector<uint32_t> kPaintedRows = {1,   2,    3,    4,    5,    6,    9,    0xa,  0xb,  0xc,
                                                       0xd, 0x11, 0x12, 0x14, 0x15, 0x17, 0x18, 0x19, 0x1a, 0x1b};
    return mode == kPyramid ? kPyramidRows : mode == kPainted ? kPaintedRows : kStandard;
}

// The facts that count a kind of computer player.
const std::map<std::string, uint32_t> &kinds() {
    static const std::map<std::string, uint32_t> kKinds = {
        {"match.mr-yahtzee", kMrYahtzee},
        {"match.mr-dumb", kMrDumb},
        {"match.ms-lower", kMsLower},
        {"match.ms-smart", kMsSmart},
    };
    return kKinds;
}

} // namespace

const std::vector<std::string> &Progress::facts() {
    static const std::vector<std::string> kFacts = [] {
        std::vector<std::string> names = {
            "match.mode",          "match.over",        "match.won",      "match.opponents",       "match.total",
            "match.upper-bonuses", "match.color-bonus", "match.yahtzees", "match.yahtzee-bonuses", "match.zeros",
            "match.first-rolls",   "match.color-hands", "match.pyramids",
        };
        for (const auto &[name, kind] : kinds())
            names.push_back(name);
        return names;
    }();
    return kFacts;
}

std::optional<int64_t> Progress::fact(const std::string &name) const {
    if (!_game || !_fromStart)
        return std::nullopt;
    const std::vector<uint32_t> all = players();
    const uint32_t own = person(all);
    if (!own)
        return std::nullopt;
    const auto filled = [&](auto test) {
        const std::vector<Cell> every = cells();
        return std::count_if(every.begin(), every.end(), test);
    };
    const auto has = [&](uint32_t row) { return score(own, {row, 1}) > 0; };
    const bool over = std::all_of(all.begin(), all.end(), [&](uint32_t player) { return full(player); });

    if (const auto kind = kinds().find(name); kind != kinds().end())
        return opponents(all, kind->second);
    if (name == "match.mode")
        return mode();
    if (name == "match.over")
        return over;
    if (name == "match.won")
        return over && all.size() > 1 && std::all_of(all.begin(), all.end(), [&](uint32_t player) {
                   return player == own || total(player) < total(own);
               });
    if (name == "match.opponents")
        return int64_t(all.size()) - 1;
    if (name == "match.total")
        return total(own);
    if (name == "match.upper-bonuses")
        return bonuses(own, kUpperBonus);
    if (name == "match.color-bonus")
        return bonuses(own, kColorBonus);
    if (name == "match.yahtzees")
        return filled(
            [&](const Cell &cell) { return byBonus(own, cell) || (cell.first == kYahtzee && score(own, cell) > 0); });
    if (name == "match.yahtzee-bonuses")
        return filled([&](const Cell &cell) { return byBonus(own, cell); });
    if (name == "match.zeros")
        return filled([&](const Cell &cell) { return score(own, cell) == 0; });
    if (name == "match.first-rolls")
        return int64_t(_firstRolls.size());
    if (name == "match.color-hands")
        return mode() == kPainted ? int(has(kRainbow)) + int(has(kFlush)) : 0;
    if (name == "match.pyramids")
        return mode() == kPyramid ? int(has(kLesserPyramid)) + int(has(kGreaterPyramid)) : 0;
    return std::nullopt;
}

void Progress::begun(uint32_t game) {
    _game = game;
    _fromStart = true;
    _firstRolls.clear();
}

void Progress::scored() {
    // The program notes what a score can be taken back to for people only, and not in Battle.
    const uint32_t player = _game ? _cpu.read32(_game + kUndoPlayer) : 0;
    if (!player || _cpu.read32(_game + kUndoRoll) != kFirstRolled || _cpu.read32(_game + kUndoState) == kRollsOver)
        return;
    const Cell cell = undoCell();
    if (cell.first >= kFullHouse && cell.first <= kYahtzee && score(player, cell) > 0 && !byBonus(player, cell))
        _firstRolls.insert(cell);
}

void Progress::undone() {
    if (_game)
        _firstRolls.erase(undoCell());
}

std::vector<uint32_t> Progress::players() const {
    std::vector<uint32_t> found;
    for (uint32_t node = _cpu.read32(_game + kFirstPlayer); node && found.size() < kMostPlayers;
         node = _cpu.read32(node))
        found.push_back(_cpu.read32(node + 8));
    return found;
}

uint32_t Progress::person(const std::vector<uint32_t> &players) const {
    uint32_t found = 0;
    for (const uint32_t player : players) {
        if (_cpu.read32(player + kComputer))
            continue;
        if (found)
            return 0;
        found = player;
    }
    return found;
}

uint32_t Progress::mode() const {
    return _cpu.read32(_game + kMode);
}

std::vector<Progress::Cell> Progress::cells() const {
    std::vector<Cell> found;
    const uint32_t columns = mode() == kTriple ? kColumns : 1;
    for (const uint32_t row : rows(mode()))
        for (uint32_t column = 1; column <= columns; ++column)
            found.emplace_back(row, column);
    return found;
}

int32_t Progress::score(uint32_t player, Cell cell) const {
    return int32_t(_cpu.read32(player + kScores + (cell.first * kColumns + cell.second) * 4));
}

bool Progress::byBonus(uint32_t player, Cell cell) const {
    return _cpu.read32(player + kByBonus + (cell.first * kColumns + cell.second) * 4) != 0;
}

int64_t Progress::total(uint32_t player) const {
    // As at 0x414ed0; a bonus not won is -1.
    int64_t sum = 0;
    for (const Cell &cell : cells())
        sum += std::max(score(player, cell), 0);
    for (const uint32_t row : {kUpperBonus, kColorBonus})
        for (uint32_t column = 1; column <= kColumns; ++column)
            sum += std::max(score(player, {row, column}), 0);
    return sum;
}

bool Progress::full(uint32_t player) const {
    const std::vector<Cell> every = cells();
    return std::all_of(every.begin(), every.end(), [&](const Cell &cell) { return score(player, cell) >= 0; });
}

int64_t Progress::bonuses(uint32_t player, uint32_t row) const {
    int64_t won = 0;
    for (uint32_t column = 1; column <= kColumns; ++column)
        won += score(player, {row, column}) > 0;
    return won;
}

int64_t Progress::opponents(const std::vector<uint32_t> &players, uint32_t kind) const {
    return std::count_if(players.begin(), players.end(), [&](uint32_t player) {
        return _cpu.read32(player + kComputer) && _cpu.read32(player + kKind) == kind;
    });
}

Progress::Cell Progress::undoCell() const {
    return {_cpu.read32(_game + kUndoRow), _cpu.read32(_game + kUndoColumn)};
}

} // namespace reluva::yahtzee
