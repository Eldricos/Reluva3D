// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/progress.h"

#include "common/fs.h"
#include "engines/phoenixvr/game/game.h"

#include <algorithm>
#include <initializer_list>

namespace reluva::phoenixvr {

namespace {

constexpr int kAnyLevel = -1;

struct Fact {
    const char *name;
    int level; // from 0
    int64_t (*value)(const Game &game);
};

float number(const Game &game, const char *variable) {
    return game.interpreter().variable(variable).value_or(0);
}

int64_t whole(const Game &game, const char *variable) {
    return int64_t(number(game, variable));
}

int64_t countSet(const Game &game, std::initializer_list<const char *> variables) {
    return std::count_if(variables.begin(), variables.end(),
                         [&](const char *variable) { return number(game, variable) > 0; });
}

// The locks are 1 until they're opened.
int64_t countOpen(const Game &game, std::initializer_list<const char *> locks) {
    return std::count_if(locks.begin(), locks.end(), [&](const char *lock) { return number(game, lock) == 0; });
}

constexpr Fact kFacts[] = {
    {"story.level", kAnyLevel, [](const Game &g) { return int64_t(g.level() + 1); }},
    // The last warp's own test: with the last machine set off, its movies and Exit_Game.
    {"story.finished", 4,
     [](const Game &g) {
         return int64_t(number(g, "M8") == 1 && g.warp() && fs::toLower(g.warp()->picture) == "warpg3.vr");
     }},

    {"museum.safe", 0, [](const Game &g) { return whole(g, "SAFE_STATUS"); }},
    {"museum.sarcophagus", 0, [](const Game &g) { return whole(g, "SARCO_STATUS"); }},
    {"museum.mirror", 0, [](const Game &g) { return whole(g, "MUMMY_VISITED"); }},
    {"museum.seals", 0, [](const Game &g) { return countOpen(g, {"LOCK_EC"}); }},

    {"upstairs.library", 1, [](const Game &g) { return countOpen(g, {"LOCK_AJ"}); }},
    {"upstairs.keyhole", 1, [](const Game &g) { return countOpen(g, {"LOCK_DD"}); }},
    {"upstairs.mosaic", 1, [](const Game &g) { return whole(g, "MOSAIC_STATUS"); }},
    {"upstairs.scarab", 1, [](const Game &g) { return whole(g, "SCARAB_STATUS"); }},
    {"upstairs.safe", 1, [](const Game &g) { return whole(g, "SAFE_STATUS"); }},
    {"upstairs.slider", 1, [](const Game &g) { return whole(g, "OFFICE_KEY_ENIGM_VISIBLE"); }},
    {"upstairs.sand", 1, [](const Game &g) { return countSet(g, {"BATH_SAND", "SALON_SAND"}); }},
    {"upstairs.prowler", 1, [](const Game &g) { return whole(g, "ESCAPE_SEEN"); }},
    {"upstairs.papers", 1,
     [](const Game &g) {
         return countSet(g, {"TEXT_NEWS2", "TEXT_ELIZABETH3", "TEXT_PROFESSOR", "TEXT_MONTKALF1", "TEXT_CLUE_BEDROOM",
                             "TEXT_PARKEY", "TEXT_EDOUARD", "TEXT_ARCHEOLOGICAL1", "TEXT_ARCHEOLOGICAL2",
                             "TEXT_REGISTRY_FAKE", "TEXT_REGISTRY"});
     }},

    {"cellar.wine", 2, [](const Game &g) { return whole(g, "WINE_SOLVED"); }},
    {"cellar.elements", 2, [](const Game &g) { return whole(g, "PUZZLE_STORE_STATUS"); }},
    {"cellar.mirrors", 2, [](const Game &g) { return whole(g, "PUZZLE_MIRROR_STATUS"); }},
    {"cellar.papers", 2,
     [](const Game &g) {
         return countSet(g, {"TEXT_BOOK_1", "TEXT_BOOK_2", "TEXT_BOOK_3", "TEXT_MONTKALF", "TEXT_MONTKALF_NOTE1",
                             "TEXT_MONTKALF_NOTE2", "TEXT_MONTKALF_NOTE3", "TEXT_MONTKALF_NOTE4",
                             "TEXT_MONTKALF_ENIGMA", "TEXT_ANUBIS_EXPL"});
     }},

    {"ruins.scorpions", 3, [](const Game &g) { return int64_t(number(g, "I_BUCKET2") >= 3); }},
    {"ruins.levers", 3, [](const Game &g) { return whole(g, "hall_enigma_solved"); }},
    {"ruins.letters", 3, [](const Game &g) { return whole(g, "LETTER_VICTORY"); }},
    {"ruins.clock", 3, [](const Game &g) { return whole(g, "CLOCK_SOLVED"); }},
    {"ruins.papers", 3,
     [](const Game &g) {
         return countSet(g, {"TEXT_TREASURE_BAG", "TEXT_SMROOM_LETTER", "TEXT_BURNING_NOTE", "TEXT_HALL_ENIGMA",
                             "TEXT_CORR_EXPLANAT1", "TEXT_CORR_EXPLANAT2", "TEXT_CORR_EXPLANAT3"});
     }},

    // 1.5 between the grid done and the drawer it opens.
    {"tomb.grid", 4, [](const Game &g) { return int64_t(number(g, "GRIDDLERS") >= 1.5f); }},
    {"tomb.chests", 4,
     [](const Game &g) {
         return countOpen(g, {"LOCK_BOX", "LOCK_BOX1", "LOCK_BOX2", "LOCK_BOX3", "LOCK_BOX4", "LOCK_BOX6"});
     }},
    // The seven parts of the machine; the lamp, the last, starts the gauge again.
    {"tomb.machine", 4,
     [](const Game &g) { return std::min<int64_t>(whole(g, "M1"), 2) + countSet(g, {"M4", "M5", "M6", "M7", "M8"}); }},
    {"tomb.seconds", 4, [](const Game &g) { return whole(g, "BOMB"); }},
};

} // namespace

std::vector<std::string> progressFacts() {
    std::vector<std::string> names;
    for (const Fact &fact : kFacts)
        names.emplace_back(fact.name);
    return names;
}

std::optional<int64_t> progressFact(const Game &game, const std::string &name) {
    if (game.level() < 0)
        return std::nullopt;
    for (const Fact &fact : kFacts)
        if (fact.name == name && (fact.level == kAnyLevel || fact.level == game.level()))
            return fact.value(game);
    return std::nullopt;
}

} // namespace reluva::phoenixvr
