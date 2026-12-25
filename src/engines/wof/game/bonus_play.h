// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game/flow.h"
#include "engines/wof/game/panels.h"
#include "engines/wof/game/rules.h"
#include "engines/wof/game/solving.h"
#include "engines/wof/game/stage.h"

#include <cstdint>
#include <optional>
#include <string>

namespace reluva::wof {

/** Plays the bonus round, which only a person does (docs/engines/wof/systems/playing.md). */
class BonusPlay {
public:
    /** `stage` must outlive it. */
    explicit BonusPlay(Stage &stage);

    /**
     * Has the player choose a prize, then plays for it.
     * @param seat Whose score a prize won is added to.
     * @param done What follows, with how it came out on the screen.
     */
    void start(const Puzzle &puzzle, int seat, Flow::Next done);

private:
    void choosePrize(uint32_t key);
    void showPuzzle();
    void takeConsonant(uint32_t key);
    void askVowel();
    void takeVowel(uint32_t key);
    void showLetters();
    void solve();
    void judge(Solving::Outcome outcome);
    void win();
    void showWin();
    void finish(bool won);

    Player &player() { return _stage.players[size_t(_seat)]; }

    Stage &_stage;
    Flow &_flow;
    Panels _panels;
    Solving _solving;
    Flow::Next _done;
    Puzzle _puzzle;
    std::optional<Letters> _letters;
    int _seat = 0;
    int _prize = 0;
    std::string _consonants; // the player's
    char _vowel = 0;         // 0 until there's one
};

} // namespace reluva::wof
