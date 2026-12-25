// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the endings of episodes 1 to 3 are made with. See
// docs/engines/keen/systems/vorticons-screen.md.

#include "engines/keen/vorticons/level.h"

#include <cstdint>

namespace reluva::keen::vorticons {

class Console;
struct Game;

/** A level with something going on in it that the player only watches. */
class Cutscene {
protected:
    /**
     * Both have to outlive it. `level` is where it puts the levels it's in,
     * and has the last of them afterwards, which is still what's shown.
     */
    Cutscene(Game &game, Level &level);
    ~Cutscene() = default;

    /** Goes to a level by its number, at the view's start. */
    void enter(int number);
    /** Shows the level from the view, with the sprites given since the last time. */
    void draw();
    /** One that the next draw() shows. */
    void addSprite(int32_t x, int32_t y, int number);
    /** Leaves what's shown for so many of the monitor's pictures, 70 a second. */
    void wait(int frames);
    /** Whether the player wants to see no more of it, by Escape. */
    bool skipped();

    /** Shows a window, by its frame's corners. */
    void window(int left, int top, int right, int bottom);
    /** Fills the last one with nothing. */
    void closeWindow();
    /** Writes lines that follow one another in the program, a letter at a time. */
    void say(uint16_t at, int lines);
    /** The view without parts of a tile across, as windows need it that fill the page. */
    void straighten();

    Game &_game;
    Console &_console;
    Level &_level;
    int32_t _viewX = 0;
    int32_t _viewY = 0;
};

} // namespace reluva::keen::vorticons
