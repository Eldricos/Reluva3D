// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace reluva::director::battlegammon {

/** Black is 0 and white 1, as the scripts number the players. */
constexpr int kBlack = 0;
constexpr int kWhite = 1;
constexpr int kPlayers = 2;

constexpr int otherThan(int who) {
    return 1 - who;
}

/** The points as a player goes over them: the bar, 1 to 24, and the pieces borne off. */
constexpr int kBar = 0;
constexpr int kFirstHome = 19; ///< the first point of the player's home table
constexpr int kBorneOff = 25;
constexpr int kPoints = 26;

/** How many pieces are on each point. */
using Counts = std::array<int, kPoints>;

/** The board as a player sees it: both players' pieces by that player's points. */
struct Side {
    Counts own = {};
    Counts others = {}; ///< the other player's: their bar is 25 here, and the pieces they bore off 0

    bool isAllHome() const;
};

/** A piece's move, by its player's points; none if both are the same. */
struct Step {
    int from = 0;
    int to = 0;

    bool any() const { return from != to; }
};

/** The pieces on the board (docs/engines/director/games/battlegammon/systems/rules.md). */
class Board {
public:
    void clear() { _side = {}; }
    void setOpening();

    Side seenBy(int who) const;
    void set(int who, const Side &side);
    void add(int who, int point);
    /** Moves a player's piece, if there is one. The other's piece there stays: see hit(). */
    void move(int who, Step step);
    /** Puts the other player's piece on their bar, if it is alone on a point. Says whether it was. */
    bool hit(int who, int point);
    /**
     * How many of a player's pieces come before those on a point, as the scripts number them: along black's
     * points, then those borne off, then those on the bar.
     */
    int piecesBefore(int who, int point) const;

private:
    Side _side; // as black sees it
};

/** The dice: those left to play, 0 for one played. A double is four. */
class Dice {
public:
    /** Puts two dice down, as just thrown. */
    void put(int first, int second);

    const std::array<int, 4> &left() const { return _left; }
    void setLeft(const std::array<int, 4> &left) { _left = left; }
    bool has(int number) const;
    bool areAllPlayed() const;
    /** The highest that is no lower than this; 0 if there's none. */
    int highestFrom(int number) const;
    void play(int number);

private:
    std::array<int, 4> _left = {};
};

/** A piece's move with one die, and the one that can follow with the other. */
struct Play {
    Step first;
    Step second;
};

/** The board and the dice of a turn, with what may be moved. */
class Turn {
public:
    Board board;
    Dice dice;
    /** The points, as the mover goes over them, where the last move hit a piece: four at most. */
    std::vector<int> hits;

    /** Whether a piece can make this move with the dice left, one or several of them. */
    bool canMove(int who, Step step) const;
    /**
     * As canMove(), and plays the dice and hits the pieces on the way, by the way that hits the most. The piece
     * itself stays, for the caller to move.
     */
    bool play(int who, Step step);
    /** What can be done with the two dice, in either order. */
    std::vector<Play> plays(int who) const;

private:
    int follow(int who, bool plays, Step step, const std::array<int, 4> &dice);
    int best(int who, bool plays, Step step);
    void addPlays(int who, int first, int second, std::vector<Play> &out) const;
};

} // namespace reluva::director::battlegammon
