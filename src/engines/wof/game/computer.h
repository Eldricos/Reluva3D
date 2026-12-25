// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/wof/formats/program.h"
#include "engines/wof/game/chance.h"
#include "engines/wof/game/rules.h"

namespace reluva::wof {

/**
 * How the computer plays its seats (docs/engines/wof/systems/computer-players.md).
 * It never looks at the puzzle for a letter to call.
 */
class ComputerPlayer {
public:
    /** What to do in a turn. */
    enum class Move { kSpin, kVowel, kSolve };

    /** `program` has the letters in the order they're tried; both must outlive it. */
    ComputerPlayer(const Program &program, Chance &chance) : _program(program), _chance(chance) {}

    /** Chooses what to do in a turn, one draw each time. */
    Move choose(const Round &round);
    /** Whether it calls this turn's consonant at once, without a look at those already called. */
    bool careless() const { return _careless; }
    /** The letters it calls and buys, one draw each time. */
    ///@{
    char consonant(const Round &round);
    char vowel(const Round &round);
    ///@}
    /** Whether it takes another turn for a free spin, one draw each time. */
    bool usesFreeSpin() { return _chance.between(0, 100) >= 50; }

private:
    const Program &_program;
    Chance &_chance;
    int _mood = 100; // 0 to 100, drawn for each turn
    bool _careless = false;
};

} // namespace reluva::wof
