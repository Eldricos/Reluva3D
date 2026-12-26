// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A level as it's played, by the rules that episodes 1 to 3 share. See
// docs/engines/keen/systems/vorticons-steps.md.

#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/level.h"
#include "engines/keen/vorticons/movement.h"
#include "engines/keen/vorticons/objects.h"

#include <array>
#include <cstdint>
#include <deque>
#include <span>

namespace reluva::keen::vorticons {

/** How a level ended. */
enum class LevelEnd {
    kDied,
    kExit,
    kTeleported, ///< To the far side of the map.
    kLitUp,      ///< By the button that destroys the earth.
    kToTitle,    ///< The player left.
};

/** What an episode's levels have in place of the others', for World's own rules. */
struct LevelRules {
    /** What there is, by the numbers that the program knows them by. */
    ///@{
    std::span<const Kind> kinds;
    std::span<const ThingKind> things;
    ///@}
    int firstToGo; ///< Kinds from this number on go when they're left behind; the others sleep.

    // Sprites.
    int16_t shot;
    int16_t enemyShot;
    int16_t burstOne;
    int16_t burstOther;
    int16_t thawed; ///< Keen, once he isn't frozen any more.

    int thawing;       ///< How long that lasts, in ticks.
    int frozenSlowing; ///< How much a frozen Keen slows down in a tick.

    /** The creatures that others' shots go through. */
    std::array<Kind, 2> shooters;
    /** Vorticons don't jump in the dark, but do where the ground ends, and have two pictures as they die, not six. */
    bool laterVorticons;

    /** The exit's door, drawn over Keen as he leaves: its left tile, and the one after it. */
    std::array<uint16_t, 2> doorway;
};

/** What a level's statue says, and its window. */
struct Message {
    uint16_t at; ///< Where its lines are in the program.
    int lines;
    int width;
    int height;
    int lastRow; ///< The line under it, counted from the window's middle.
};

/** A level, from its start to its end. */
class World {
public:
    /** Both have to outlive it. */
    World(Game &game, int number, const LevelRules &rules);
    virtual ~World() = default;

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
    /** The program's numbers for what they are. */
    int numberOf(Kind kind) const;
    int numberOf(ThingKind kind) const;
    ///@}
    /** Which level it is. */
    int number() const { return _number; }
    /** As the program numbers how it ends; 0 while it goes on. */
    int leaving() const { return _leaving; }
    /** Puts Keen somewhere else, with the view around him. */
    void placeKeen(int32_t x, int32_t y);

protected:
    // What each episode has of its own.

    /** Puts what a level's plane of objects has by a number, not Keen's, at a tile. */
    virtual void addCreature(int number, int x, int y) = 0;
    /** One of the Actions that no other episode has. */
    virtual void actOwn(Object &o) = 0;
    /** What one of its creatures does when another object touches it. */
    virtual void meetOwn(Object &o, const Object &other) = 0;
    /** What others do to Keen. */
    virtual void keenMeets(Object &o, Object &other) = 0;
    /** One of the ThingActions that no other episode has. */
    virtual void actOwnThing(Thing &thing) = 0;
    /** An object that comes into view, before it acts. */
    virtual void wake(Object &) {}
    /** Whether one goes on however far from the view it is. */
    virtual bool neverSleeps(const Object &) const { return false; }
    /** Keen touches a tile whose behaviour only this episode has. */
    virtual void touchOwnTile(int /*does*/, int /*x*/, int /*y*/) {}
    /** The tile that's left where something was taken by a behaviour. */
    virtual uint16_t tileLeft(int x, int y, int does) const = 0;
    /** The two that are left where a door was, its top one at a place. */
    virtual uint16_t doorLeft(int x, int y) const;
    /** What this level's statue says; nothing if `width` is 0. */
    virtual Message message() const { return {}; }
    /** After the sprites are gathered for the picture, and before the tiles are looked at. */
    virtual void afterSprites() {}
    /** After a step is shown. */
    virtual void afterStep() {}
    /** Takes back what was found in this level, once Keen has died. */
    virtual void loseFinds() {}

    /** The first of the objects. */
    ///@{
    Object &keen() { return _objects.front(); }
    const Object &keen() const { return _objects.front(); }
    ///@}

    /** The level's planes at a tile, 0 outside them, and what its tile there does. */
    ///@{
    uint16_t tileAt(int x, int y) const;
    uint16_t objectAt(int x, int y) const;
    void setTile(int x, int y, uint16_t tile);
    const TileInfo &infoAt(int x, int y) const;
    ///@}

    /** A new one, in the first free place. */
    ///@{
    Object &addObject();
    Thing &addThing();
    ///@}
    /** Has it speed up downwards; move() has to follow. */
    void fall(Object &o) const;
    /** Moves it by its speed, but not into walls; gives the Sides that met one. */
    unsigned move(Object &o) const;
    /** Shows the level, with the sprites given since the last time. */
    void draw();

