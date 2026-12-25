// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the game does next, and when: the parts of the game show something
// for some ticks and say what follows, or ask something and say what's done
// with the keys. Leaving is here too, as it can come between any two parts.

#include "engines/wof/formats/program.h"
#include "engines/wof/game/screen.h"
#include "engines/wof/game/steps.h"

#include <cstddef>
#include <cstdint>
#include <functional>

namespace reluva::wof {

/** Where the game's sounds go. */
struct Sounds {
    std::function<void(TuneId)> play; // in place of the one that's playing
    std::function<void()> stop;
};

/** What's asked of a person. */
enum class Question {
    kNone, // the game is showing something, or it's a computer's turn
    kTitle,
    kPeople,
    kReturning,
    kChampion,
    kName,
    kStart,
    kMove,
    kConsonant,
    kVowel,
    kAnswer,
    kFreeSpin,
    kAfterRounds,
    kPrize,
    kBonusConsonants,
    kBonusVowel,
    kAgain,
    kLeave,
};

/** Whether the keys pressed while something is shown are looked at once it's over: if End is one, it asks to leave. */
enum class Typed { kLookedAt, kKept };

/** Goes through the game by the keys and the time it's given, however often it's given them. */
class Flow {
public:
    /** What follows. */
    using Next = std::function<void()>;
    /** What's done with a key. The question stays asked until something else is begun. */
    using OnKey = std::function<void(uint32_t key)>;

    /** All that's given must outlive it. */
    Flow(Screen &screen, const Program &program, Sounds sounds);
    /** What it goes on with refers to it, so it can't be moved. */
    ///@{
    Flow(const Flow &) = delete;
    Flow &operator=(const Flow &) = delete;
    ///@}

    /** Starts with `first`, in place of whatever it was at. */
    void begin(uint64_t nowMs, const Next &first);
    /** A key pressed. Those that come while nothing is asked are thrown away, but for End. */
    void handleKey(uint32_t key, uint64_t nowMs);
    /** Goes on to `nowMs`. */
    void update(uint64_t nowMs);
    /** What's being asked. */
    Question question() const { return _question; }
    /** Whether the player has left, or nothing has begun. Nothing more happens then. */
    bool left() const { return _left; }

    /** For the parts of the game, which each begin one of these last. */
    ///@{
    void play(Steps steps, Next next, Typed typed = Typed::kLookedAt);
    /** Any key ends the steps, where they can be cut short, with `cut` in place of `next`. */
    void playUntilKey(Steps steps, Next next, Next cut);
    void wait(int ticks, Next next);
    /** Until so many ticks since the game last began to count, which an earlier wait may have done. */
    void waitSince(int ticks, Next next, Typed typed = Typed::kLookedAt);
    /** For steps that don't start the count again: what it's at once they're over. */
    void setCounted(int ticks) { _counted = ticks; }
    /** After what's said. */
    void pause(Next next);
    /** After most of what costs the turn. The game's count starts again halfway. */
    void pauseTwice(Next next);
    /** Throws away the keys that were pressed; if End is one, asks first whether to leave. */
    void lookAtKeys(Next next);
    void ask(Question question, OnKey onKey);
    /**
     * Asks against the clock.
     * @param waitedMs Gets the time it takes added.
     */
    void ask(Question question, int seconds, OnKey onKey, Next late, uint64_t *waitedMs = nullptr);
    void leave();
    ///@}

    /** The seconds left for the question asked last. */
    int secondsLeft() const { return _secondsLeft; }
    /** Says what the program has at an offset, or two. */
    ///@{
    void say(size_t text) { _screen.say(_program.text(text)); }
    void say(size_t first, size_t second) { _screen.say(_program.text(first), _program.text(second)); }
    ///@}
    /** The speaker. */
    ///@{
    void sound(TuneId id) const { _sounds.play(id); }
    void silence() const { _sounds.stop(); }
    ///@}

private:
    bool advance(uint64_t now);
    void goOn();

    Screen &_screen;
    const Program &_program;
    Sounds _sounds;
    bool _left = true;

    StepPlayer _steps;
    Next _next;
    Next _cutShort; // in place of _next, if the steps are
    Typed _typed = Typed::kLookedAt;
    bool _keyPressed = false; // while something is shown
    bool _endPressed = false;

    // Ticks since the game last began to count: some waits go on from the one before.
    int _counted = 0;
    int _countedAsAsked = 0;
    uint64_t _startMs = 0;
    uint64_t _lastMs = 0;
    uint64_t _now = 0; // in ticks from _startMs, as far as it has been played

    Question _question = Question::kNone;
    OnKey _onKey;
    Next _late;
    uint64_t *_waitedMs = nullptr;
    uint64_t _asked = 0; // the tick it was asked at
    int _seconds = 0;    // to answer in; 0 for as long as it takes
    int _secondsLeft = 0;
};

} // namespace reluva::wof
