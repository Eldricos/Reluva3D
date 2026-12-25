// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What's shown around the rounds, under the board or in place of it: the
// title, the players' questions, the champions, the prizes, and how the
// bonus round came out (docs/engines/wof/systems/screen.md).

#include "engines/wof/formats/champions.h"
#include "engines/wof/game/shapes.h"
#include "engines/wof/game_data.h"
#include "graphics/draw.h"

#include <cstddef>
#include <span>
#include <string>

namespace reluva::wof {

/** Draws them on the game's screen. It knows none of the rules. */
class Panels {
public:
    /** Both must outlive it. */
    Panels(Surface &surface, const GameData &data) : _surface(surface), _data(data) {}

    /** Blacks out all of the screen, or what's under the board. */
    ///@{
    void clear();
    void clearUnderBoard();
    ///@}
    /** Whose game it is, under the title's board. */
    void drawTitle();

    /** What's asked of the players as a game starts, a person at a time from 0. */
    ///@{
    void askPeople();
    void askReturning(int seat);
    void askName(int seat);
    ///@}
    /** A name as it's typed, by the place in it, from 0; the star can be past the last. */
    ///@{
    void drawStar(int place);
    void eraseStar(int place);
    void drawLetter(int place, char letter);
    void eraseLetter(int place, char letter);
    void clearName();
    ///@}

    /** The champions list, on a screen of its own. */
    void drawChampions(std::span<const Champion> champions);
    /** Asks which of them a player is. */
    void askChampion();
    /** Shows one as chosen by turning the colours over; the same again turns them back. */
    void markChampion(int place);

    /** The bonus round's prizes, for its player to choose from. */
    void askPrize(const std::string &player);
    /** Shows one as chosen, as markChampion() does. */
    void markPrize(int prize);
    /** The bonus round's letters, as they're asked for, given and taken back. */
    ///@{
    void askConsonants();
    void drawConsonant(int place, char letter);
    void eraseConsonant(int place);
    void clearConsonantsAsked();
    void askVowel();
    void drawVowel(char letter);
    void eraseVowel();
    void clearVowelAsked();
    ///@}
    /** Whether the player won the prize, and their total. */
    void drawOutcome(const std::string &player, bool won, int prize, int total);
    /** One of three reasons why a computer's player won't play the bonus round. */
    void drawExcuse(const std::string &player, int excuse);

private:
    void say(int x, int y, const std::string &text, Ink ink);
    void say(int x, int y, size_t text, Ink ink) { say(x, y, _data.program.text(text), ink); }
    void letterBox(int x, Ink box, char letter);

    Surface &_surface;
    const GameData &_data;
};

} // namespace reluva::wof
