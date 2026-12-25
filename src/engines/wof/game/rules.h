// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The rules: the letters, the scores, the turns, and who wins. Nothing here
// draws, waits or is random (docs/engines/wof/systems/playing.md).

#include "engines/wof/formats/champions.h"
#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game/player.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace reluva::wof {

/** What a vowel costs, however often it's there. */
constexpr int kVowelPrice = 250;
/** What solving a round is worth at least. */
constexpr int kLeastWin = 200;

/** Whether a letter is A, E, I, O or U, which are bought. */
bool isVowel(char letter);

/** A puzzle, and which of its letters have been called. */
class Letters {
public:
    /** A puzzle's rows, 13 characters each. */
    using Rows = std::array<std::string, kBoardRows>;

    /** With none called yet. */
    explicit Letters(Rows rows);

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

    /** Calls or buys a letter that's uncalled(). @return How many squares have it. */
    int call(char letter);

private:
    Rows _rows;
    std::string _uncalled = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    int _consonants = 0;
    int _vowels = 0;
    int _letters = 0;
};

/** One of the three rounds, from its first turn until it's solved. */
class Round : public Letters {
public:
    /**
     * Puts the players' scores for the round to nothing.
     * @param players The three seats, which must outlive the round.
     * @param first Whose turn is the first, from 0.
     */
    Round(Rows rows, Players &players, int first);

    /** Whose turn it is. */
    ///@{
    int current() const { return _current; }
    const Player &player() const { return _players[size_t(_current)]; }
    const Players &players() const { return _players; }
    ///@}

    /** What can be chosen in a turn; solving always can. */
    ///@{
    bool canSpin() const { return consonantsLeft() > 0; }
    bool canBuyVowel() const { return vowelsLeft() > 0 && player().score >= kVowelPrice; }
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

    /** The turn goes to the next seat. */
    void passTurn() { _current = (_current + 1) % int(_players.size()); }
    /** The player has solved it: their score for the round is added to their total. */
    void solve();
    /** Whether it's been solved. */
    bool solved() const { return _solved; }

private:
    Player &mine() { return _players[size_t(_current)]; }

    Players &_players;
    int _current = 0;
    bool _solved = false;
};

/** The bonus round's prizes. */
///@{
constexpr int kPrizes = 4;
/** What each is worth, in dollars (0x31e0). */
constexpr std::array<int, kPrizes> kPrizeWorth = {8000, 10500, 9750, 11200};
///@}
/** The letters given in the bonus round before its vowel. */
constexpr int kBonusConsonants = 5;

/** Who plays the bonus round: the seat whose total is more than both others', if there is one. */
std::optional<int> winnerOf(const Players &players);

/** A person has won a game: their total goes with what they won before. */
Champion champion(const Player &player);
/**
 * Puts a champion in the list, before anyone who has won as much.
 * @return Whether there was a place for them; if not, it's left as it was.
 */
bool addChampion(std::vector<Champion> &list, Champion champion);

} // namespace reluva::wof
