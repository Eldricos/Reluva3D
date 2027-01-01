// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/world/level.h"

#include <string>
#include <vector>

namespace reluva::strata::edit {

/** A change of shape about a point: mirrored first, then turned, then scaled. */
struct Reshape {
    bool mirror = false; // east and west swapped; north and south is that turned 180 degrees
    float turn = 0;      // degrees, counter-clockwise
    float scale = 1;     // kMinScale to kMaxScale
};

/** How far a reshape may shrink or grow what it's given. */
///@{
constexpr float kMinScale = 1.0f / 16;
constexpr float kMaxScale = 16;
///@}

/** Where `p` goes, reshaped about `about`: a turn by a whole number of right angles is exact. */
Vec2 reshaped(Vec2 p, Vec2 about, const Reshape &r);
/** A thing's angle, in degrees from 0 to 360, as a reshape turns it. */
float reshapedAngle(float degrees, const Reshape &r);

/** The grid point nearest the middle of `box`: what's on the grid, turned a right angle about it, stays on it. */
Vec2 middleOnGrid(const Box &box, int grid);

/**
 * Reshapes sectors with the things standing in them. A wall of theirs
 * mirrored is turned end for end, so each side still faces its own
 * sector; a wall of a sector not given that meets theirs at a corner is
 * stretched with it, as a drag does. Flats and wall textures keep their
 * offsets, so they may need lining up again.
 * @return The vertices moved, for joinMoved(); none, the map as it was,
 *         with why in `error`, for a scale out of range or anything going
 *         past kMaxCoordinate.
 */
std::vector<int> reshapeSectors(Level &level, const std::vector<int> &sectors, Vec2 about, const Reshape &r,
                                std::string &error);

/**
 * Reshapes things: where they stand, and their angles.
 * @return False, the map as it was, with why in `error`, for a scale out
 *         of range or a thing that would be in no sector.
 */
bool reshapeThings(Level &level, const std::vector<int> &things, Vec2 about, const Reshape &r, std::string &error);

/** What gradient() spreads. */
enum class Graded { kLight, kFloor, kCeiling };

/**
 * Spreads the sectors' light, floor or ceiling evenly from the first's to
 * the last's, in their order: a fading corridor, a ramp. Light is a whole
 * number, heights whole map units.
 * @return False, the map as it was, with why in `error`: fewer than three
 *         sectors, or a floor left above its ceiling.
 */
bool gradient(Level &level, const std::vector<int> &sectors, Graded what, std::string &error);

/** What sameAs() compares. */
enum class Same {
    kKind,    // a thing's type
    kTag,     // a thing's, wall's or sector's tag
    kSpecial, // a wall's special's action, none included
    kLight,   // a sector's light, its effect and colour
    kHeights, // a sector's floor and ceiling
    kLook,    // a sector's floor and ceiling textures; a wall's textures, on both sides
};

/** What's like thing `thing` in `same`, itself included, by number. */
std::vector<int> thingsLike(const Level &level, int thing, Same same);
/** What's like wall `wall` in `same`, itself included, by number. */
std::vector<int> wallsLike(const Level &level, int wall, Same same);
/** What's like sector `sector` in `same`, itself included, by number. */
std::vector<int> sectorsLike(const Level &level, int sector, Same same);

/** What has tag `tag`: sectors, walls and things, each by number. */
struct Tagged {
    std::vector<int> sectors;
    std::vector<int> walls;
    std::vector<int> things;
};
Tagged withTag(const Level &level, int tag);

} // namespace reluva::strata::edit
