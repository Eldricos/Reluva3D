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
enum class LevelEnd;

/** What an episode's map is drawn with. */
struct MapArt {
    /** The tiles that cover up a level that's done: one, or the first of four from the top left on. */
    ///@{
    uint16_t done;
    uint16_t bigDone;
    ///@}
    int16_t keen; ///< His first sprite there: four each going right, down, left and up.
};

/** The map, and from it the levels, for as long as the player has lives. */
class Overworld {
public:
    /** `game` has to outlive it. */
    Overworld(Game &game, const MapArt &art);
    virtual ~Overworld() = default;

    /** Goes on from the player's progress to the game's end, or until the player goes to the title. */
    void play();

    /** For a record of what happens: the map as it stands, and what's seen of it. */
    ///@{
    const Level &level() const { return _level; }
    const View &view() const { return _view; }
    ///@}

protected:
    /** A place on the map with something to go into. */
    struct Entrance {
        int number = 0;
        int x = 0;
        int y = 0;
    };
    /** What the map's objects have besides a level's number while it's in the way. */
    static constexpr int kBlocked = 0x8000;

    // What each episode has of its own.

    /** Something else moves on the map, before Keen does; gives whether it carries him. */
    virtual bool moveOthers() { return false; }
    /** Keen has walked, but not yet gone into anything. */
    virtual void meetOthers() {}
    /** What else is drawn, over Keen. */
    virtual void drawOthers() {}
    /** Goes into one that isn't a level's; false for a level's. */
    virtual bool useEntrance(const Entrance &entrance) = 0;
    /** After a level that wasn't left for the title; gives whether that ends the game, once its ending is over. */
    virtual bool finish(LevelEnd end) = 0;
    /** The last Keen is gone; the level that he died in is what was shown last, but it's black. */
    virtual void loseGame() = 0;

    /** Until both are let go, with Keen where he is. */
    void waitForButtons();
    /** Puts him somewhere else, with the view around him. */
    void moveKeen(int32_t x, int32_t y);
    /** One of his sprites, where he is, for the next draw(). */
    void addKeen(int picture);
    /** Shows the map, with the sprites given since the last time. */
    void draw();
    /** The map's planes at a tile; outside them, one that stands for nothing. */
    ///@{
    uint16_t &tileAt(int x, int y);
    uint16_t &objectAt(int x, int y);
    ///@}

    Game &_game;
    Console &_console;
    Level _level;
    View _view;
    Object _keen;

private:
    void restore();
    void step();
    void walk(const Controls &controls);
    /** Keeps where he and the view are, for the next level's end and for saving. */
    void notePlace();
    Entrance entranceUnderKeen();
    void showLives();

    const MapArt _art;
    int _entering = 0;     // the level Keen goes into after this step
    uint16_t _outside = 0; // stands for places that aren't on the map
};

} // namespace reluva::keen::vorticons
