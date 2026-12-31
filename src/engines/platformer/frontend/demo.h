// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/formats/demo.h"
#include "engines/platformer/game/trial.h"
#include "engines/platformer/game/world.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace reluva::platformer {

/** A tick's controls as a demo keeps them, and back. */
///@{
DemoTick demoPresses(const Controls &in);
Controls demoControls(DemoTick presses);
///@}

/**
 * A tick's controls as a demo of the game records them: Next Weapon only
 * in a game with weapons and the item controls only in one with items, so
 * that a demo of a game without them has none of their letters, as one
 * recorded before there were any.
 */
DemoTick demoPresses(const Controls &in, const Project &project);

/** How long the engine's own demo plays, in ticks: twenty seconds. */
constexpr int kOwnDemoTicks = 20 * kTicksPerSecond;

/**
 * A demo playing on the title screen (docs/engines/platformer/systems/front-end.md#demos):
 * a recorded one's controls a tick at a time, or the engine's own player.
 * That one plays ahead on copies of the world, with the moves the editor's
 * Reach plays (TrialMove), and takes the one that brings it nearest its
 * goal without dying: the level's exit, or first the key, switch or gem
 * holder for a door shut in the way. It works out its next move a little
 * each tick while it plays the last, and gives up, ending the demo, when
 * it has got no nearer for a while. A life lost puts the player back where
 * the level was last started from, as the editor's try does, so that a
 * recording made there plays the same.
 */
class DemoPlay {
public:
    /**
     * @param world Its level, just made (and started at the demo's spot).
     * @param presses A recorded demo's, a tick each; empty for the engine's own player.
     */
    DemoPlay(World world, std::vector<DemoTick> presses);

    /**
     * Moves it on a tick. @return false once it's over: its presses or its
     * time run out, the level left, or the engine's own player stuck.
     */
    bool tick();
    /** The world it plays in. */
    ///@{
    const World &world() const { return _world; }
    World &world() { return _world; }
    ///@}

private:
    enum class Goal { kRight, kExit, kKey, kSwitch, kHolder }; // kRight: no exit, so it heads right, at any height
    // A move the engine's player tries: `before` held for `delay` ticks (-1 left, 0 nothing, 1 right), then `move`
    // toward `dir`; a shot first, if `shoot`.
    struct Try {
        TrialMove move;
        int dir;
        int delay;
        int before;
        bool shoot;
    };
    // A move played ahead: the controls it took, how many of them to play, how near it left the player, and the
    // world where the part played ends, to look on from.
    struct Plan {
        std::vector<Controls> controls;
        size_t keep = 0;
        int64_t score = 0;
        bool lives = false;
        std::optional<World> kept;
        Controls keptLast;
    };
    // The next move being worked out, from where the one playing ends.
    struct Search {
        World from;
        Controls last; // the tick's before it
        std::vector<Try> tries;
        size_t next = 0;
        Plan best;
    };

    Controls ownControls();
    void startSearch(const World &from, const Controls &last);
    void searchOn(size_t tries);
    void choose();
    void chooseGoal(const World &world);
    Plan play(const Try &t, const World &from, const Controls &last, bool further) const;
    int distance(const Player &p) const;

    World _world;
    std::vector<DemoTick> _presses;
    bool _own;
    size_t _at = 0;
    std::vector<Controls> _plan; // the engine's player's moves to play, from _planAt
    size_t _planAt = 0;
    Controls _last; // its last tick's
    std::optional<Search> _search;
    // Where it heads for, in units: the exit's feet, or a key's, a switch's or a gem holder's.
    Goal _goal = Goal::kRight;
    int _goalX = 0;
    int _goalY = 0;
    int _nearest = 0;     // the least distance to the goal it has been at
    int _sinceNearer = 0; // ticks since it got nearer
};

} // namespace reluva::platformer
