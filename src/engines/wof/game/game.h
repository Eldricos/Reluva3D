// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/wof/formats/champions.h"
#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game/answer.h"
#include "engines/wof/game/bonus_play.h"
#include "engines/wof/game/flow.h"
#include "engines/wof/game/new_players.h"
#include "engines/wof/game/panels.h"
#include "engines/wof/game/round_play.h"
#include "engines/wof/game/stage.h"
#include "engines/wof/game_data.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace reluva::wof {

/** Told what goes on from one run to the next, each time the original writes it to its files. */
struct Keeper {
    std::function<void(const Puzzles &)> puzzles = [](const Puzzles &) {};
    std::function<void(const std::vector<Champion> &)> champions = [](const std::vector<Champion> &) {};
};

/**
 * Wheel of Fortune from its title until the player leaves: game after game,
 * by the keys and the time it's given (docs/engines/wof/systems/playing.md).
 */
class Game {
public:
    /** `data` must outlive it, and isn't changed. */
    Game(const GameData &data, Sounds sounds, Keeper keeper = {});

    /** Shows the title. */
    void start(uint64_t nowMs);
    /** A key pressed. */
    void handleKey(uint32_t key, uint64_t nowMs) { _stage.flow.handleKey(key, nowMs); }
    /** Plays on to `nowMs`. */
    void update(uint64_t nowMs) { _stage.flow.update(nowMs); }

    /** The screen as it is now. */
    const Surface &screen() const { return _stage.screen.surface(); }
    /** What's being asked. */
    Question question() const { return _stage.flow.question(); }
    /** Whether the player has left. */
    bool left() const { return _stage.flow.left(); }
    /** Whether a puzzle is being played, which someone who stops the clock could go on thinking about. */
    bool isPuzzleOpen() const { return _puzzleOpen; }
    /** Who's playing. */
    const Players &players() const { return _stage.players; }
    /** For tools that play by themselves. */
    ///@{
    Chance &chance() { return _stage.chance; }
    /** What a person has typed of the answer; null unless it's asked for. */
    const Answer *answer() const { return _stage.answer; }
    ///@}

private:
    void showTitle();
    void newGame();
    void pickPuzzles();
    Puzzle puzzle(int number) const;
    void playRound(int number);
    void endRounds();
    void playBonus(int winner);
    void decline(int winner);
    void askAgain();
    void showChampions();

    Stage _stage;
    Keeper _keeper;
    Panels _panels;
    Puzzles _puzzles;
    std::vector<Champion> _champions; // as the original's file has them
    std::vector<Champion> _others;    // those of them who aren't playing
    NewPlayers _newPlayers;
    RoundPlay _round;
    BonusPlay _bonus;
    int _game = 0; // the puzzles'
    bool _puzzleOpen = false;
};

} // namespace reluva::wof
