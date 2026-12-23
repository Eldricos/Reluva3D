// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::stharbinger {

/** How a fight (an action sequence) stands: the value of its fact. */
enum FightOutcome {
    kFightNotOver = 0, // or not begun since the game was started or loaded
    kFightLost = 1,
    kFightSurvived = 2,
    kFightWon = 3 // what had to be destroyed was
};

/**
 * The facts achievements are judged by
 * (docs/engines/stharbinger/systems/achievements.md): the story's, read from
 * the script variables, and the fights', which the game keeps nowhere and so
 * are told here as they happen.
 */
class Progress {
public:
    /** A script variable's value, by name; 0 if it has none. */
    using VariableReader = std::function<int32_t(const std::string &name)>;

    /** Every fact's name. */
    static std::vector<std::string> facts();
    /** Every script variable the facts are read from. */
    static std::vector<std::string> variables();

    /** A fact's value now; nothing while it has none, or for a name that isn't a fact. */
    std::optional<int64_t> fact(const std::string &name, const VariableReader &variable) const;

    /** Forgets the fights: a new game, or a saved one loaded. */
    void clear();
    /** A fight begins: ACTIONSEQ type `type`, at the menu's difficulty (0..2). */
    void fightStarted(int type, int difficulty);
    /** The player's damage in it now. */
    void fightDamaged(int damage);
    /** It ended, with an ArcadeResult. */
    void fightEnded(int result);
    /** The epilogue begins: the game is won. */
    void epilogueStarted() { _epilogue = true; }

private:
    std::map<int, FightOutcome> _outcomes; // by ACTIONSEQ type
    int _fight = -1;                       // the last one's type, -1: none
    int _damage = 0;
    int _difficulty = 0;
    bool _epilogue = false;
};

} // namespace reluva::stharbinger
