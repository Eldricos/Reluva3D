// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/game/solution.h"
#include "engines/tilepuzzle/game/world.h"

#include <string>
#include <vector>

namespace reluva::tilepuzzle {

/**
 * A level being played, that can go back a move at a time. The same moves
 * always end the same way, so going back is playing it again up to there,
 * from the last of the copies kept along the way.
 */
class Playthrough {
public:
    /** The level at its start. */
    explicit Playthrough(const Level &level);

    /** Goes on by one tick, as World::tick(). */
    void tick(Direction held);
    /**
     * Goes back to where the last move set off, or with no moves left to
     * the start. False if it's there already.
     */
    bool rewind();

    /** The level as it stands. */
    const World &world() const { return _world; }
    /** What has been held so far; what was taken back isn't in it. */
    const Recording &recording() const { return _recording; }

private:
    World _world;
    Recording _recording;
    std::vector<int> _moves;       // the tick each of them set off on
    std::vector<World> _keyframes; // the first is the start
    int _interval;                 // ticks from one to the next
};

/** A level played as a recording has it, up to that many ticks or to where the game is over. */
Playthrough playedTo(const Level &level, const Recording &run, int ticks);

/** A recording that beats its level, to be watched. */
class Replay {
public:
    /** The level at its start. */
    Replay(const Level &level, const std::string &run);
    /** Goes on by one tick. */
    void tick() { _world.tick(_run.next(_at)); }
    /** The level as it stands. */
    const World &world() const { return _world; }

private:
    World _world;
    Recording _run;
    Recording::Place _at;
};

/** A recording on a level, to be looked at from any place in it, whether it beats the level or not. */
class Reel {
public:
    /** Plays it through once, and stops at the start. */
    Reel(const Level &level, const std::string &run);

    /** How many ticks it takes, to where the game is over or nothing more will happen. */
    int length() const { return _length; }
    /** Where each move sets off, in ticks. */
    const std::vector<int> &moves() const { return _moves; }
    /** What's held on each tick, all of it. */
    const Recording &recording() const { return _run; }
    /** Goes to that many ticks from the start, or as near as there is. */
    void go(int ticks);
    /** The level as it stands there; its happened() is the last tick's only after going on by one. */
    const World &world() const { return _world; }

private:
    World _world;
    Recording _run;
    std::vector<int> _moves;
    std::vector<World> _keyframes; // the first is the start
    int _interval = 0;             // ticks from one to the next
    int _length = 0;
};

/** Where a recording has the player after each tick, the start first: what a ghost follows. */
std::vector<Mover> playerPath(const Level &level, const std::string &run);

} // namespace reluva::tilepuzzle
