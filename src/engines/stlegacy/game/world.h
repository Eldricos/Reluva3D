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

    // Its state that the missions ask of and set, where the program keeps
    // it in the object; each starts as the constructors leave it (0x48617e,
    // 0x48cc43, 0x4ae7c5).
    bool removed = false;   // +0x2b: no longer found by its id (0x485ee0), once removed (0x48646e)
    bool dead = false;      // +0x14f: a craft removed (0x4a642c), or destroyed; skipped by the counts
    bool uncounted = false; // +0x340, a craft's: left out of the counts (0x40dacb); what sets it isn't traced
    bool scripted = false;  // +0x33c, a craft's: taking the mission's orders (+0x21c sets it)
    bool noShadow = false;  // +0x2a: casts no shadow (0x5801c5); +0x0b8 sets it
    bool shown = true;      // +0x28, which the shadow test also reads (0x5801f2); +0x490 sets it
    bool flag1b6 = false;   // +0x1b6, a craft's: +0x3f4 sets it; what reads it isn't traced

    /**
     * Whether it is a Craft, as the program's +0x18 bit 8 says (set by
     * Craft's constructor, 0x4ae6ee): a ship, a starbase or a planet,
     * whose classes derive from it (0x4baecd, 0x4be345).
     */
    bool craft() const;
    /** Where it is (+0xe8): the transform's position. */
    std::array<float, 3> position() const { return {transform[9], transform[10], transform[11]}; }
};

/** What a count of the world's objects asks (0x40d990). */
struct ObjectCount {
    int32_t team = -1; // of that team (+0x128), when 0 or more
    /** Within `radius` of `at`, when the radius is 0 or more. */
    std::array<float, 3> at = {0, 0, 0};
    float radius = -1;
    /** Of that definition, when not empty: compared in lower case, ".odf" added without an extension (0x6286c0). */
    std::string odf;
};

/** The world's objects, made from a map. */
class World {
public:
    /** The teams there are: the table of them at 0x766ca4 has nine. */
    static constexpr int32_t kTeams = 9;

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

    /**
     * The object of an id, as the id table finds it (0x485eb0): null when
     * there's none, for a positive id and once it's removed.
     */
    ///@{
    const GameObject *find(int32_t id) const;
    GameObject *find(int32_t id);
    ///@}
    /**
     * The object of an id the missions' queries mostly ask for: found, made
     * (+0x18's bit 4, which every object's start sets, 0x48be3a, 0x48cdd7)
     * and not dead; else null.
     */
    const GameObject *live(int32_t id) const;
    /** The same of a craft (0x4107a0). */
    const GameObject *liveCraft(int32_t id) const;
    /**
     * A team's crafts, in the order they joined it: as the map makes them
     * (0x4866c0 adds each to its team's list, 0x481030). Teams are 0 to 8
     * (the table at 0x766ca4); empty for another.
     */
    const std::vector<int32_t> &teamCrafts(int32_t team) const;
    /**
     * How many objects a count takes in (0x40d990): every object of the
     * world, removed or not, but the dead and the crafts left out of counts.
     */
    size_t count(const ObjectCount &what) const;
    /**
     * Removes an object, as its class's removal does (vtable +0x10:
     * 0x486450, and Craft's 0x4a6420, which also makes it dead).
     */
    void remove(int32_t id);
    /** The first object of a label, compared exactly (0x48bb30); null when there's none. */
    const GameObject *findLabel(std::string_view label) const;

private:
    std::vector<GameObject> _objects;
    std::map<int32_t, size_t> _byId;
    std::map<int32_t, std::vector<int32_t>> _teams;
    Skipped _skipped;
};

} // namespace reluva::stlegacy
