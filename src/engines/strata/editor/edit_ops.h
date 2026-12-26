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

/** What joinMoved() did, for the editor to say. */
struct Joined {
    int vertices = 0;             // vertices merged onto others
    int splits = 0;               // walls split where a vertex lies on them
    int openings = 0;             // pairs of walls made one opening between their sectors
    int removed = 0;              // walls taken away: of no length, or a pair left around no area
    std::vector<int> goneSectors; // sectors left with no walls, removed: their numbers before, lowest first

    /** Whether it changed the map. */
    bool any() const { return vertices + splits + openings + removed > 0 || !goneSectors.empty(); }
};

/**
 * Joins what has just moved (a drag dropped, a paste) to what it touches.
 * Each of `moved` within kMerge of another vertex becomes that one (the
 * one that didn't move, if either). A wall is split where a moved vertex
 * lies on it, and a wall that moved where any vertex does, so walls that
 * overlap in part meet end to end. Two walls between the same two
 * vertices become one: two solid walls back to back an opening between
 * their sectors, their middle textures its upper and lower where its
 * heights need them; a pair around a sector of no area (one collapsed by
 * the move) the wall between that sector's neighbours, or nothing. The
 * wall kept is the lower numbered, with its flags, special and tag, or
 * the other's special and tag where it has none. A sector left with no
 * walls goes, and so do vertices the join leaves unused. Walls that cross
 * aren't joined, nor walls elsewhere: only those that moved, the halves
 * of those split, and those ending where a vertex merged.
 */
Joined joinMoved(Level &level, const std::vector<int> &moved);

/**
 * Sectors of `level` as a map of their own, to paste: their walls and
 * vertices, the things standing in them, and the messages those things
 * and walls show, numbered from 1 in the map's order, the monsters whose
 * deaths set off a message wall renumbered with it. An opening onto a
 * sector not copied becomes a solid wall, keeping the side facing the
 * copy, with `wall` as its texture where that side has none.
 */
Level copySectors(const Level &level, const std::vector<int> &sectors, const ThingCatalog &things, int wall);

/**
 * Puts `piece` (copySectors()'s, or a prefab's) into `level`, moved by
 * `offset`, and joins it to what it touches (joinMoved()). Its solid
 * walls that lie over a sector open onto it, as a sector drawn there
 * would. A sector tag in the piece, and a teleport destination's, gets a
 * number no tag in `level` or the piece has (one number for both where
 * they share it), and the piece's walls that name it follow, so a copied
 * lift or teleporter works by itself; other tags are kept, so a copied
 * switch still works what it worked. A terminal or message wall shows the
 * same text: the map's message with that text, else one added; a message
 * wall set off by its monsters' deaths, where monsters of the map, or of
 * another such wall pasted, have that message's number, shows another
 * message with the text, or the text added as often as it takes, whose
 * number none has. The monsters whose deaths set off a wall have its tag
 * after, whatever its action.
 * @param joined If not null, what the join did.
 * @return The new sectors, lowest first; none, `level` left as it was,
 *         with why in `error`, if the piece has no sectors, or none with
 *         any area once joined, or would cross a wall or cover a wall, a
 *         part of one between its corners, or a sector.
 */
std::vector<int> pasteSectors(Level &level, const Level &piece, Vec2 offset, const ThingCatalog &things,
                              std::string &error, Joined *joined = nullptr);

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
 * and message walls' tags after it, and the monsters' whose deaths set off
 * such a wall with it; those that showed it get tag 0. The monsters with
 * its number keep it, unless a killed message wall moves onto it and no
 * other killed wall has it: then they take a number no tag has.
 */
void removeMessage(Level &level, size_t index, const ThingCatalog &things);

/**
 * Makes `sectors` a flight of stairs: from the first, each sector after it
 * on the flight is the earliest of those left in `sectors` that has an
 * opening onto the last one, its floor `step` above that one's (below, for
 * a negative step). A ceiling that would leave less than a player's height
 * rises with its floor. The openings onto the steps get `lower` (and
 * `upper`) where they show a step and had none.
 * @param step at most rules::kStepHeight each way, to be walked
 * @return The sectors in the flight's order, or none, with why in `error`
 *         (fewer than two, a step too high, or one with no opening onto
 *         the flight).
 */
std::vector<int> buildStairs(Level &level, const std::vector<int> &sectors, float step, int upper, int lower,
                             std::string &error);

/**
 * Makes `sectors` one sector, the first's settings kept: openings between
 * them with nothing on their middle go, as deleting one does. They need
 * not touch: the sector is then in more than one piece.
 * @return The sector they became, or kNone with why in `error`.
 */
int joinSectors(Level &level, const std::vector<int> &sectors, std::string &error);

/**
 * Cuts a sector in two with a wall from `a` to `b`, both on its walls (at
 * a corner, or splitting the wall there), the line inside it. The part on
 * the left of `a` to `b` is the new sector, a copy of the old one's
 * settings; holes in that part (pillars, platforms) go with it.
 * @return The new sector, or kNone with why in `error`, the map unchanged.
 */
int splitSector(Level &level, Vec2 a, Vec2 b, std::string &error);

/** The signed area of a polygon: positive counter-clockwise. */
float polygonArea(const std::vector<Vec2> &points);

/** Whether `p` is inside the polygon (even-odd). */
bool insidePolygon(const std::vector<Vec2> &points, Vec2 p);

} // namespace reluva::strata::edit
