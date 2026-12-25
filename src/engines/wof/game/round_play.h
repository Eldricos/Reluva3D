// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A round as it's played: whose turn it is, what they're asked, and what
// comes of it, on the screen and by the clock
// (docs/engines/wof/systems/playing.md). The rules are in rules.h.

#include "engines/wof/formats/program.h"
#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game/answer.h"
#include "engines/wof/game/chance.h"
#include "engines/wof/game/computer.h"
#include "engines/wof/game/rules.h"
#include "engines/wof/game/screen.h"
#include "engines/wof/game/steps.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>

namespace reluva::wof {

/** Where a round's sounds go. */
struct Sounds {
    std::function<void(TuneId)> play; // in place of the one that's playing
    std::function<void()> stop;
};

/** Plays rounds, by people and by the computer, from the keys and the time it's given. */
class RoundPlay {
public:
    /** What's asked of a person. */
    enum class Question {
        kNone, // the game is showing something, or it's a computer's turn
        kStart,
        kMove,
        kConsonant,
        kVowel,
        kAnswer,
        kFreeSpin,
    };

    /** All that's given must outlive it. */
    RoundPlay(Screen &screen, const Program &program, Chance &chance, Sounds sounds);

    /**
     * Shows a puzzle, to be played from the first key on.
     * @param number The round, from 0.
     * @param players Their scores and free spins are kept there; they must outlive the round.
     */
    void start(const Puzzle &puzzle, int number, Players &players, uint64_t nowMs);
    /** A key pressed. Those that come while nothing is asked are thrown away, as the game does. */
    void handleKey(uint32_t key, uint64_t nowMs);
    /** Plays on to `nowMs`. */
    void update(uint64_t nowMs);

    /** What's being asked. */
    Question question() const { return _question; }
    /** Whether the round is solved, and what follows has been shown. */
    bool over() const { return _over; }
    /** The round, once there's one. */
    const Round &round() const { return *_round; }

private:
    using Next = void (RoundPlay::*)();

    // What drives it: steps with what follows them, or a question.
    bool advance(uint64_t now);
    void play(Steps steps, Next next);
    void wait(int ticks, Next next);
    void waitSince(int ticks, Next next);
    void pause(Next next);
    void pauseTwice(Next next);
    void ask(Question question, int seconds = 0);
    void timeUp();

    // A turn, in the order things come.
    void beginTurns();
    void takeTurn();
    void chooseMove();
    void spin();
    void spinWheel();
    void land();
    void askConsonant();
    void buyVowel();
    void takeVowel();
    void askVowel();
    void callLetter();
    void sayAlreadyCalled();
    void letterShown();
    void solve();
    void showAnswer();
    void askAnswer();
    void typeAnswer(uint32_t key);
    void judge();
    void loseAnswer();
    void loseBankrupt();
    void win();
    void showWin();
    void finish();
    void loseTurn();
    void answerFreeSpin();
    void useFreeSpin();
    void passTurn();

    bool computers() const { return _round->player().computer; }
    void say(size_t text) { _screen.say(_program.text(text)); }
    void say(size_t first, size_t second) { _screen.say(_program.text(first), _program.text(second)); }

    Screen &_screen;
    const Program &_program;
    Chance &_chance;
    Sounds _sounds;
    ComputerPlayer _computer;
    std::optional<Round> _round;
    std::optional<Answer> _answer;
    int _number = 0;
    bool _over = false;

    StepPlayer _steps;
    Next _next = nullptr;
    // Ticks since the game last began to count: some waits go on from the one before.
    int _counted = 0;
    uint64_t _startMs = 0;
    uint64_t _lastMs = 0;
    uint64_t _now = 0; // in ticks from _startMs, as far as it has been played

    Question _question = Question::kNone;
    uint64_t _asked = 0; // the tick it was asked at
    int _seconds = 0;    // to answer in; 0 for as long as it takes
    int _left = 0;       // of them

    int _sum = 0; // the wedge's
    char _letter = 0;
    int _found = 0; // how many of the letter there were
    bool _yes = false;
};

} // namespace reluva::wof