    // Keen (world_keen.cpp).
    /** Whether nothing kills him. */
    bool isSafe() const { return _game.god || _game.ankh; }
    /** Unless he's safe. */
    void killKeen();
    /** Something that moves pushes him along. */
    void pushKeen(Object &o, const Object &other);
    /** Something holds him up if he's over it, and otherwise is in his way. */
    void carryKeen(Object &o, const Object &other);
    /** Moves him by his move once more, for something that he touches, and the view with him. */
    void moveKeen(Object &o);
    /** He takes on another's speeds, and can do nothing for so long. */
    void freezeKeen(Object &o, const Object &other, int ticks);

    // Tiles (world_tiles.cpp).
    /** Gives the player points, and at times another Keen for them. */
    void takePoints(int points);

    // Shots (world_shots.cpp).
    /** One that isn't Keen's, from a place in a creature, whose shots are so far below it. */
    void addEnemyShot(int32_t x, int32_t y, int32_t below, int speed);
    /** Sends it off from there; against a wall it goes no further. */
    void startShot(Object &shot, int32_t x, int32_t y, int speed);
    /** Has it show that it has hit something, and then go. */
    void burst(Object &shot);
    /** The same where a tile is, which another takes the place of. */
    void burstTile(int x, int y, uint16_t tile);
    /** Any shot's flight, until a wall. */
    void flyShot(Object &o);

    // Creatures of more than one episode (world_creatures.cpp).
    /** Whether it's a shot, whoever's. */
    static bool isShot(const Object &o) { return o.kind == Kind::kShot || o.kind == Kind::kEnemyShot; }
    /** It dies: `pictures` from `picture` on, and then it lies there. */
    void kill(Object &o, int16_t picture, int pictures);
    /** The same, with a sound. */
    void kill(Object &o, int16_t picture, int pictures, int sound);
    /** A speed, with the sign that takes it there. */
    int16_t towardsKeen(const Object &o, int speed) const;
    /** Back from a wall at one of its Sides, at a speed. */
    void turn(Object &o, unsigned sides, int speed) const;
    /** The border round the picture goes through colours for a while. */
    void startFlash();
    /**
     * A Vorticon. Its sprites from `first` on are four walking to the left
     * and four to the right, four looking about, of which the third also
     * jumps to the right and the fourth to the left, and those dying.
     */
    ///@{
    void actVorticon(Object &o, int16_t first);
    void killVorticon(Object &o, int16_t first);
    static constexpr int kVorticonSpeed = 0x5a;
    static constexpr int kVorticonLook = 8; ///< Where the ones that look are.
    ///@}
    /**
     * A youth. Its sprites from `first` on are three running to the left and
     * one jumping there, as many to the right, and two dying.
     */
    ///@{
    void actYouth(Object &o, int16_t first);
    void killYouth(Object &o, int16_t first);
    static constexpr int kYouthSpeed = 0xfa;
    ///@}

    Game &_game;
    Console &_console;
    Progress &_progress;
    Random &_random;
    const int _number;

    // Neither moves what's in it when it grows: a new object can come while another acts.
    std::deque<Object> _objects;
    std::deque<Thing> _things;

    int _ticks = 0; // this step's
    // The tile that the view was at when the step began.
    int _viewTileX = 0;
    int _viewTileY = 0;
    int _leaving = 0;
    bool _keenAlone = false; // whether every other object goes, once the two that touch have met
    Controls _lastControls;  // the step's before

private:
    void placeObjects();
    void step();
    void actAndMove(Object &o);
    /** Whether it's far from the view, and so sleeps or goes. */
    bool leftBehind(Object &o) const;
    bool comesIntoView(const Object &o) const;
    void viewKeen();
    void scroll();
    void setBox(Object &o) const;
    static bool touch(const Box &a, const Box &b);
    void act(Object &o);
    void meet(Object &o, Object &other);
    void actThing(Thing &thing);
    void flashBorder(Thing &thing);
    /** As fall(), by `change` a tick, to no more than `limit` either way. */
    void fallBy(Object &o, int limit, int change) const;
    /** Cuts its move short at walls, as move() does. */
    unsigned stopAtWalls(Object &o) const;
    /** Speeds it up along x by `change` a tick, to no more than Keen's fastest. */
    void accelerate(Object &o, int change) const;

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
    bool pogoPressed() const { return _controls.pogo && !_lastControls.pogo; }

    void touchTiles();
    void touchTile(int x, int y);
    void openDoor(int x, int y);
    void slideDoor(Thing &thing);
    void useSwitch(const Object &o);
    void shakeEarth(const Object &o);
    void extendBridge(Thing &thing);
    void withdrawBridge(Thing &thing);
    void showMessage();

    void addKeenShot(const Object &o);
    void shotMeets(Object &o, const Object &other);

    void vorticonWalk(Object &o, int16_t first);
    void vorticonJump(Object &o, int16_t first);
    void vorticonLook(Object &o, int16_t first);

    const LevelRules &_rules;
    Level _level;
    Controls _controls;
    View _view;
    int32_t _keenRight = 0;
    int32_t _keenBottom = 0;

    int _facing = 1; // Keen's last speed: its sign is what counts
    bool _atSwitch = false;
    int _switchX = 0;
    int _switchY = 0;
};

} // namespace reluva::keen::vorticons
