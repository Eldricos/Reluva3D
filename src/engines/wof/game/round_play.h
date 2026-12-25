// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A round as it's played: whose turn it is, what they're asked, and what
// comes of it, on the screen and by the clock
// (docs/engines/wof/systems/playing.md). The rules are in rules.h.

#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game/computer.h"
#include "engines/wof/game/rules.h"
#include "engines/wof/game/solving.h"
#include "engines/wof/game/stage.h"

#include <cstdint>
#include <optional>

namespace reluva::wof {

/** Plays rounds, by people and by the computer. */
class RoundPlay {
public:
    /** `stage` must outlive it. The players are its, and so are their scores and free spins. */
    explicit RoundPlay(Stage &stage);

    /**
     * Shows a puzzle, to be played from the first key on.
     * @param number The round, from 0.
     * @param done What follows once it's solved, and what comes of that has been shown.
     */
    void start(const Puzzle &puzzle, int number, Flow::Next done);

    /** The round, once there's one. */
    const Round &round() const { return *_round; }

private:
    Flow::Next to(void (RoundPlay::*step)());

    // A turn, in the order things come.
    void beginTurns();
    void late();
    void takeTurn();
    void takeMove(uint32_t key);
    void chooseMove();
    void spin();
    void spinWheel();
    void land();
    void askConsonant();
    void takeConsonant(uint32_t key);
    void buyVowel();
    void takeVowel();
    void askVowel();
    void callLetter();
    void sayAlreadyCalled();
    void letterShown();
    void loseBankrupt();
    void solve();
    void showAnswer();
    void judge(Solving::Outcome outcome);
    void loseWrong();
    void win();
    void showScores();
    void showWin();
    void loseTurn();
    void answerFreeSpin();
    void useFreeSpin();
    void passTurn();

    bool computers() const { return _round->player().computer; }

    Players &_players;
    Flow &_flow;
    Screen &_screen;
    const Program &_program;
    Chance &_chance;
    ComputerPlayer _computer;
    Solving _solving;
    std::optional<Round> _round;
    Flow::Next _done;
    int _number = 0;

    int _sum = 0; // the wedge's
    char _letter = 0;
    int _found = 0; // how many of the letter there were
    bool _yes = false;
};

} // namespace reluva::wof
