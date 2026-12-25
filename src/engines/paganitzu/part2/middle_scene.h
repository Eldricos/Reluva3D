// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/ui/storyteller.h"

#include <initializer_list>

namespace reluva::paganitzu::part2 {

/**
 * What Part 2 tells between its rooms 10 and 11: Al meets a skull
 * (docs/engines/paganitzu/systems/ending.md#part-2s-middle-scene). The
 * scene must outlive it.
 */
class MiddleScene : private Storyteller {
public:
    explicit MiddleScene(Scene &scene) : Storyteller(scene) {}

    /** Tells it, or as much as the player wants of it. */
    void play();

private:
    void alEnters();
    void takeAlAway();
    void skullSays(std::initializer_list<int> messages);
    /** So many times six pictures of the flames beside the skull. */
    void burn(int times);
    /** Something said beside Al's face, who blinks now and then. */
    void think(int message, int seconds);
    void alLeaves();
    /** False once the player has had enough. */
    bool goesOn();

    bool _isSkipped = false;
};

} // namespace reluva::paganitzu::part2
