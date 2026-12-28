// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The native game's world: a map's objects made from their definitions,
// as the program's map loader makes them (0x486a90, 0x4c78c0, 0x4c7d00),
// and found again by their id and their label as the missions ask
// (0x485eb0, 0x48bb10). See docs/engines/stlegacy/systems/native-game.md.

#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/game_files.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::stlegacy {

/**
 * The runtime classes the install's definitions name by `classLabel`
 * (0x62bd53), those the native game tells apart so far; any other is
 * kOther, its name kept.
 */
enum class ObjectClass {
    kCraft,
    kStarbase,
    kPlanet,
    kScrap,
    kNebula,
    kBackground, // background_obj: lights, markers, suns
    kOther,
};

/** A class by its `classLabel`, in any case, as the program's factories match it (_stricmp, 0x62bd84). */
ObjectClass objectClassNamed(std::string_view label);
/** The `classLabel` kOther stands for none of; "craft" and the like for the others. */
const char *objectClassName(ObjectClass c);

/** An object of the world. */
struct GameObject {
    /** Its id, as the missions are given it: the map's EntityID, negative (0x485ec7). */
    int32_t id = 0;
    std::string label;
    /** Its definition's name, as the map spells it. */
    std::string odf;
    std::string classLabel;
    ObjectClass type = ObjectClass::kOther;
    int32_t team = 0;
    /** Three axis rows, then the position, in the game's axes (y up). */
    std::array<float, 12> transform = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    /** Its index in SolMap::objects. */
    size_t mapIndex = 0;
};

/** The world's objects, made from a map. */
class World {
public:
    /** What spawning a map left out, and why. */
    struct Skipped {
        size_t noDefinition = 0; // no definition of that name, which the program logs and makes nothing for
        size_t noClass = 0;      // a definition without a quoted classLabel: no class to build
        size_t idsTaken = 0;     // an id the map gave another object, given a new one (not traced)
    };

    /**
     * Makes every object of `map` whose definition and class are found, in
     * the map's order, from its id, team, label and transform.
     */
    void spawn(const GameFiles &files, const SolMap &map);

    const std::vector<GameObject> &objects() const { return _objects; }
    const Skipped &skipped() const { return _skipped; }
    /** How many objects are of each class, by its classLabel as the definitions spell it, lowercased. */
    std::map<std::string, size_t> classCounts() const;

    /** The object of an id; null when there's none (0x485eb0: a positive id is never one). */
    const GameObject *find(int32_t id) const;
    /** The first object of a label, compared exactly (0x48bb30); null when there's none. */
    const GameObject *findLabel(std::string_view label) const;

private:
    std::vector<GameObject> _objects;
    std::map<int32_t, size_t> _byId;
    Skipped _skipped;
};

} // namespace reluva::stlegacy
