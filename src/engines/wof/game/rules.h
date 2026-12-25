// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The rules of a round: the letters, the scores and the turns. Nothing here
// draws, waits or is random (docs/engines/wof/systems/playing.md).

#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game/player.h"

#include <array>
#include <string>

namespace reluva::wof {

/** What a vowel costs, however often it's there. */
constexpr int kVowelPrice = 250;
/** What solving a round is worth at least. */
constexpr int kLeastWin = 200;

/** Whether a letter is A, E, I, O or U, which are bought. */
bool isVowel(char letter);

/** One round, from its first turn until it's solved. */
class Round {
public:
    /** A puzzle's rows, 13 characters each. */
    using Rows = std::array<std::string, kBoardRows>;

    /**
     * Puts the players' scores for the round to nothing.
     * @param players The three seats, which must outlive the round.
     * @param first Whose turn is the first, from 0.
     */
    Round(Rows rows, Players &players, int first);

    /** The puzzle. */
    const Rows &rows() const { return _rows; }
    /** Whether a square shows what's on it. Those without a letter do from the start. */
    bool isShown(int column, int row) const;
    /** Whether nobody has called or bought a letter yet. */
    bool isUncalled(char letter) const { return _uncalled.find(letter) != std::string::npos; }
    /** The letters nobody has called or bought, in order. */
    const std::string &uncalled() const { return _uncalled; }

    /** The squares still hidden. */
    ///@{
    int consonantsLeft() const { return _consonants; }
    int vowelsLeft() const { return _vowels; }
    int hidden() const { return _consonants + _vowels; }
    int hiddenPercent() const { return _letters ? 100 * hidden() / _letters : 0; }
    ///@}

    /** Whose turn it is. */
    ///@{
    int current() const { return _current; }
    const Player &player() const { return _players[size_t(_current)]; }
    const Players &players() const { return _players; }
    ///@}

    /** What can be chosen in a turn; solving always can. */
    ///@{
    bool canSpin() const { return _consonants > 0; }
    bool canBuyVowel() const { return _vowels > 0 && player().score >= kVowelPrice; }
    ///@}

    /** What happens to the player whose turn it is. */
    ///@{
    void goBankrupt() { mine().score = 0; }
    void winFreeSpin() { ++mine().freeSpins; }
    void useFreeSpin() { --mine().freeSpins; }
    /** Before the vowel is chosen, so it's lost without one. */
    void payForVowel() { mine().score -= kVowelPrice; }
    /** What a wedge's sum brings for a consonant that's there `count` times. */
    void earn(int sum, int count) { mine().score += sum * count; }
    ///@}

    /** Calls or buys a letter that's uncalled(). @return How many squares have it. */
    int call(char letter);
    /** The turn goes to the next seat. */
    void passTurn() { _current = (_current + 1) % int(_players.size()); }
    /** The player has solved it: their score for the round is added to their total. */
    void solve();
    /** Whether it's been solved. */
    bool solved() const { return _solved; }

private:
    Player &mine() { return _players[size_t(_current)]; }

    Rows _rows;
    Players &_players;
    std::string _uncalled = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    int _consonants = 0;
    int _vowels = 0;
    int _letters = 0;
    int _current = 0;
    bool _solved = false;
};

} // namespace reluva::wof
