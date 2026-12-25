// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/ui/scene.h"

#include <array>
#include <string_view>

namespace reluva::paganitzu {

/**
 * What the player sees once Part 1 is won
 * (docs/engines/paganitzu/systems/ending.md). The scene must outlive it.
 */
class Ending {
public:
    explicit Ending(Scene &scene);

    /** Tells it, and again for as long as the player asks to see it again. */
    void play();

private:
    static constexpr int kStars = 5;

    void tell();
    bool askAgain();
    void still(std::string_view picture, Point at);
    void write(int message, bool erases);
    void say(int message) { write(message, false); }
    void sayFor(int message, int seconds);
    void unsay(int message) { write(message, true); }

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

    void lightning(std::string_view pattern);
    void flash();
    void thunder();

    Scene &_scene;
    Console &_console;
    Painter &_screen;
    std::array<Surface, 3> _sphere;
    int _frame = 0; // of the sphere's four; goes on where it was when the ending is told again
    Point _at;
    int _speed = 0; // down, in pixels a move
    int _pull = 0;  // what's added to it each time
    std::array<Point, kStars> _stars;
};

} // namespace reluva::paganitzu
