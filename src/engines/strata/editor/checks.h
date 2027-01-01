// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/game/things.h"
#include "engines/strata/project.h"
#include "engines/strata/world/level.h"

#include <array>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::strata {

class SpriteSet;
class TextureSet;
struct Content;

/** Something wrong with a map, or likely not meant: what the editor's Checks lists. */
struct Problem {
    enum class Severity { kError, kWarning };
    enum class Where { kMap, kVertex, kWall, kSector, kThing };
    Severity severity = Severity::kWarning;
    Where where = Where::kMap;
    int index = kNone; // the vertex's, wall's, sector's or thing's
    Vec2 at;           // where to look
    std::string text;
};

/** What a wall, sector or thing reaches by its tag, or is reached by, as play uses the tags. */
struct TagLinks {
    std::vector<int> walls;
    std::vector<int> sectors;
    std::vector<int> things;
};

/**
 * What `index` (a wall, sector or thing, by `where`) is linked to by
 * tags. From a wall with a special: the sectors it acts on (with tag 0,
 * the sectors either side of it, as it's used from either), the
 * Teleport Destinations it sends to, and if monsters dying set it off,
 * those monsters. From a sector or a thing: the walls whose specials
 * reach it.
 */
TagLinks tagLinks(const Level &level, const ThingCatalog &things, Problem::Where where, int index);

/** What a map has for the player at one skill: what's to fight, and what's to pick up. */
struct SkillTotals {
    int monsters = 0;
    int monsterHealth = 0; // all of theirs together
    // The points every pickup of each kind gives at most, added up: health stops at 100 (200 with bonuses), and
    // armour is set to a suit's, not added to.
    int health = 0;
    int armor = 0;
    std::array<int, kAmmoTypes> ammo{}; // by ammunition and weapons, as the skill gives it; a backpack's isn't counted
};

/** The monsters and pickups of `level` that are on `skill`. */
SkillTotals skillTotals(const Level &level, const ThingCatalog &things, int skill);

/**
 * What the checks look a map's names up in: the maps, music and episodes
 * of the project it's in. projectFacts() makes it from a project's
 * folder; maps in none (the built-in demo's) make their own.
 */
struct ProjectFacts {
    std::vector<std::string> maps; // every map's name
    std::vector<Episode> episodes;
    std::filesystem::path musicFolder; // empty: only Strata's own music is there
};

/** The facts of a project, from its folder as it is now. */
ProjectFacts projectFacts(const Project &project);

/**
 * Checks a map: errors stop it playing as meant (no player start, a
 * sector that isn't closed, walls that cross, a special with nothing to
 * act on, a name that names nothing), warnings are likely mistakes (a
 * wall with no texture, a key door with no key, a step too high to
 * climb). `level` must have been rebuilt.
 * @param project The project the map is in, to look its next maps and
 *                music up in; nullptr leaves those out.
 */
std::vector<Problem> checkMap(const Level &level, const TextureSet &textures, const ThingCatalog &things,
                              const ProjectFacts *project = nullptr);

/**
 * Checks what's the project's rather than a map's: episodes starting at
 * a map that isn't there, and frames that things and weapons show but
 * no sprite has. All are errors.
 */
std::vector<Problem> checkProject(const ProjectFacts &project, const ThingCatalog &things, const SpriteSet &sprites);

/**
 * checkProject()'s frames: those the things' states, the things in the
 * editor and the weapons show, for which `has` is false.
 */
std::vector<Problem> checkFrames(const ThingCatalog &things, const std::function<bool(std::string_view)> &has);

struct Script;

/** A warning of the script's against the map: something it names that nothing on the map has. */
struct ScriptNote {
    int line = 0;        // the script's, from 1; 0 for a wall's, which is on no line
    int handlerLine = 0; // the "on" block's, the line is in
    std::string text;    // after "Line N " (or, for a wall's, all of it), as a sentence
    int wall = kNone;    // a wall setting off a block the script lacks
};

/** The script's warnings against the map, as the checks give them, in the order they're found. */
std::vector<ScriptNote> scriptNotes(const Level &level, const ThingCatalog &things, const Script &script);

/** checkMap() in the content's project, then checkProject(): what the editor lists for a map, errors first. */
std::vector<Problem> checkMapInProject(const Level &level, const Content &content);

/** What `reluva-tool strata check` says of a project: a line for each problem, and how many are errors. */
struct CheckReport {
    std::vector<std::string> lines;
    int errors = 0;
};

/**
 * Checks a project and every map in it, for `reluva-tool strata check`.
 * The lines are what of the project's content couldn't be used, the
 * project's problems, then each map's problems, or that it has none,
 * after the map's name; a map that doesn't load is an error.
 * @param where A project's folder, or "demo" for Strata's demo as built.
 * @return An error, with no lines, if no project can be read there.
 */
Error checkAll(const std::string &where, CheckReport &out);

} // namespace reluva::strata
