// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A module's objects as the game loads them, before anything runs: the
// module and its area, each with its scripts, and what the area's GIT
// places, each with its blueprint's tag and scripts. Only what the
// scripts' first routines ask of an object is kept; how it's drawn is the
// data viewer's (render/area.h).

#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/script/machine.h"

#include "common/types.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::odyssey {

/** What an object is: the module, its area, or one of the kinds a GIT places. */
enum class ObjectKind : uint8_t {
    kModule,
    kArea,
    kCreature,
    kItem,
    kDoor,
    kTrigger,
    kEncounter,
    kWaypoint,
    kSound,
    kPlaceable,
    kStore,
};

/** The kind's name in lower case: "creature", "door"... */
const char *objectKindName(ObjectKind kind);

/** An object of a module, as its files describe it. */
struct WorldObject {
    ObjectId id = kInvalidObject;
    ObjectKind kind = ObjectKind::kModule;
    std::string tag;
    /** Its blueprint's resref, as the GIT writes it; empty for the module and area. */
    std::string blueprint;
    std::array<float, 3> position{};
    /** X, Y and ZOrientation, for the kinds that have them. */
    std::array<float, 3> orientation{};
    /** Bearing in radians, for doors and placeables. */
    float bearing = 0;
    /** Each script it names, by the field that names it ("ScriptSpawn", "OnUsed"), in the file's order. */
    std::vector<std::pair<std::string, std::string>> scripts;
    /** The conversation it starts with; empty if none. */
    std::string conversation;
    /** A door's or trigger's way out: the tag it leads to and the module, if another. */
    std::string linkedTo;
    std::string linkedToModule;
    /** What it holds, each an item's resref: a placeable's ItemList, in its order. */
    std::vector<std::string> items;
    /** A placeable's HasInventory and Useable. */
    bool hasInventory = false;
    bool useable = false;
    /** A creature's ClassList: each class's classes.2da row and its levels, in the list's order. */
    std::vector<std::pair<int, int>> classes;
    /** A creature's SkillList: its rank in each skill, by the scripts' SKILL_ number. */
    std::vector<int> skills;
    /** A creature's Race and SubraceIndex, as RACIAL_TYPE_ and SUBRACE_ numbers; the race 8, invalid, for no creature. */
    int race = 8;
    int subrace = 0;
    /** A creature's Gender, a GENDER_ number: 0 male, 1 female. */
    int gender = 0;
    /** A creature's FactionID, or a door's or placeable's Faction: repute.2da's row; -1 for none. */
    int faction = -1;
    /** A creature's Appearance_Type: appearance.2da's row; -1 for none. */
    int appearance = -1;
    /** A creature's hit points and its most, with its Constitution's. */
    int hitPoints = 0;
    int maxHitPoints = 0;
    /** A creature's experience: none to start, as no template of the game's has any. */
    int experience = 0;
    /** A creature's Con. */
    int constitution = 10;
    /** A creature's WalkRate: creaturespeed.2da's row; 7, the Default, for none. */
    int walkRate = 7;
    /** A creature's Force powers and abilities: each Spell of its classes' KnownList0 and its SpecAbilityList. */
    std::vector<int> spells;
    /** A creature's Equip_ItemList: each item's resref by its INVENTORY_SLOT_ number. */
    std::map<int, std::string> equipped;
    /** A door's or placeable's Locked, and a door's OpenState set. */
    bool locked = false;
    bool openState = false;
    /** A trigger's or encounter's outline, from its position. */
    std::vector<std::array<float, 3>> geometry;

    /** The script it names in `field`; empty if none. */
    std::string script(std::string_view field) const;
};

/** Reads a blueprint (its resref and resource type) into a GFF; false if it can't be had. */
using BlueprintReader = std::function<bool(const std::string &resref, uint16_t type, GFF &out)>;

/** A creature as its blueprint, a UTC read from `resref`, describes it; placed nowhere, numbered nothing. */
WorldObject creatureOf(const GFF &blueprint, const std::string &resref);

/**
 * A module's objects: the module, its first area, and what that area's
 * GIT places, numbered in the order the program reads them.
 */
class ModuleObjects {
public:
    /**
     * Builds them from the module's IFO, the area's ARE and GIT, and the
     * blueprints `blueprints` reads; Error if the IFO names no area. A
     * blueprint missing leaves its object out, and is in problems().
     */
    Error load(const GFF &ifo, const GFF &are, const GFF &git, const BlueprintReader &blueprints);
    /**
     * As load(), reading the module's IFO, kept in `ifo`, and its first
     * area's ARE and GIT through `read` too; Error if one doesn't read.
     */
    Error loadModule(const BlueprintReader &read, GFF &ifo);

    /** The module first, then the area, then each placed object. */
    const std::vector<WorldObject> &objects() const { return _objects; }
    const WorldObject &module() const { return _objects[0]; }
    const WorldObject &area() const { return _objects[1]; }
    /** The area's resref, as the IFO's first Mod_Area_list entry names it. */
    const std::string &areaName() const { return _areaName; }
    /** The object numbered `id`; nullptr if none. */
    const WorldObject *find(ObjectId id) const;
    /** The first object tagged `tag`, case ignored; nullptr if none. */
    const WorldObject *findTag(std::string_view tag) const;
    /** What was left out, and why. */
    const std::vector<std::string> &problems() const { return _problems; }

    /** The number the module gets; the area's is next, then the placed objects'. */
    static constexpr ObjectId kFirstId = 1;

private:
    void placeList(const GFFStruct &git, const char *list, ObjectKind kind, const char *blueprintField,
                   uint16_t blueprintType, const BlueprintReader &blueprints);

    std::vector<WorldObject> _objects;
    std::string _areaName;
    std::vector<std::string> _problems;
};

} // namespace reluva::odyssey
