// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/actors.h"
#include "engines/jedi/world/loner.h"

#include <list>
#include <memory>
#include <optional>

namespace reluva::jedi {

/** All of a mission's that have a task of their own. */
class Loners {
public:
    Loners(Stage &stage, const Arms &arms, Actors &actors) : _stage(stage), _arms(arms), _actors(actors) {}

    /** Gives an object of the level what its logic says, if that's one of theirs. */
    void make(int object);
    /**
     * Their first turn in a frame. @return Whether the others may have theirs.
     * As in the original they may not when the thing put last into the level,
     * of those that act, fly or sound by themselves, ends in its own turn (0x1d83e).
     */
    bool think();
    /** Their second, for those that move. */
    void move();
    /** @return As Loner::heed. */
    std::optional<int> tell(int object, const Notice &notice);
    /** Tells what makes enemies in a sector whether to go on (0x5add0). */
    void turnOn(int sector, bool isOn);
    /** To be called before an object goes. */
    void forget(int object);

private:
    std::unique_ptr<Loner> loner(int object) const;

    Stage &_stage;
    Arms _arms;
    Actors &_actors;
    std::list<std::unique_ptr<Loner>> _loners; // the last made first
    HeldTurns _moves;
};

} // namespace reluva::jedi
