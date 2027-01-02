// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/world/objects.h"

#include "engines/odyssey/formats/resource_type.h"

#include "common/text.h"

#include <algorithm>

namespace reluva::odyssey {

namespace {

// A field naming a script: in the blueprints, the ARE and the IFO every
// one is a ResRef labelled Script... or On... (Mod_On... in the IFO), and
// no other ResRef is (objects.md).
bool namesScript(const GFFField &f) {
    if (f.type() != GFFType::kResRef)
        return false;
    const std::string_view l = f.label();
    return l.starts_with("Script") || l.starts_with("On") || l.starts_with("Mod_On");
}

// Its scripts, those `from` names over those `out` has; an empty one
// clears.
void takeScripts(const GFFStruct &from, WorldObject &out) {
    for (const GFFField &f : from.fields()) {
        if (!namesScript(f))
            continue;
        const std::string name = from.getString(f.label());
        auto it = out.scripts.begin();
        while (it != out.scripts.end() && it->first != f.label())
            ++it;
        if (it != out.scripts.end())
            out.scripts.erase(it);
        if (!name.empty())
            out.scripts.emplace_back(f.label(), name);
    }
}

// A template's HitPoints and CurrentHitPoints leave out Constitution:
// 0x5b0dc4 adds its modifier for each level to the current, at least a
// point a level, and its MaxHitPoints isn't read. The maximum is taken
// as HitPoints with the same added (guessed), so Trask, 30 and 36 in his
// template with Con 12 at level 3, is 33 of 33, unhurt, and the Endar
// Spire's second fight ends without his word on medpacs, as a recording
// of the game has it. The modifier is the d20's, (Con - 10) / 2 rounded
// down (guessed: 0x5b0edf reads it ready made).
void addConstitution(WorldObject &o) {
    int levels = 0;
    for (const auto &c : o.classes)
        levels += c.second;
    const int modifier = (o.constitution - 10 - (o.constitution < 10 ? 1 : 0)) / 2;
    o.maxHitPoints += modifier * levels;
    o.hitPoints = std::max(levels, o.hitPoints + modifier * levels);
}

// The fields a GIT's entry may hold over its blueprint's.
void takeOver(const GFFStruct &from, WorldObject &out) {
    if (from.find("Tag"))
        out.tag = from.getString("Tag");
    if (from.find("Conversation"))
        out.conversation = from.getString("Conversation");
    if (from.find("LinkedTo"))
        out.linkedTo = from.getString("LinkedTo");
    if (from.find("LinkedToModule"))
        out.linkedToModule = from.getString("LinkedToModule");
    if (from.find("HasInventory"))
        out.hasInventory = from.getInt("HasInventory") != 0;
    if (from.find("Useable"))
        out.useable = from.getInt("Useable") != 0;
    if (from.find("Race"))
        out.race = int(from.getInt("Race"));
    if (from.find("Appearance_Type"))
        out.appearance = int(from.getInt("Appearance_Type"));
    if (from.find("CurrentHitPoints"))
        out.hitPoints = int(from.getInt("CurrentHitPoints"));
    if (from.find("HitPoints"))
        out.maxHitPoints = int(from.getInt("HitPoints"));
    if (from.find("Con"))
        out.constitution = int(from.getInt("Con"));
    if (from.find("WalkRate"))
        out.walkRate = int(from.getInt("WalkRate"));
    if (from.find("Gender"))
        out.gender = int(from.getInt("Gender"));
    if (from.find("SubraceIndex"))
        out.subrace = int(from.getInt("SubraceIndex"));
    if (from.find("FactionID"))
        out.faction = int(from.getInt("FactionID"));
    if (from.find("Faction"))
        out.faction = int(from.getInt("Faction"));
    if (from.find("ClassList") || from.find("SpecAbilityList"))
        out.spells.clear();
    if (from.find("ClassList")) {
        out.classes.clear();
        for (const GFFStruct &c : from.getList("ClassList")) {
            out.classes.emplace_back(c.getInt("Class"), c.getInt("ClassLevel"));
            if (c.find("KnownList0"))
                for (const GFFStruct &k : c.getList("KnownList0"))
                    out.spells.push_back(int(k.getInt("Spell")));
        }
    }
    if (from.find("SpecAbilityList"))
        for (const GFFStruct &a : from.getList("SpecAbilityList"))
            out.spells.push_back(int(a.getInt("Spell")));
    if (from.find("SkillList")) {
        out.skills.clear();
        for (const GFFStruct &s : from.getList("SkillList"))
            out.skills.push_back(int(s.getInt("Rank")));
    }
    // Each struct's type is its slot's bit: 2 the body, 16 the right
    // weapon (inferred: by the items the Endar Spire's creatures wear).
    if (from.find("Equip_ItemList")) {
        out.equipped.clear();
        for (const GFFStruct &e : from.getList("Equip_ItemList"))
            for (int slot = 0; slot < 32; ++slot)
                if (e.type() == (uint32_t(1) << slot))
                    out.equipped[slot] = e.getString("EquippedRes");
    }
    if (from.find("Locked"))
        out.locked = from.getInt("Locked") != 0;
    if (from.find("OpenState"))
        out.openState = from.getInt("OpenState") != 0;
    if (from.find("ItemList")) {
        out.items.clear();
        for (const GFFStruct &item : from.getList("ItemList"))
            out.items.push_back(item.getString("InventoryRes"));
    }
    takeScripts(from, out);
}

struct ListOf {
    const char *list;
    ObjectKind kind;
    const char *extension; // the blueprint's
    const char *blueprintField;
};

// The GIT's lists in the order the program reads them (0x50dc70): its
// creatures, items, doors, triggers, encounters, waypoints, sounds,
// placeables, then stores. The cameras that follow aren't objects.
constexpr ListOf kLists[] = {
    {"Creature List", ObjectKind::kCreature, "utc", "TemplateResRef"},
    {"List", ObjectKind::kItem, "uti", "TemplateResRef"},
    {"Door List", ObjectKind::kDoor, "utd", "TemplateResRef"},
    {"TriggerList", ObjectKind::kTrigger, "utt", "TemplateResRef"},
    {"Encounter List", ObjectKind::kEncounter, "ute", "TemplateResRef"},
    {"WaypointList", ObjectKind::kWaypoint, "utw", "TemplateResRef"},
    {"SoundList", ObjectKind::kSound, "uts", "TemplateResRef"},
    {"Placeable List", ObjectKind::kPlaceable, "utp", "TemplateResRef"},
    {"StoreList", ObjectKind::kStore, "utm", "ResRef"},
};

} // namespace

const char *objectKindName(ObjectKind kind) {
    switch (kind) {
    case ObjectKind::kModule:
        return "module";
    case ObjectKind::kArea:
        return "area";
    case ObjectKind::kCreature:
        return "creature";
    case ObjectKind::kItem:
        return "item";
    case ObjectKind::kDoor:
        return "door";
    case ObjectKind::kTrigger:
        return "trigger";
    case ObjectKind::kEncounter:
        return "encounter";
    case ObjectKind::kWaypoint:
        return "waypoint";
    case ObjectKind::kSound:
        return "sound";
    case ObjectKind::kPlaceable:
        return "placeable";
    case ObjectKind::kStore:
        return "store";
    }
    return "?";
}

std::string WorldObject::script(std::string_view field) const {
    for (const auto &[f, name] : scripts)
        if (f == field)
            return name;
    return {};
}

Error ModuleObjects::loadModule(const BlueprintReader &read, GFF &ifo) {
    if (!read("module", resourceTypeOf("ifo"), ifo))
        return Error::fail("module.ifo doesn't read");
    const std::vector<GFFStruct> &a = ifo.root().getList("Mod_Area_list");
    if (a.empty())
        return Error::fail("module.ifo names no area");
    const std::string area = a[0].getString("Area_Name");
    GFF are;
    GFF git;
    if (!read(area, resourceTypeOf("are"), are) || !read(area, resourceTypeOf("git"), git))
        return Error::fail(area + "'s ARE or GIT doesn't read");
    return load(ifo, are, git, read);
}

Error ModuleObjects::load(const GFF &ifo, const GFF &are, const GFF &git, const BlueprintReader &blueprints) {
    _objects.clear();
    _problems.clear();
    const std::vector<GFFStruct> &areas = ifo.root().getList("Mod_Area_list");
    if (areas.empty())
        return Error::fail("module.ifo names no area");
    _areaName = areas[0].getString("Area_Name");

    WorldObject module;
    module.id = kFirstId;
    module.kind = ObjectKind::kModule;
    module.tag = ifo.root().getString("Mod_Tag");
    takeScripts(ifo.root(), module);
    _objects.push_back(std::move(module));

    WorldObject area;
    area.id = kFirstId + 1;
    area.kind = ObjectKind::kArea;
    area.tag = are.root().getString("Tag");
    area.blueprint = _areaName;
    takeScripts(are.root(), area);
    _objects.push_back(std::move(area));

    for (const ListOf &l : kLists)
        placeList(git.root(), l.list, l.kind, l.blueprintField, resourceTypeOf(l.extension), blueprints);
    return Error::success();
}

void ModuleObjects::placeList(const GFFStruct &git, const char *list, ObjectKind kind, const char *blueprintField,
                              uint16_t blueprintType, const BlueprintReader &blueprints) {
    for (const GFFStruct &entry : git.getList(list)) {
        WorldObject o;
        o.kind = kind;
        o.blueprint = entry.getString(blueprintField);
        GFF blueprint;
        if (!blueprints(o.blueprint, blueprintType, blueprint)) {
            _problems.push_back(std::string(objectKindName(kind)) + " " + o.blueprint + ": no blueprint");
            continue;
        }
        takeOver(blueprint.root(), o);
        takeOver(entry, o);
        if (kind == ObjectKind::kCreature)
            addConstitution(o);
        // Doors and placeables are placed by X, Y, Z and Bearing; the
        // rest by XPosition to ZPosition and X to ZOrientation, as the
        // program reads them (0x509f91, 0x5049fb).
        if (entry.find("X")) {
            o.position = {entry.getFloat("X"), entry.getFloat("Y"), entry.getFloat("Z")};
            o.bearing = entry.getFloat("Bearing");
        } else {
            o.position = {entry.getFloat("XPosition"), entry.getFloat("YPosition"), entry.getFloat("ZPosition")};
            o.orientation = {entry.getFloat("XOrientation"), entry.getFloat("YOrientation"),
                             entry.getFloat("ZOrientation")};
        }
        for (const GFFStruct &p : entry.getList("Geometry"))
            o.geometry.push_back({p.getFloat("PointX"), p.getFloat("PointY"), p.getFloat("PointZ")});
        o.id = ObjectId(kFirstId + _objects.size());
        _objects.push_back(std::move(o));
    }
}

WorldObject creatureOf(const GFF &blueprint, const std::string &resref) {
    WorldObject o;
    o.kind = ObjectKind::kCreature;
    o.blueprint = resref;
    takeOver(blueprint.root(), o);
    addConstitution(o);
    return o;
}

const WorldObject *ModuleObjects::find(ObjectId id) const {
    if (id < kFirstId || id - kFirstId >= _objects.size())
        return nullptr;
    return &_objects[id - kFirstId];
}

const WorldObject *ModuleObjects::findTag(std::string_view tag) const {
    for (const WorldObject &o : _objects)
        if (text::equalsIgnoreCase(o.tag, tag))
            return &o;
    return nullptr;
}

} // namespace reluva::odyssey
