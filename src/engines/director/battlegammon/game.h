// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/director/battlegammon/board.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace reluva::director::battlegammon {

/** The most that's kept, so that no number overflows; the library has no end. */
///@{
constexpr int kMostDoublings = 20;
constexpr int kMostScore = 1'000'000'000;
///@}

/** What a saved game has beside its players and positions. */
struct Table {
    int board = 0; ///< 1 the canyon, 2 the spaceship, 3 the castle
    bool is3D = false;
    bool homeOnTheRight = true;
};

struct GamePlayer {
    int level = 0; ///< 0 for a person, 1 to 3 for the computer
    int score = 0;
    std::string name;
};

/** The game as it was after a throw or a move, for undo and for saved games. */
struct Position {
    int turn = kBlack;
    std::optional<int> lastDoubler;
    Board board;
    bool turnIsOver = false;
    int doublings = 0;
    std::array<int, 4> left = {};   ///< the dice not yet played
    std::array<int, 4> thrown = {}; ///< and as they fell
    std::string message;
};

/** A piece as the scripts are to show it: which of its player's it is, and its place in a pile. */
struct ShownPiece {
    int number = 0;
    int point = 0; ///< as its player goes over them
    int place = 0; ///< in the pile, from the board's edge
};

/** What the scripts are to show after a command. */
struct Shown {
    int turn = kBlack;   ///< whose move or victory it is
    bool goesOn = false; ///< the computer has more to do
    bool isWon = false;
    bool cannotMove = false; ///< the turn is over with dice left
    bool isNewThrow = false;
    bool mayDouble = false; ///< a person may offer to
    bool isAsked = false;   ///< a person is to take or refuse a double
    /** Who offers, as the scripts ask it: 0 the computer, 1 black and 2 white. */
    int asker = 0;
    std::optional<int> lastDoubler;

    /** The piece that moved, from and to. */
    std::array<ShownPiece, 2> moved;
    bool isMoving = false; ///< it is the computer's, to be moved on the stage; people move their own
    struct Hit {
        int number = 0;          ///< the piece, of the other player's
        int barPlace = 0;        ///< where it goes
        bool isOnTheWay = false; ///< the mover went on from there
    };
    std::vector<Hit> hits;
};

/**
 * A game of backgammon as Battlegammon's library plays it
 * (docs/engines/director/games/battlegammon/systems/rules.md): whose turn it
 * is, the stake, the score and undo. Each command changes shown().
 */
class Game {
public:
    /** @param seed Gives each game the start of its random numbers. */
    explicit Game(std::function<uint32_t()> seed) : _seed(std::move(seed)) {}

    /** A new game, black's turn first. */
    void start(const std::array<GamePlayer, kPlayers> &players);
    /** Goes on with a saved game; there's one position at least. */
    void resume(const std::array<GamePlayer, kPlayers> &players, std::vector<Position> history);

    /** Where the player has put the pieces, for next(). */
    Board &placed() { return _turn.board; }
    /** Plays the move that was made on placed(), if it is allowed; or one of the computer's. */
    void next();
    /**
     * Throws the dice for the next player, or starts another game after a victory.
     * @param onlyComputer Not if it is a person's turn to throw.
     */
    void changeTurn(bool onlyComputer);
    /** Offers to double the stake; or, if `offers` is false, answers the offer made. */
    void doubleStake(bool offers, bool takes);
    bool canUndo() const;
    void undo();
    /** Has nothing new to show. */
    void refresh() { show({}); }

    const std::array<GamePlayer, kPlayers> &players() const { return _players; }
    /** The board as it is shown. */
    const Board &board() const { return _board; }
    /** Where its random numbers have come to, to check them by. */
    uint32_t random() const { return _random; }
    const Shown &shown() const { return _shown; }
    /** Every position from the game's start. */
    const std::vector<Position> &history() const { return _history; }

    int turn() const { return _whose; }
    bool turnIsOver() const { return _turnIsOver; }
    int doublings() const { return _doublings; }
    const std::array<int, 4> &diceLeft() const { return _turn.dice.left(); }
    const std::array<int, 4> &diceThrown() const { return _thrown; }
    const std::string &message() const { return _message; }

private:
    bool isComputer(int who) const { return _players[size_t(who)].level != 0; }
    void begin();
    void throwDice();
    void keep();
    void restore(const Position &position);
    void show(Step moved);
    void score();
    int asker() const;
    Step moveComputer();
    void letComputersDouble();
    void sayWaiting();

    std::function<uint32_t()> _seed;
    uint32_t _random = 1;
    std::array<GamePlayer, kPlayers> _players;
    std::vector<Position> _history;

    Board _board;
    Turn _turn; // its board is ahead of the one shown
    std::array<int, 4> _thrown = {};
    bool _isNewThrow = false;
    int _whose = kBlack;
    bool _turnIsOver = false;
    bool _isWon = false;
    int _pointsWon = 0; ///< in the score already
    int _doublings = 0;
    std::optional<int> _lastDoubler;
    bool _hasDoubled = false; // since the dice were last thrown
    bool _isAsked = false;
    std::array<bool, kPlayers> _givenUp = {}; // whose double was refused: they win
    std::string _message;
    Shown _shown;
};

} // namespace reluva::director::battlegammon
