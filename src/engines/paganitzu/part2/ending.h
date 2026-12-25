// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/ui/storyteller.h"

namespace reluva::paganitzu::part2 {

/**
 * What the player sees once Part 2 is won
 * (docs/engines/paganitzu/systems/ending.md#part-2s). The scene must outlive it.
 */
class Ending : private Storyteller {
public:
    explicit Ending(Scene &scene) : Storyteller(scene) {}

    /** Tells it, and again for as long as the player asks to see it again. */
    void play();

private:
    void tell();
    void alAndOmigosh();
    void daggerFlies();
    void takeDagger();
    void daggerLeaves();
    void daggerHangs();
    void bob();
    void daggerStrikes();
    /** One move of something: draws it, and gives it a tick. */
    void move(const Surface &picture, Point at);

    // The dagger on its way up, turning over, down, and at Al.
    Surface _daggerDown;
    Surface _daggerTurning;
    Surface _daggerUp;
    Surface _daggerFlying;
    Surface _alStruck;
};

} // namespace reluva::paganitzu::part2
