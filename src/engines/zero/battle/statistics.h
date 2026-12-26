// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What each soldier did in a battle, beyond what its rules need to know.

#pragma once

#include "engines/zero/battle/conquest.h"

#include <deque>
#include <map>
#include <string>
#include <vector>

namespace reluva::zero {

/** What one of a battle's characters did, over all their lives (0x4f7500). */
struct CharacterRecord {
    /** Something they had or were, and for how many seconds. */
    using Times = std::map<std::string, float>;

    int headShots = 0;
    int vehicles = 0;  ///< Broken, but for buildings.
    int weakKills = 0; ///< While they had little health.
    int streak = 0;    ///< Enemies killed in this life,
    int bestStreak = 0;
    int bestSpree = 0; ///< and in a few seconds.
    int escapes = 0;   ///< From nearly dead to whole.
    float life = 0;    ///< This one, in seconds.
    float longestLife = 0;
    float stay = 0; ///< About one place, in seconds.
    float longestStay = 0;
    Times classes; ///< Each by its class's name.
    Times weapons;
    Times vehicleTimes;
    std::vector<int> victims; ///< How often they killed each character, by number.
};

/**
 * Keeps the numbers the lists after a battle show
 * (docs/engines/zero/games/swbf/systems/battles.md).
 */
class Statistics {
public:
    /** Both must outlive it. */
    Statistics(const Battle &battle, const Conquest &conquest);

    /** Goes on after the battle and its rules have, with what happened in them, until somebody has won. */
    void update(float seconds, const std::vector<BattleEvent> &events, const std::vector<ConquestEvent> &news);

    /** Begins a character's numbers again, for somebody new. */
    void forget(int character);

    const CharacterRecord &of(int character) const { return _records[size_t(character)]; }
    /** Who killed a character the most, and whom they did; -1 for nobody. */
    ///@{
    int nemesisOf(int character) const;
    int baitOf(int character) const;
    ///@}
    /** What was had for longest; empty for nothing. */
    static std::string favorite(const CharacterRecord::Times &times);

private:
    // What's only kept to count by.
    struct Tracked {
        gfx::Vec3 place{};
        float health = 1; // of all of it, when last alive
        bool nearlyDead = false;
        std::deque<double> kills; // when, the last few seconds'
    };
    void takeDeath(const ConquestEvent &event);
    void follow(float seconds, int number, const Fighter &fighter);

    const Battle &_battle;
    const Conquest &_conquest;
    std::vector<CharacterRecord> _records;
    std::vector<Tracked> _tracked;
    double _time = 0;
    bool _over = false;
};

} // namespace reluva::zero
