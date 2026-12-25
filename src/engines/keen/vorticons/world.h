// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A level of episode 1 as it's played. See
// docs/engines/keen/systems/vorticons-steps.md.

#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/movement.h"
#include "engines/keen/vorticons/objects.h"

#include <cstdint>
#include <deque>

namespace reluva::keen::vorticons {

/** How a level ended. */
enum class LevelEnd {
    kDied,
    kExit,
    kTeleported, ///< To the far side of the map.
    kLitUp,      ///< By the button that destroys the earth.
    kToTitle,    ///< The player left.
};

/** A level, from its start to its end. */
class World {
public:
    /** `game` has to outlive it. */
    World(Game &game, int number);

    /** Plays it, and takes from the player's progress what's lost by dying. */
    LevelEnd play();

    /** As it all stands, for a record of what happens; Keen is the first of the objects. */
    ///@{
    const std::deque<Object> &objects() const { return _objects; }
    const std::deque<Thing> &things() const { return _things; }
    const Level &level() const { return _level; }
    int32_t viewX() const { return _view.x; }
    int32_t viewY() const { return _view.y; }
    const Controls &controls() const { return _controls; }
    ///@}
    /** Which level it is. */
    int number() const { return _number; }
    /** As the program numbers how it ends; 0 while it goes on. */
    int leaving() const { return _leaving; }
    /** Puts Keen somewhere else, with the view around him. */
    void placeKeen(int32_t x, int32_t y);

private:
    Object &keen() { return _objects.front(); }

    // The level.
    void placeObjects();
    uint16_t tileAt(int x, int y) const;
    uint16_t objectAt(int x, int y) const;
    void setTile(int x, int y, uint16_t tile);
    const TileInfo &infoAt(int x, int y) const;
    void step();
    void actAndMove(Object &o);
    /** Whether it's far from the view, and so sleeps or goes. */
    bool leftBehind(Object &o) const;
    bool comesIntoView(const Object &o) const;
    void viewKeen();
    void scroll();
    void draw();

    // What any object does.
    Object &addObject();
    Thing &addThing();
    void setBox(Object &o) const;
    static bool touch(const Box &a, const Box &b);
    void act(Object &o);
    void meet(Object &o, Object &other);
    void actThing(Thing &thing);
    void fall(Object &o) const;
    /** The same, by `change` a tick, to no more than `limit` either way. */
    void fallBy(Object &o, int limit, int change) const;
    /** Speeds it up along x by `change` a tick, to no more than Keen's fastest. */
    void accelerate(Object &o, int change) const;
    /** Moves it by its speed, but not into walls; gives the Sides that met one. */
    unsigned move(Object &o) const;

    // Keen (world_keen.cpp).
    void walk(Object &o);
    void crouch(Object &o);
    void air(Object &o);
    void shoot(Object &o);
    void pogoAir(Object &o);
    void pogoGround(Object &o);
    void frozen(Object &o);
    void leave(Object &o);
    void die(Object &o);
    void steer(Object &o, int change);
    void slowDown(Object &o, int change) const;
    void startCrouch(Object &o) const;
    void startShooting(Object &o) const;
    void startPogo(Object &o) const;
    void keepOnMap(Object &o);
    void killKeen();
    void keenMeets(Object &o, Object &other);
    bool pogoPressed() const { return _controls.pogo && !_lastControls.pogo; }

    // The tiles he touches (world_tiles.cpp).
    void touchTiles();
    void touchTile(int x, int y);
    void takePoints(int points);
    void openDoor(int x, int y);
    void slideDoor(Thing &thing);
    void useSwitch(const Object &o);
    void shakeEarth(const Object &o);
    void extendBridge(Thing &thing);
    void withdrawBridge(Thing &thing);
    void showMessage();

    // Shots (world_shots.cpp).
    void addKeenShot(const Object &o);
    void addTankShot(const Object &o, int speed);
    void startShot(Object &shot, const Object &from, int speed);
    void burst(Object &shot);
    void flyShot(Object &o);
    void shotMeets(Object &o, const Object &other, Kind ignored);

    // Creatures (episode1_creatures.cpp).
    void addCreature(int number, int x, int y);
    void actCreature(Object &o);
    void creatureMeets(Object &o, const Object &other);
    void kill(Object &o, int16_t picture, int pictures, int sound);
    void killVorticon(Object &o);
    int16_t towardsKeen(const Object &o, int speed) const;
    void turn(Object &o, unsigned sides, int speed) const;
    void yorpWalk(Object &o);
    void yorpLook(Object &o);
    void yorpStunned(Object &o);
    void gargWalk(Object &o);
    void gargLook(Object &o);
    void vorticonWalk(Object &o);
    void vorticonJump(Object &o);
    void vorticonLook(Object &o);
    void butlerWalk(Object &o);
    void butlerTurn(Object &o);
    void tankWalk(Object &o);
    void tankTurn(Object &o);
    void tankShoot(Object &o);
    void startTurn(Object &o, int speed) const;
    void iceFly(Object &o);
    void iceBitFly(Object &o);
    void throwIce(Thing &thing);
    void breakChain(Object &o);
    void dropStone(Thing &thing);

    Game &_game;
    Console &_console;
    Progress &_progress;
    Random &_random;
    const int _number;
    Level _level;

    // Neither moves what's in it when it grows: a new object can come while another acts.
    std::deque<Object> _objects;
    std::deque<Thing> _things;

    Controls _controls;
    Controls _lastControls;
    int _ticks = 0; // this step's
    View _view;
    // The tile that it was at when the step began.
    int _viewTileX = 0;
    int _viewTileY = 0;
    int32_t _keenRight = 0;
    int32_t _keenBottom = 0;

    int _facing = 1; // Keen's last speed: its sign is what counts
    bool _atSwitch = false;
    int _switchX = 0;
    int _switchY = 0;
    int _leaving = 0;
};

} // namespace reluva::keen::vorticons
