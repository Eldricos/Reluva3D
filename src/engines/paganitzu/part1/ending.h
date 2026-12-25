// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/ui/storyteller.h"

#include <array>

namespace reluva::paganitzu::part1 {

/**
 * What the player sees once Part 1 is won
 * (docs/engines/paganitzu/systems/ending.md). The scene must outlive it.
 */
class Ending : private Storyteller {
public:
    explicit Ending(Scene &scene);

    /** Tells it, and again for as long as the player asks to see it again. */
    void play();

private:
    static constexpr int kStars = 5;

    void tell();

    void sphereRises();
    void sphereFrees();
    void sphereTalks();
    void sphereFades();

    void hover();
    void drift();
    void speak(int message, int moves);
    void moveSphere();
    void scatterStars(Rect area);
    void eraseStars();
    void nextFrame();
    void setSphereColors(int dim, int middle, int bright);

    std::array<Surface, 3> _sphere;
    int _frame = 0; // of the sphere's four; goes on where it was when the ending is told again
    Point _at;
    int _speed = 0; // down, in pixels a move
    int _pull = 0;  // what's added to it each time
    std::array<Point, kStars> _stars;
};

} // namespace reluva::paganitzu::part1
