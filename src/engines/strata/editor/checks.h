// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/world/level.h"

#include <string>
#include <vector>

namespace reluva::strata {

class TextureSet;
class ThingCatalog;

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

/**
 * Checks a map: errors stop it playing as meant (no player start, a
 * sector that isn't closed, walls that cross, a special with nothing to
 * act on), warnings are likely mistakes (a wall with no texture, a key
 * door with no key, a step too high to climb). `level` must have been
 * rebuilt.
 */
std::vector<Problem> checkMap(const Level &level, const TextureSet &textures, const ThingCatalog &things);

} // namespace reluva::strata
