// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/scene.h"

#include <cstdint>
#include <vector>

namespace reluva::jedi {

/** A box about a place, whose sides are as far from it as `radius`. */
struct Surroundings {
    int sector = -1; // the place's
    Vector3 place;
    Fixed radius = 0;
};

/**
 * Which objects of some types are in a box, and can be reached from its
 * middle by openings that aren't all but shut (0x5c8f8, 0x5cbc8).
 * @param but An object that doesn't count; -1 for none.
 */
std::vector<int> objectsInReach(const Scene &scene, const Surroundings &about, uint32_t types, int but);

/** The same, but for those whose feet or heads a straight line leads to (0x5c66c). */
std::vector<int> objectsInLine(const Scene &scene, const Surroundings &about, uint32_t types, int but);

/** What a line of sight comes to. */
enum class Sight { kClear, kHidden, kWalled };

/** One end of it. */
struct SightEnd {
    int sector = -1;
    Vector3 place;
};

/**
 * Looks along a line from one place to another (0x5abdc).
 * @param stops What walls of a third flags word with any of these bits do.
 */
Sight lookAlong(const Scene &scene, const SightEnd &from, const SightEnd &to, int stops);

/** Whether an object's head has another's feet or head in sight (0x5ab68). */
bool canSee(const Scene &scene, const SceneObject &from, const SceneObject &to);

} // namespace reluva::jedi
