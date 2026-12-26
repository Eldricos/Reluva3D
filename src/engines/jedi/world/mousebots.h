// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/actor.h"
#include "engines/jedi/world/minds.h"

#include <cstdint>
#include <list>

namespace reluva::jedi {

/** The little robots that dash about once they've seen the player, and do no harm (0x3a6e4). */
class Mousebots {
public:
    Mousebots(Stage &stage, const Arms &arms) : _stage(stage), _arms(arms) {}

    void make(int object);
    /** What they decide to do, in their first turn in a frame. */
    void think();
    /** How they move, in their second (0x267a0). */
    void move();
    /** @return Whether the object is one of them. */
    bool tell(int object, const Notice &notice);

private:
    enum class State { kNew, kAsleep, kDashing, kDying, kGone };

    struct Mousebot {
        Mousebot(Stage &stage, int object) : object(object), drive(stage, object) {}

        int object;
        Drive drive;
        Course course;
        Fixed health = 0;
        State state = State::kNew;
        uint32_t next = 0; // when it's to do anything
        uint32_t seenAt = 0;
        bool turnsRight = false;
        bool isReversing = false;
        bool hasCried = false; // as it dies
    };

    void startDash(Mousebot &bot);
    void dash(Mousebot &bot);
    void chooseWay(Mousebot &bot);
    void die(Mousebot &bot);
    void squeak(const Mousebot &bot, const char *sound);

    Stage &_stage;
    Arms _arms;
    std::list<Mousebot> _bots; // the last made first
};

} // namespace reluva::jedi
