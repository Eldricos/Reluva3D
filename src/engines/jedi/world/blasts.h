// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/stage.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <vector>

namespace reluva::jedi {

/** Sprites that go through the frames of an action by the clock (0x4c00c, 0x4c1c8). */
class Animations {
public:
    explicit Animations(Stage &stage) : _stage(stage) {}

    /** @param times How often, after which the object is gone; 0 for ever. */
    void start(int object, int times);
    /** To be called before an object goes. */
    void forget(int object);
    /** One frame of the game. */
    void run();
    /** How many of a file's are going on. */
    int countOf(const Look &look) const;

private:
    struct Running {
        int object = -1;
        int times = 0;
        int last = 0; // frame
        uint32_t period = 0;
        uint32_t next = 0;
    };

    Stage &_stage;
    std::vector<Running> _running;
};

/** The original's explosions, by its numbers for them (0xfeebc). */
struct Blast {
    enum Kind : int {
        kNone = -1,
        kSpark = 0,
        kDetonator = 1,
        kRepeater = 2,
        kMortar = 3,
        kConcussion = 4,
        kConcussionHit = 5, // one that struck somebody
        kMissile = 6,
        kProbe = 7,
        kPunch = 8,
        kPlasma = 9,
        kBullet = 10,
        kMine = 11,
        kLandMine = 12,
        kSilent = 13,
        kSplash = 14,
        kGenerator = 15,
        kGeneratorSmall = 16,
        kFireball = 17,
    };
};

/**
 * What goes off: seen, heard, and felt by all near it
 * (docs/engines/jedi/games/darkforces/systems/fighting.md).
 */
class Blasts {
public:
    Blasts(Stage &stage, Animations &animations) : _stage(stage), _animations(animations) {}

    /** Sets one off in the blasts' next turn. @param by Who isn't hurt by it; -1 for nobody. */
    void start(int kind, int sector, const Vector3 &place, int by);
    /** The blasts' turn in a frame (0x4b890). */
    void run();

    /** Called for a thrown mine that one is near, with how many ticks it has left. */
    void onMine(std::function<void(int object, int ticks)> light) { _lightMine = std::move(light); }

private:
    struct Pending {
        int kind = Blast::kNone;
        int sector = -1;
        Vector3 place;
        int by = -1;
    };

    void setOff(const Pending &blast);
    void show(const Pending &blast);
    void harm(const Pending &blast, int object);

    Stage &_stage;
    Animations &_animations;
    std::deque<Pending> _pending;
    std::function<void(int, int)> _lightMine;
};

} // namespace reluva::jedi
