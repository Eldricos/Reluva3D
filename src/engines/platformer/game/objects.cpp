// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/game/objects.h"

#include "engines/platformer/formats/text_file.h"

#include <algorithm>
#include <limits>
#include <set>
#include <utility>

namespace reluva::platformer {

const char *const kKeyColorNames[kKeyColors] = {"red", "blue", "green", "yellow"};

namespace {

// Properties several types share.
PropSpec skillProp() {
    return {"skill", "Skill", PropKind::kChoice, "easy", {"easy", "normal", "hard"}};
}
PropSpec facingProp() {
    return {"dir", "Facing", PropKind::kChoice, "left", {"left", "right"}};
}
PropSpec idProp() {
    return {"id", "Name", PropKind::kText, ""};
}
PropSpec colorProp(const char *fallback) {
    return {"color", "Colour", PropKind::kChoice, fallback, {"red", "blue", "green", "yellow"}};
}
PropSpec onProp(const char *fallback) {
    return {"on", "At First", PropKind::kChoice, fallback, {"off", "on"}};
}

std::vector<ObjectSpec> makeSpecs() {
    const std::vector<const char *> kDirections = {"left",     "right",     "up",         "down", "up-left",
                                                   "up-right", "down-left", "down-right", "stop"};
    return {
        {"start",
         "Player Start",
         "Player",
         Where::kBoth,
         false,
         1,
         1,
         "player.stand",
         "Where the player starts: one in each level and map",
         {}},
        {"checkpoint",
         "Checkpoint",
         "Player",
         Where::kLevel,
         false,
         1,
         2,
         "checkpoint.off",
         "Touched, the player starts here again after losing a life, the level as it was then",
         {}},
        {"exit", "Exit Door", "Player", Where::kLevel, false, 1, 2, "exit", "Up at it leaves the level, finished", {}},
        {"sign",
         "Message Sign",
         "Player",
         Where::kBoth,
         false,
         1,
         1,
         "sign",
         "Up at it shows its message",
         {{"text", "Message", PropKind::kText, "Hello!"}}},

        {"points",
         "Points",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.100",
         "Worth its points when collected",
         {{"value", "Points", PropKind::kChoice, "100", {"100", "200", "500", "1000", "2000", "5000"}}, skillProp()}},
        {"drop",
         "Drop",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.drop0",
         "Enough of them make an extra life (game.ini's drops_for_life)",
         {skillProp()}},
        {"life", "Extra Life", "Items", Where::kLevel, false, 1, 1, "item.life", "One more life", {skillProp()}},
        {"ammo",
         "Ammo",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.ammo",
         "Shots for the blaster",
         {{"amount", "Shots", PropKind::kNumber, "5", {}, 1, 99}, skillProp()}},
        {"key",
         "Key Gem",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.key.red",
         "Opens a door of its colour, or fills a holder",
         {colorProp("red")}},
        {"goal",
         "Goal Item",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.goal0",
         "Collect game.ini's goal_count of them to win; each is taken once",
         {}},

        {"walker",
         "Walker",
         "Enemies",
         Where::kLevel,
         false,
         1,
         1,
         "walker0",
         "Walks to and fro, turning at walls and edges; a shot stuns it",
         {facingProp(), {"shots", "Shots to Stun", PropKind::kNumber, "1", {}, 1, 20}, skillProp()}},
        {"hopper",
         "Hopper",
         "Enemies",
         Where::kLevel,
         false,
         1,
         1,
         "hopper0",
         "Hops towards the player; a shot stuns it",
         {facingProp(), {"shots", "Shots to Stun", PropKind::kNumber, "1", {}, 1, 20}, skillProp()}},
        {"flyer",
         "Flyer",
         "Enemies",
         Where::kLevel,
         false,
         1,
         1,
         "flyer0",
         "Flies in waves, drifting towards the player; a shot stuns it",
         {facingProp(), {"shots", "Shots to Stun", PropKind::kNumber, "1", {}, 1, 20}, skillProp()}},
        {"charger",
         "Charger",
         "Enemies",
         Where::kLevel,
         false,
         1,
         1,
         "charger0",
         "Walks, and charges at a player it sees ahead; a shot stuns it",
         {facingProp(), {"shots", "Shots to Stun", PropKind::kNumber, "2", {}, 1, 20}, skillProp()}},
        {"dropper",
         "Dropper",
         "Enemies",
         Where::kLevel,
         false,
         1,
         1,
         "dropper0",
         "Clings to a ceiling and drops on a player below; a shot stuns it",
         {{"shots", "Shots to Stun", PropKind::kNumber, "1", {}, 1, 20}, skillProp()}},
        {"guard",
         "Guard",
         "Enemies",
         Where::kLevel,
         false,
         1,
         1,
         "guard0",
         "Walks to and fro and can't be stunned: shots only stop it a moment",
         {facingProp(), skillProp()}},
        {"shooter",
         "Shooter",
         "Enemies",
         Where::kLevel,
         false,
         1,
         1,
         "shooter",
         "Fixed, firing darts in its direction",
         {{"dir", "Fires", PropKind::kChoice, "left", {"left", "right", "up", "down"}},
          {"interval", "Ticks Between", PropKind::kNumber, "120", {}, 20, 6000},
          skillProp()}},

        {"platform",
         "Moving Platform",
         "Platforms",
         Where::kLevel,
         false,
         2,
         1,
         "platform",
         "Moves until an arrow turns it; a switch can stop and start it",
         {idProp(),
          onProp("on"),
          {"dir", "Moving", PropKind::kChoice, "right", kDirections},
          {"speed", "Speed", PropKind::kNumber, "12", {}, 1, 64}}},
        {"arrow",
         "Platform Arrow",
         "Platforms",
         Where::kLevel,
         false,
         1,
         1,
         "",
         "A platform reaching it moves its way after (unseen in play)",
         {{"dir", "Points", PropKind::kChoice, "up", kDirections}}},
        {"fallplat",
         "Falling Platform",
         "Platforms",
         Where::kLevel,
         false,
         2,
         1,
         "fallplat",
         "Sinks while stood on, and comes back up after",
         {}},

        {"switch",
         "Switch",
         "Mechanisms",
         Where::kLevel,
         false,
         1,
         1,
         "switch.off",
         "Up at it switches its target: a bridge, a door, a platform or a zapper",
         {{"target", "Target", PropKind::kLink, ""}}},
        {"bridge",
         "Bridge",
         "Mechanisms",
         Where::kLevel,
         true,
         4,
         1,
         "",
         "The front tiles in its area come and go with a switch",
         {idProp(), onProp("off")}},
        {"holder",
         "Gem Holder",
         "Mechanisms",
         Where::kLevel,
         false,
         1,
         1,
         "holder.empty",
         "Takes a key gem of its colour and opens its target",
         {colorProp("red"), {"target", "Target", PropKind::kLink, ""}}},
        {"door",
         "Door",
         "Mechanisms",
         Where::kLevel,
         true,
         1,
         3,
         "",
         "The front tiles in its area open: touched with a key gem of its colour, or by a switch or a holder",
         {idProp(), {"color", "Key", PropKind::kChoice, "none", {"none", "red", "blue", "green", "yellow"}}}},
        {"zapper",
         "Zapper Beam",
         "Mechanisms",
         Where::kLevel,
         true,
         1,
         4,
         "",
         "A beam fatal to touch, on and off in turn; a switch stops and starts it",
         {idProp(),
          onProp("on"),
          {"on_ticks", "Ticks On", PropKind::kNumber, "90", {}, 1, 6000},
          {"off_ticks", "Ticks Off", PropKind::kNumber, "90", {}, 0, 6000},
          {"delay", "Ticks Late", PropKind::kNumber, "0", {}, 0, 6000}}},

        {"entrance",
         "Level Entrance",
         "World Map",
         Where::kMap,
         false,
         1,
         1,
         "entrance",
         "Jump or shoot on it to play its level",
         {{"level", "Level", PropKind::kLevel, ""}, {"replay", "Replay", PropKind::kChoice, "no", {"no", "yes"}}}},
        {"gate",
         "Gate",
         "World Map",
         Where::kMap,
         true,
         1,
         1,
         "",
         "Its front tiles go once its level is done",
         {{"level", "Opened By", PropKind::kLevel, ""}}},
        {"teleport",
         "Teleporter",
         "World Map",
         Where::kMap,
         false,
         1,
         1,
         "teleport0",
         "Takes the player to its target teleporter",
         {idProp(), {"target", "Target", PropKind::kLink, ""}}},
    };
}

// Whether a value is one a property can have: a choice among its own, a number in its range; any for the rest.
bool allowed(const PropSpec &prop, const std::string &value) {
    int number = 0;
    switch (prop.kind) {
    case PropKind::kNumber:
        return parseNumber(value, number, prop.min, prop.max);
    case PropKind::kChoice:
        return std::find(prop.choices.begin(), prop.choices.end(), value) != prop.choices.end();
    default:
        return true;
    }
}

} // namespace

const std::vector<ObjectSpec> &objectSpecs() {
    static const std::vector<ObjectSpec> kSpecs = makeSpecs();
    return kSpecs;
}

const ObjectSpec *findObjectSpec(std::string_view type) {
    for (const ObjectSpec &spec : objectSpecs())
        if (type == spec.type)
            return &spec;
    return nullptr;
}

const PropSpec *findPropSpec(const ObjectSpec &spec, std::string_view key) {
    for (const PropSpec &prop : spec.props)
        if (key == prop.key)
            return &prop;
    return nullptr;
}

std::string objectProp(const LevelObject &object, const std::string &key) {
    const ObjectSpec *spec = findObjectSpec(object.type);
    const PropSpec *prop = spec ? findPropSpec(*spec, key) : nullptr;
    const auto it = object.props.find(key);
    if (it == object.props.end())
        return prop ? prop->fallback : "";
    if (!prop || allowed(*prop, it->second))
        return it->second;
    int number = 0;
    if (prop->kind == PropKind::kNumber &&
        parseNumber(it->second, number, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()))
        return std::to_string(std::clamp(number, prop->min, prop->max));
    return prop->fallback;
}

int objectNumber(const LevelObject &object, const std::string &key, int fallback) {
    int value = 0;
    return parseNumber(objectProp(object, key), value, -1000000, 1000000) ? value : fallback;
}

void objectSize(const LevelObject &object, int &w, int &h) {
    const ObjectSpec *spec = findObjectSpec(object.type);
    if (spec && !spec->area) {
        w = spec->w;
        h = spec->h;
    } else {
        w = std::max(1, object.w);
        h = std::max(1, object.h);
    }
}

bool objectAtSkill(const LevelObject &object, int skill) {
    const std::string at = objectProp(object, "skill");
    const int needs = at == "hard" ? kHard : at == "normal" ? kNormal : kEasy;
    return skill >= needs;
}

int keyColor(std::string_view name) {
    for (int i = 0; i < kKeyColors; ++i)
        if (name == kKeyColorNames[i])
            return i;
    return -1;
}

bool parseDirection(std::string_view name, Direction &out) {
    static const struct {
        const char *name;
        Direction d;
    } kNames[] = {{"left", {-1, 0}},      {"right", {1, 0}},      {"up", {0, -1}},
                  {"down", {0, 1}},       {"up-left", {-1, -1}},  {"up-right", {1, -1}},
                  {"down-left", {-1, 1}}, {"down-right", {1, 1}}, {"stop", {0, 0}}};
    for (const auto &n : kNames)
        if (name == n.name) {
            out = n.d;
            return true;
        }
    return false;
}

std::vector<std::string> checkLevel(const Level &level, const std::function<bool(const std::string &)> &levelExists) {
    std::vector<std::string> problems;
    std::set<std::string> ids;
    std::set<std::pair<int, int>> goals;
    int starts = 0;
    for (const LevelObject &object : level.objects) {
        if (object.type == "start")
            ++starts;
        // A saved game knows a goal item by its tile.
        if (object.type == "goal" && !goals.insert({object.x, object.y}).second)
            problems.push_back("Two Goal Items are at " + std::to_string(object.x) + "," + std::to_string(object.y) +
                               ", which saved games can't tell apart");
        const std::string id = object.prop("id");
        if (!id.empty() && !ids.insert(id).second)
            problems.push_back("Two objects are named " + id);
    }
    if (starts == 0)
        problems.push_back("It has no Player Start");
    if (starts > 1)
        problems.push_back("It has more than one Player Start: the first is used");
    for (const LevelObject &object : level.objects) {
        const ObjectSpec *spec = findObjectSpec(object.type);
        const std::string at = " at " + std::to_string(object.x) + "," + std::to_string(object.y);
        if (!spec) {
            problems.push_back("The engine has no object called " + object.type + at);
            continue;
        }
        const bool here =
            spec->where == Where::kBoth || (spec->where == Where::kMap) == (level.kind == LevelKind::kMap);
        if (!here)
            problems.push_back(std::string("A ") + spec->label + " does nothing in a " +
                               (level.kind == LevelKind::kMap ? "map" : "level") + at);
        for (const PropSpec &prop : spec->props) {
            const std::string value = object.prop(prop.key);
            if (object.props.count(prop.key) && !allowed(prop, value))
                problems.push_back(std::string("The ") + spec->label + at + " can't have " + prop.label + " \"" +
                                   value + "\": the game uses " + objectProp(object, prop.key));
            if (prop.kind == PropKind::kLink && !value.empty() && !ids.count(value))
                problems.push_back(std::string("The ") + spec->label + at + "'s target " + value + " isn't there");
            if (prop.kind == PropKind::kLink && value.empty() && object.type != "teleport")
                problems.push_back(std::string("The ") + spec->label + at + " has no target");
            if (prop.kind == PropKind::kLevel && (value.empty() || !levelExists(value)))
                problems.push_back(std::string("The ") + spec->label + at + "'s level " +
                                   (value.empty() ? "isn't set" : value + " isn't in the game"));
        }
    }
    if (level.kind == LevelKind::kLevel) {
        bool exits = false;
        for (const LevelObject &object : level.objects)
            exits = exits || object.type == "exit";
        if (!exits)
            problems.push_back("It has no Exit Door");
    }
    if (!level.next.empty() && !levelExists(level.next))
        problems.push_back("The next level, " + level.next + ", isn't in the game");
    return problems;
}

} // namespace reluva::platformer
