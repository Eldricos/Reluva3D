// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/world/level.h"

#include <optional>
#include <set>
#include <vector>

namespace reluva::strata {
class TextureSet;
} // namespace reluva::strata

namespace reluva::strata::edit {

/** One side of a wall: its front, or an opening's back. */
struct SideRef {
    int wall = kNone;
    bool back = false;

    bool operator==(const SideRef &) const = default;
};

/** A part of a side, each with a texture of its own. */
enum class Part { kUpper, kMiddle, kLower };

/**
 * The first part of a side the map shows with a texture on it: a solid
 * wall's middle; an opening's upper, where the ceiling beyond is lower
 * and they aren't both the sky, then its lower, where the floor beyond is
 * higher, then its grate.
 * @return Nothing if no part shown has a texture.
 */
std::optional<Part> shownPart(const Level &level, SideRef side, const TextureSet &textures);

/**
 * Lines a texture up across the walls joined end to end with a side, so
 * it runs on from one to the next without a seam, going on both ways from
 * `from`, which keeps its offsets. A side goes on from another where it
 * starts at the vertex the other ends at, and shows the texture on one of
 * its parts; of several, the one going straightest on. Each gets the
 * offset across of the one before it plus that one's length (a texel a
 * map unit, as splitWall() keeps them).
 * @param part The part of `from` the texture is on.
 * @param matchY Also set the offsets up, so the texture's rows are at the
 *        same heights on each as on `from`.
 * @param only If not empty, only these walls are walked.
 * @return The sides lined up, `from` first; empty if its part has no texture.
 */
std::vector<SideRef> alignAcross(Level &level, SideRef from, Part part, const TextureSet &textures, bool matchY,
                                 const std::set<int> &only = {});

/** What a replace covers: the whole map, or only some of its walls and sectors. */
struct TextureScope {
    bool wholeMap = true;
    std::set<int> walls;   // both their sides
    std::set<int> sectors; // their floors and ceilings, and the sides of walls facing them
};

/** How many walls and sectors a replace changed. */
struct Replaced {
    int walls = 0;
    int sectors = 0;
};

/**
 * Puts texture `to` wherever `from` is in `scope`: on the upper, middle
 * and lower parts of walls' sides, and on sectors' floors and ceilings.
 * @return Nothing changed if either is kNone, or they're the same.
 */
Replaced replaceTexture(Level &level, int from, int to, const TextureScope &scope);

/** The walls with `texture` on a part of a side, and the sectors with it on their floor or ceiling. */
///@{
std::vector<int> wallsUsing(const Level &level, int texture);
std::vector<int> sectorsUsing(const Level &level, int texture);
///@}

/**
 * Pastes a wall's look onto another, part by part: its sides' textures
 * and offsets, as they fit the other's kind. A solid wall's texture goes
 * on an opening's upper and lower parts, an opening's upper (or lower)
 * on a solid wall; a part with no texture never takes one away, but for
 * an opening's grate, which can be none.
 * @param everything Its flags, special and tag too.
 */
void pasteWall(Wall &to, const Wall &from, bool everything);

/**
 * Pastes a sector's floor and ceiling textures onto another, but none for
 * one it has.
 * @param everything Its heights, light, light changes, damage, flags and tag too.
 */
void pasteSector(Sector &to, const Sector &from, bool everything);

} // namespace reluva::strata::edit
