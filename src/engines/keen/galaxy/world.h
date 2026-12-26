// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A level of episodes 4 and 5 being played: what's in it, how it moves, and
// the steps it goes through. See docs/engines/keen/systems/galaxy-steps.md.

#include "engines/keen/galaxy/controls.h"
#include "engines/keen/galaxy/level.h"
#include "engines/keen/galaxy/objects.h"
#include "engines/keen/galaxy/program.h"
#include "engines/keen/galaxy/sprites.h"
#include "engines/keen/picture.h"

#include <cstdint>
#include <map>
#include <vector>

namespace reluva::keen::galaxy {

struct Game;
struct SavedGame;
struct Page;
struct World;

/** What a state's function does for its object; how it's drawn too. */
using Action = void (*)(World &, Object &);
/** What an object does when it touches another: its own state's function is given itself first. */
using Contact = void (*)(World &, Object &, Object &);

/** How a level ended, by the program's numbers. */
enum class Leaving : uint8_t {
    kNot,
    kDied,
    kDone,    ///< Through its door, or from the map into a level.
    kRescued, ///< With one of those to be rescued.
    kReplay,  ///< To play a chosen level.
    kNewGame,
    kLoaded, ///< A saved game goes on instead.
    kFlown,  ///< Carried elsewhere on the map by the foot.
    kToTitle,
    kDoneBeyond = 13, ///< Through a door that leads to another part of the map.
    kFused,           ///< With its machine broken.
    kWon,
};

/** Kinds that have the same number in both episodes. */
namespace kind {
constexpr int16_t kNone = 0; ///< Nothing: it has just been taken out.
constexpr int16_t kScenery = 1;
constexpr int16_t kKeen = 2;
constexpr int16_t kShot = 3; ///< Keen's.
} // namespace kind

/** What an object clipped whole is taken to be, in 16ths of a pixel. */
struct WholeSize {
    int width = 0;
    int height = 0;
};

/** A level as it's played. Its numbers are as wide as the program's where they can go round. */
struct World {
    /** Puts everything that starts there in the level; `before` is how the last one ended. */
    World(Game &game, const Map &map, Leaving before = Leaving::kNot);
    /** Goes on with a saved one, of whose map `map` is the original. */
    World(Game &game, const Map &map, const SavedGame &saved);
    World(const World &) = delete;
    World &operator=(const World &) = delete;

    /** Plays it to its end. */
    Leaving play();
    /** Shows it as it starts. */
    void showStill();
    /** Shows it as it is, over what was there, for the time of two steps. */
    void showAgain();
    /** Shows it as it is, and goes on to the next step's time. */
    void nextStep();

    // What functions of states use.

    /** A new object at the end of the list. */
    Object &add() { return objects.add(); }
    /** Takes one out of the level. */
    void remove(Object &object);
    /** Starts one in a state: shown as that has it, and moved out of what it's in. */
    void setState(Object &object, uint16_t state);
    /** Goes on in another state from its beginning. */
    void changeState(Object &object, uint16_t state);
    /** What a state is, by its place in the program. */
    const State &stateAt(uint16_t place);
    /** Has an object shown the way its state has it. */
    void show(Object &object);
    /** Shows a picture for an object, at its place or another. */
    void draw(Object &object) { draw(object.sprite, object.x, object.y, object.picture, object.layer); }
    /** Shows a picture that belongs to none, or is an object's second. */
    void draw(SpriteHandle &handle, int x, int y, int picture, Layer layer, bool white = false);
    /** Starts a sound. */
    void sound(int number);
    /** Ends the one playing. */
    void stopSound();
    /** A random number, 0 to 255. */
    int random();
    /** Puts Keen on another tile, as he stands; the view follows. */
    void placeKeen(int column, int row);
    /** Shows the part of the level where Keen is. */
    void centreView();
    /** Has the view follow Keen as it does on the map. */
    void followOnMap();
    /** Shows the score box where the view is by now, with what has changed. */
    void updateScoreBox();
    /** Adds points, and a life when there are enough. */
    void addScore(int points);
    /** Whether an object would touch no tile that stops anything if it had a state's picture. */
    bool fits(Object &object, uint16_t state);
    /** Whether an object touches no tile that stops anything. */
    bool isClear(const Object &object) const;
    /** Whether an object is in the part of the level that's kept up to date, or so many tiles from it. */
    bool inView(const Object &object, int range = 0) const;

    // Ways to move, for all the ticks of a step (movement.cpp).

