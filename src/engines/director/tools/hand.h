// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "engines/director/battlegammon/rules.h"
#include "engines/director/player/player.h"

#include <cstdint>
#include <deque>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace reluva::director {

/**
 * Plays Battlegammon's boards as a person would, with the mouse and the
 * boxes' keys alone: it drags pieces, clicks the dice, the cube and undo,
 * and answers what is asked, till a game is won and the next one begun. For
 * both players, where both are people. Before each move it checks that the
 * pieces on the stage are where the rules have them. The rules and the
 * player outlive it.
 */
class Hand {
public:
    /** @param changesViews Whether it goes to the setup page now and then, for another view. */
    Hand(battlegammon::Rules &rules, const Player &player, uint32_t seed, bool changesViews)
        : _rules(rules), _player(player), _changesViews(changesViews), _luck(seed) {}

    /** What it does now, if anything. `changedAt` is when the screen last did. */
    std::optional<Event> next(uint64_t now, uint64_t changedAt);
    /** Whether the game is over, or it can't go on. */
    bool isDone() const { return _isDone; }
    /** Why it couldn't go on, or what was wrong on the stage; empty for nothing. */
    const std::string &fault() const { return _fault; }
    /** What there is to see just now: the film of a piece that dies or wins, by its number. Said once. */
    std::string takeSight(uint64_t now);
    /** How the game went, in a line. */
    std::string story() const;

private:
    struct Doing {
        uint64_t after = 0; ///< milliseconds since the one before
        Event event;
    };

    void decide(uint64_t now);
    void movePiece();
    void changeView();
    void click(Point at);
    void press(uint32_t key);
    void mouse(EventType type, Point at, uint64_t after);
    void look(uint64_t now);
    void checkStage();
    std::string filmOf() const;
    Point spriteAt(int channel) const;
    bool chance(uint32_t oneIn);

    battlegammon::Rules &_rules;
    const Player &_player;
    const bool _changesViews;
    std::mt19937 _luck;
    std::deque<Doing> _doing;
    uint64_t _didAt = 0;

    // To tell whether what it did changed anything.
    std::string _state;
    uint64_t _stateAt = 0;
    int _tries = 0;
    size_t _positions = 0; // how many the history had when last looked at

    std::string _film; // of a piece, now on the stage
    std::string _sight;
    uint64_t _sightAt = 0;

    int _moves = 0;
    int _hits = 0;
    int _undone = 0;
    int _refused = 0;
    int _doublings = 0;
    int _viewsChanged = 0;
    bool _isWon = false;
    bool _isDone = false;
    std::string _end;
    std::string _fault;
};

} // namespace reluva::director
