// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/clue/game/progress.h"

#include "engines/clue/game/case_record.h"
#include "engines/clue/game/play.h"
#include "engines/clue/game/rules.h"

#include <algorithm>
#include <bit>
#include <iterator>

namespace reluva::clue {

namespace {

using Value = std::optional<int64_t>;

struct Fact {
    const char *name;
    // `me` is the one person's suspect.
    Value (*value)(const Progress &p, int me);
};

int64_t opponents(const Progress &p) {
    return std::count_if(p.players.begin(), p.players.end(),
                         [](const Player &player) { return player.kind == Player::kComputer; });
}

Value easiestOpponent(const Progress &p, int /*me*/) {
    Value easiest;
    for (const Player &player : p.players)
        if (player.kind == Player::kComputer && (!easiest || player.level < *easiest))
            easiest = player.level;
    return easiest;
}

constexpr Fact kFacts[] = {
    {"case.won", [](const Progress &p, int me) { return Value(p.game.winner() == me); }},
    {"case.suspect", [](const Progress &, int me) { return Value(me + 1); }},
    {"case.guilty", [](const Progress &p, int me) { return Value(p.game.solution().suspect == me); }},
    {"case.opponents", [](const Progress &p, int) { return Value(opponents(p)); }},
    {"case.easiest-opponent", easiestOpponent},
    {"case.no-die", [](const Progress &p, int) { return Value(p.game.noDieRoll()); }},
    {"case.suggestions",
     [](const Progress &p, int) { return p.record.whole ? Value(p.record.suggestions) : std::nullopt; }},
    {"case.bluffs", [](const Progress &p, int) { return Value(p.record.bluffs); }},
    {"case.summoned", [](const Progress &p, int) { return Value(p.record.summoned); }},
    {"case.all-right", [](const Progress &p, int) { return Value(p.record.right); }},
    {"case.rooms", [](const Progress &p, int) { return Value(std::popcount(p.record.rooms)); }},
    {"case.passages",
     [](const Progress &p, int) {
         // The two ends of one count once.
         int64_t passages = 0;
         for (int room = 0; room < kRoomCount; ++room) {
             const int other = p.game.board().passage(room);
             if (room < other && (p.record.passages >> room & 1 || p.record.passages >> other & 1))
                 ++passages;
         }
         return Value(passages);
     }},
    {"case.touched", [](const Progress &p, int) { return Value(p.record.touched.size()); }},
};

} // namespace

std::vector<std::string> progressFacts() {
    std::vector<std::string> names;
    for (const Fact &fact : kFacts)
        names.emplace_back(fact.name);
    return names;
}

std::optional<int64_t> progressFact(const Progress &progress, const std::string &name) {
    const auto person = [](const Player &player) { return player.kind == Player::kHuman; };
    if (progress.network || std::count_if(progress.players.begin(), progress.players.end(), person) != 1)
        return std::nullopt;
    const auto me = std::find_if(progress.players.begin(), progress.players.end(), person);
    const auto fact = std::find_if(std::begin(kFacts), std::end(kFacts), [&](const Fact &f) { return f.name == name; });
    return fact == std::end(kFacts) ? std::nullopt : fact->value(progress, int(me - progress.players.begin()));
}

} // namespace reluva::clue
