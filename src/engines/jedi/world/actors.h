// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/actor.h"
#include "engines/jedi/world/minds.h"
#include "engines/jedi/world/turns.h"

#include <cstdint>
#include <list>

namespace reluva::jedi {

/** The enemies of a mission, and what else in it can be broken (0x25ef8, 0x32450). */
class Actors {
public:
    Actors(Stage &stage, const Arms &arms) : _stage(stage), _arms(arms) {}

    /** Gives an object of the level what its logic says. @return Whether it's one of theirs. */
    bool make(int object);
    /**
     * The same for one that comes into a mission as it's played.
     * @param sleepsAt The clock when it goes to sleep, or Part::kNever.
     */
    void makeAwake(int object, uint32_t sleepsAt);
    /** Gives a land mine what it has besides being a shot: it falls, and bursts when hit (0x3331d). */
    void makeMine(int object);
    /** To be called before an object goes. */
    void forget(int object);
    /** Their turn in the first frame, in which their task only starts (0x25f0e). */
    void start() { _turns.end(_stage.clock, _stage.state.cheats.isStill); }
    /** The same in the others. */
    void run();
    /** @return Whether the object is one of theirs. */
    bool tell(int object, const Notice &notice);

private:
    /** Has one that's asleep notice what's about it. */
    void lookAbout(Actor &actor);
    void wake(Actor &actor);

    Stage &_stage;
    Arms _arms;
    std::list<Actor> _actors;
    HeldTurns _turns;
    uint32_t _nextAlert = 0;
    /** Which of their sounds comes next. */
    ///@{
    size_t _officer = 0;
    size_t _trooper = 0;
    ///@}
};

} // namespace reluva::jedi
