// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/world/level.h"

#include <string>
#include <vector>

namespace reluva::strata {
class TextureSet;
class ThingCatalog;
} // namespace reluva::strata

namespace reluva::strata::edit {

/** The textures and heights a new sector and its walls are given. */
struct SectorStyle {
    Sector sector;
    int wall = kNone;  // solid walls' texture
    int upper = kNone; // above an opening where the ceiling steps down
    int lower = kNone; // below an opening where the floor steps up
};

/** How close two points have to be to be taken as one, in map units. */
constexpr float kMerge = 0.5f;

/**
 * The vertex at `p`: one already within kMerge of it, or a new one,
 * splitting the wall it's on, if any.
 */
int addVertex(Level &level, Vec2 p);

/** Splits wall `wall` at `p` (which should be on it), giving the new vertex; both halves keep its settings. */
int splitWall(Level &level, int wall, Vec2 p);

/**
 * Makes a sector of the polygon `points` (either way round), joining it
 * to what it touches: a side it shares with a sector becomes an opening
 * between them, a polygon inside a sector (a platform, a pillar) opens
 * onto it, and walls of other sectors it surrounds open onto it. Its
 * corners split the walls they fall on.
 * @return The new sector, or kNone with why in `error` (too few corners,
 *         its sides crossing each other or other walls).
 */
int drawSector(Level &level, const std::vector<Vec2> &points, const SectorStyle &style, std::string &error);

/** drawSector() of a rectangle from one corner to the other. */
int drawRectangle(Level &level, Vec2 a, Vec2 b, const SectorStyle &style, std::string &error);

/**
 * Removes a sector: openings onto it become solid walls (given `wall`
 * as their texture), and walls left with no sector go, with their
 * vertices if nothing else uses them.
 */
void deleteSector(Level &level, int sector, int wall);

/**
 * Removes a wall. An opening's two sectors become one; a solid wall
 * can't go, as that would leave its sector open.
 * @return False, with why, if it can't.
 */
bool deleteWall(Level &level, int wall, std::string &error);

/**
 * Removes a vertex where just two walls meet, the two becoming one.
 * @return False, with why, if it can't.
 */
bool deleteVertex(Level &level, int vertex, std::string &error);

/** Removes vertices no wall uses, renumbering the walls'. */
void removeUnusedVertices(Level &level);

/** Turns an opening round, so its front is its back. Nothing for a solid wall. */
void flipWall(Level &level, int wall);

/**
 * Gives a special a new action, keeping its trigger, key, speed and wait:
 * but for those the action takes none of (a scroll no trigger or key, a
 * floor no wait), and for a special that had no trigger, which gets the
 * action's own.
 */
void setAction(Special &special, Action action);

/**
 * Makes a sector a door: its ceiling down to its floor, its openings'
 * outer sides the door's texture with the door special (or the key door
 * one), its solid sides the door track.
 * @param key 0 for none, else 1 red, 2 blue, 3 yellow.
 */
void makeDoor(Level &level, int sector, const TextureSet &textures, int key = 0);

/** Makes a sector a lift: its openings' sides the lift special, their lower parts plain metal. */
void makeLift(Level &level, int sector, const TextureSet &textures);

/**
 * Gives the walls of an opening the textures its heights now show: an
 * upper or lower texture where there's a step and none was set.
 */
void fillOpeningTextures(Level &level, int wall, int upper, int lower);

/**
 * Deletes the walls, as deleteWall() does each: each still to go followed
 * through the renumbering the ones before make, as deleting one renumbers
 * the others and can take more with it.
 * @return How many couldn't be deleted, with the last reason in `error`.
 */
int deleteWalls(Level &level, const std::vector<int> &walls, std::string &error);

/** Deletes the vertices, as deleteVertex() does each, followed as deleteWalls() follows walls. */
int deleteVertices(Level &level, const std::vector<int> &vertices, std::string &error);

/**
 * Splits each wall at its own middle, leaving out any shorter than twice
 * kMerge.
 * @return The vertices made.
 */
std::vector<int> splitInHalf(Level &level, const std::vector<int> &walls);

/**
 * Removes the map's message `index` (from 0), renumbering the terminals'
 * and message walls' tags after it; those that showed it get tag 0.
 */
void removeMessage(Level &level, size_t index, const ThingCatalog &things);

/** The signed area of a polygon: positive counter-clockwise. */
float polygonArea(const std::vector<Vec2> &points);

/** Whether `p` is inside the polygon (even-odd). */
bool insidePolygon(const std::vector<Vec2> &points, Vec2 p);

} // namespace reluva::strata::edit
