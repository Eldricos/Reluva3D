// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's screen as it's played on, each part drawn as the original
// does (docs/engines/wof/systems/screen.md). It draws what it's told and
// knows none of the rules.

#include "common/types.h"
#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game/hostess.h"
#include "engines/wof/game/player.h"
#include "engines/wof/game/steps.h"
#include "engines/wof/game_data.h"
#include "graphics/draw.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace reluva::wof {

/** How letters come up on the board. */
enum class Reveal {
    kCalled, // one that was called: each square lights with a ding, then she goes to it
    kChosen, // the bonus round's six: the ding first
    kRest,   // those left at the end, without a sound
};

/** Which of the turn's choices, or a free spin's answers, is marked as taken. */
enum class Choice { kSpin = 1, kVowel, kSolve, kYes, kNo };

constexpr int kSpinSteps = 72;
/** How many ticks a step of a spin stands, from 0 to kSpinSteps - 1 (0x2432). */
int spinTicks(int step);
/** A spin starts at one of its first steps, picked from this many (0x0c1b). */
constexpr int kSpinStarts = 25;

/** The screen, in the four colours' numbers. What takes time is given as steps, which must run while it lives. */
class Screen {
public:
    /** `data` must outlive it. */
    explicit Screen(const GameData &data);

    /** What's drawn; to be changed only for the parts of the game that aren't drawn here, and by tools. */
    ///@{
    const Surface &surface() const { return _surface; }
    Surface &surface() { return _surface; }
    ///@}

    /**
     * Clears the screen and draws the board with its letters hidden, and
     * the hostess where she last was.
     * @param rows The puzzle's four, 13 characters each.
     * @param round From 0; none is shown outside the three rounds.
     * @param seed The random numbers', for the empty squares' dots.
     */
    void drawBoard(const std::array<std::string, kBoardRows> &rows, std::string_view category, int round,
                   uint32_t &seed);
    /** The line of letters that can still be called: all of them, or without one that now can't. */
    ///@{
    void drawAlphabet();
    void eraseFromAlphabet(char letter);
    ///@}
    /** The table of scores. */
    void drawScores(const Players &players);
    /** One player's score for the round alone. */
    void drawScore(const Players &players, int player);
    /** How many free spins one player has, blacked out if none. */
    void drawFreeSpins(const Players &players, int player);
    /** Whose turn it is, in the table. */
    void drawTurn(const Players &players, int current);

    /** What's said or asked under the scores. */
    ///@{
    void say(std::string_view text);
    void say(std::string_view first, std::string_view second);
    ///@}
    /** The same across the whole of the screen's foot. */
    void sayAtFoot(std::string_view first, std::string_view second);
    /** Blacks out what was said. */
    void clearSaid();
    /** The letter chosen, inside the brackets of the question for a vowel or for a consonant. */
    void answerQuestion(char letter, bool vowelAsked);
    /** Shows a choice as taken by turning its colours over; the same again turns them back. */
    void mark(Choice choice);
    /** Does so to a player's total, as they've won the round. */
    void markTotal(int player);

    /** The seconds left. */
    ///@{
    void startClock(int seconds);
    void setClock(int seconds);
    void clearClock();
    ///@}

    /** The checks behind the wheel. */
    void drawChecks();
    /** A round's wheel as it's shown before the round, with what's on it. */
    void introduceWheel(int round);
    /** The wheel's picture, 0 to 47, kept from spin to spin. */
    int wheel() const { return _wheel; }
    /** Spins the wheel from where it is, as the hostess claps. @param first The step it starts at, below kSpinStarts. */
    Steps spin(int round, int first);

    /**
     * The hostess shows letters: she goes from column to column, away from
     * her side, and leaves by the nearer. It can be cut short after each letter.
     */
    Steps reveal(const std::array<std::string, kBoardRows> &rows, std::string_view letters, Reveal how);

    /** She leaves the board from where she last stopped, if a reveal() was cut short. */
    Steps leaveBoard();

    /** The box over the board that asks whether to leave. */
    void askToLeave();
    /** The board as it was, but without the hostess until she's next drawn. */
    void restoreBoard() { _hostess.goAway(_surface); }

    /**
     * The puzzle as text, for the player to fill in what's hidden.
     * @param isShown For a column and a row: whether its square is shown.
     */
    void drawAnswer(const std::array<std::string, kBoardRows> &rows,
                    const std::function<bool(int column, int row)> &isShown);
    /** The star in the gap to fill in next. */
    ///@{
    void drawCursor(int column, int row);
    void eraseCursor(int column, int row);
    ///@}
    /** A gap, empty again or with the letter typed in place of the star. */
    ///@{
    void drawGap(int column, int row);
    void drawTyped(int column, int row, char letter);
    ///@}

private:
    void light(int column, int row);
    void drawLetter(int column, int row, char letter);
    void walk(Steps &steps, int from, int to, bool left);
    void leave(Steps &steps, int from);
    void drawName(const Players &players, int player, bool current);
    void drawNumber(int right, int y, int number);
    std::string word(size_t offset) const { return _data.program.text(offset); }

    const GameData &_data;
    Surface _surface;
    Hostess _hostess;
    int _wheel = 0;
};

} // namespace reluva::wof
