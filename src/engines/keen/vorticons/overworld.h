// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The map between the levels. See docs/engines/keen/systems/vorticons-map.md.

#include "engines/keen/vorticons/console.h"
#include "engines/keen/vorticons/level.h"
#include "engines/keen/vorticons/movement.h"
#include "engines/keen/vorticons/objects.h"

#include <cstdint>

namespace reluva::keen::vorticons {

struct Game;

/** The map, and from it the levels, for as long as the player has lives. */
class Overworld {
public:
    /** `game` has to outlive it. */
    explicit Overworld(Game &game);

    /** Goes on from the player's progress to the game's end, or until the player goes to the title. */
    void play();

    /** For a record of what happens: the map as it stands, and what's seen of it. */
    ///@{
    const Level &level() const { return _level; }
    const View &view() const { return _view; }
    ///@}

private:
    /** A place on the map with something to go into. */
    struct Entrance {
        int number = 0;
        int x = 0;
        int y = 0;
    };

    void restore();
    void step();
    void walk(const Controls &controls);
    /** Keeps where he and the view are, for the next level's end and for saving. */
    void notePlace();
    Entrance entranceUnderKeen();
    /** Goes into one that isn't a level's; false for a level's. */
    bool useEntrance(const Entrance &entrance);
    void teleport(int from, int to);
    void teleportFromLevel();
    /** A teleporter at a place on the map at work. */
    void flicker(int x, int y, bool light);
    void waitForButtons();
    void showMissingParts();
    void showLives();
    void moveKeen(int32_t x, int32_t y);
    void drawKeen(int picture);
    void draw();
    uint16_t &tileAt(int x, int y);
    uint16_t &objectAt(int x, int y);

    Game &_game;
    Console &_console;
    Level _level;
    View _view;
    Object _keen;
    int _entering = 0;     // the level Keen goes into after this step
    uint16_t _outside = 0; // stands for places that aren't on the map
};

} // namespace reluva::keen::vorticons
