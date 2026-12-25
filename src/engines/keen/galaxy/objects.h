// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What's in a level of episodes 4 and 5 besides its tiles. See
// docs/engines/keen/systems/galaxy-steps.md#objects.

#include "engines/keen/galaxy/sprites.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::keen::galaxy {

/** Places and speeds are in this many parts of a tile, 16 to a pixel. */
constexpr int kTile = 256;
constexpr int kPixel = 16;

/** Whether an object is run. */
enum class Activity : uint8_t {
    kAsleep,
    kAwake,
    kAlways,       ///< Wherever it is.
    kUntilOutside, ///< It's gone once it's far from the view.
};

/** How the map stops an object. */
enum class Clipping : uint8_t {
    kNone,
    kNormal, ///< By its middle on slopes, and by its sides.
    kWhole,  ///< By one box, whatever its picture: for those that fly or swim.
};

/** An object's part that touches things, its far edges in it, or the same in tiles. */
struct Box {
    uint16_t left = 0;
    uint16_t top = 0;
    uint16_t right = 0;
    uint16_t bottom = 0;
    uint16_t middle = 0; ///< Halfway across.
};

/** Something that moves. Its numbers are as wide as the program's, which some of them go round. */
struct Object {
    /** Which one it is of the list's, from 0. */
    int number = 0;
    int16_t kind = 0; ///< What others tell it by, as the episode numbers them (kind::kKeen and so on).
    Activity activity = Activity::kAsleep;
    bool changed = false; ///< It has to be drawn again.
    Clipping clipping = Clipping::kNone;
    int16_t skips = 0; ///< How many calls of its state's function are left out.
    uint16_t x = 0;
    uint16_t y = 0;
    int16_t facingX = 0; ///< -1, 0 or 1, as `facingY`.
    int16_t facingY = 0;
    int16_t moveX = 0; ///< How far it has gone in this step.
    int16_t moveY = 0;
    int16_t speedX = 0; ///< For each tick.
    int16_t speedY = 0;
    int16_t time = 0;   ///< In its state, in ticks.
    uint16_t state = 0; ///< By its place in the program's data.
    int16_t picture = 0;
    Layer layer = Layer::kBack;
    Box box;
    Box tiles;
    // What it touches: the tile's side as FrontTile has it, 0 for none, or kCarried.
    int16_t ground = 0;
    int16_t wallLeft = 0;
    int16_t ceiling = 0;
    int16_t wallRight = 0;
    std::array<int16_t, 4> own = {}; ///< Its functions' own.
    /** What's shown of it. */
    SpriteHandle sprite;
    /** What a few creatures have besides. */
    std::array<SpriteHandle, 4> extras;
    /** Its neighbours in the list. */
    ///@{
    Object *next = nullptr;
    Object *previous = nullptr;
    ///@}
};

/** In Object::ground and Object::ceiling, for an object instead of a tile. */
constexpr int16_t kCarried = 0x19;

/** The list, in the order the game goes through it: places given up last are used first. */
class Objects {
public:
    static constexpr int kMost = 100;

    Objects() { clear(); }
    Objects(const Objects &) = delete;
    Objects &operator=(const Objects &) = delete;

    /** Empties the list. */
    void clear();
    /** A new one at the end, awake and clipped; if there's no room, one outside the list. */
    Object &add();
    /** Takes one out. */
    void remove(Object &object);
    /** One by its number. */
    Object &at(int number) { return _all[size_t(number)]; }
    /** The first, which is Keen. */
    Object *first() const { return _first; }

private:
    std::vector<Object> _all;
    std::vector<int> _free; // the next to use at its end
    Object _spare;
    Object *_first = nullptr;
    Object *_last = nullptr;
};

} // namespace reluva::keen::galaxy