    /** Falls: faster at every other tick, up to the most there is. */
    ///@{
    void fall(Object &object) { fallBy(object, 4); }
    void fallSlowly(Object &object) { fallBy(object, 3); }
    ///@}
    /** Goes on up or down as fast as it does. */
    void glide(const Object &object);
    /** Goes faster by so much at every other tick, up to a speed. */
    ///@{
    void accelerateX(Object &object, int by, int most);
    void accelerateY(Object &object, int by, int most);
    /** The same, turning the way it goes. */
    void accelerateFacing(Object &object, int by, int most);
    ///@}
    /** Comes to a stop by 1 at every other tick. */
    void slowDown(Object &object);
    /** Has an object's box be where its picture is by now. */
    void setBox(Object &object) const;
    /** Moves an object by goX and goY, as far as the map lets it. */
    ///@{
    void move(Object &object);      ///< By its picture's box, or not stopped at all.
    void moveWhole(Object &object); ///< By a box of its kind.
    void push(Object &object);      ///< Keeping what it touched before.
    ///@}
    /** Shoots at what's asleep: a shot's contact with all of that kind, which wakes them. */
    void touchAsleep(Object &shot);
    /** Puts an object on top of another, if it came down onto it. */
    void standOn(Object &object, Object &other);
    /** Stops an object at another's side. */
    void blockBy(Object &object, Object &other);
    /** Moves an object out of another's side: episode 5's way, which only sees sides. */
    void pushAside(Object &object, const Object &other);

    Game &game;
    Level level;
    Objects objects;
    Sprites sprites;
    Object &keen;
    Object &scoreBox;

    Controls controls;
    Buttons buttons;
    int ticks = 3;      ///< Of this step.
    uint32_t clock = 3; ///< After this step.
    Leaving leaving = Leaving::kNot;
    Leaving before; ///< How the level played before this one ended.
    /** How far the object being run is to go in this step. */
    ///@{
    int goX = 0;
    int goY = 0;
    ///@}

    // Keen's own.

    Object *carrier = nullptr; ///< What he stands on.
    int rise = 0;              ///< How many more ticks a jump goes up.
    int safeTicks = 0;         ///< How long nothing hurts him.
    int lookPlace = 0x8c;      ///< How far down the screen he's kept, in pixels.
    int moon = 0;              ///< Whether he's where he shows his: 1 at the place, 2 once he has.
    uint32_t poleClock = 0;    ///< When he last jumped off a pole.
    bool leavingPole = false;  ///< He did, and can't take it again for a moment.
    bool viewHeld = false;     ///< The view doesn't follow him.
    bool slopesOff = false;    ///< He isn't kept on slopes.
    bool freeJumps = false;    ///< A cheat: he jumps in the air.
    bool restored = false;     ///< In the first step after a saved game is loaded.
    bool paused = false;       ///< To be, once it's shown: so a saved game goes on.
    bool dark = true;          ///< Until the second step is shown, if it began so.
    /** The front tiles with what each of their sides is marked on them, once a key for testing has asked. */
    std::vector<Picture> markedTiles;

private:
    // A state, and what its functions are here.
    struct Known {
        State state;
        Action think = nullptr;
        Contact contact = nullptr;
        Action draw = nullptr;
    };
    const Known &known(uint16_t place);

    void readControls();
    void fallBy(Object &object, int by);
    int runTicks(Object &object, int ticks);
    void think(Object &object, const Known &known);
    void go(const Object &object, const State &state, int ticks);
    void run(Object &object);
    void runAll();
    void touchAll();
    void drawAll();
    void ride();
    static void setTiles(Object &object);
    void shiftX(Object &object, int by) const;
    void shiftY(Object &object, int by) const;
    void limitGo(int mostDown);
    // What the object being clipped was before, in tiles, and how far its box has gone.
    struct Before {
        Box tiles;
        int top = 0;
        int bottom = 0;
        int middle = 0;
    };
    Before moveBox(Object &object) const;
    void clipVertically(Object &object, const Before &before) const;
    void clipSideways(Object &object) const;
    void keepOnSlope(Object &object, int bottomMoved) const;
    void keepUnderSlope(Object &object, int topMoved) const;
    void followKeen();
    void lightUp();

    int _shown = 0; ///< Steps shown, until it's lit.

    std::map<uint16_t, Known> _known;
};

/** Draws an object, and nothing else: many states' function. */
void drawPlain(World &world, Object &object);

} // namespace reluva::keen::galaxy
