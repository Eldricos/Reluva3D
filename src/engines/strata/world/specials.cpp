// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/world/specials.h"

#include "engines/strata/world/level.h"

#include <array>

namespace reluva::strata {

namespace {

// Maps written before trigger= name these, so they stay as they are; a name that's also an action's has
// that action's own trigger and no key, so it reads the same either way.
const LineSpecial kSpecials[] = {
    {"door", "Door (Use)", Trigger::kUseRepeat, Action::kDoor},
    {"door_red", "Red Key Door (Use)", Trigger::kUseRepeat, Action::kDoor, KeyColor::kRed},
    {"door_blue", "Blue Key Door (Use)", Trigger::kUseRepeat, Action::kDoor, KeyColor::kBlue},
    {"door_yellow", "Yellow Key Door (Use)", Trigger::kUseRepeat, Action::kDoor, KeyColor::kYellow},
    {"door_open_switch", "Open Door (Switch)", Trigger::kUseOnce, Action::kDoorOpen},
    {"door_open_walk", "Open Door (Walk Over)", Trigger::kWalkOnce, Action::kDoorOpen},
    {"door_close_walk", "Close Door (Walk Over)", Trigger::kWalkOnce, Action::kDoorClose},
    {"door_open_shoot", "Open Door (Shoot)", Trigger::kShoot, Action::kDoorOpen},
    {"lift", "Lift (Use)", Trigger::kUseRepeat, Action::kLift},
    {"lift_walk", "Lift (Walk Over)", Trigger::kWalkRepeat, Action::kLift},
    {"floor_raise_switch", "Raise Floor (Switch)", Trigger::kUseOnce, Action::kFloorRaise},
    {"floor_lower_switch", "Lower Floor (Switch)", Trigger::kUseOnce, Action::kFloorLower},
    {"floor_raise_walk", "Raise Floor (Walk Over)", Trigger::kWalkOnce, Action::kFloorRaise},
    {"floor_lower_walk", "Lower Floor (Walk Over)", Trigger::kWalkOnce, Action::kFloorLower},
    {"crusher_walk", "Start Crusher (Walk Over)", Trigger::kWalkOnce, Action::kCrusher},
    {"lights_on_switch", "Lights On (Switch)", Trigger::kUseRepeat, Action::kLightsOn},
    {"lights_off_switch", "Lights Off (Switch)", Trigger::kUseRepeat, Action::kLightsOff},
    {"lights_off_walk", "Lights Off (Walk Over)", Trigger::kWalkOnce, Action::kLightsOff},
    {"teleport", "Teleport (Walk Over)", Trigger::kWalkRepeat, Action::kTeleport},
    {"exit", "Exit (Switch)", Trigger::kUseOnce, Action::kExit},
    {"exit_walk", "Exit (Walk Over)", Trigger::kWalkOnce, Action::kExit},
    {"exit_secret", "Secret Exit (Switch)", Trigger::kUseOnce, Action::kSecretExit},
    {"message", "Message (Use)", Trigger::kUseRepeat, Action::kMessage},
    {"message_walk", "Message (Walk Over)", Trigger::kWalkOnce, Action::kMessage},
    {"scroll", "Scrolling Texture", Trigger::kNone, Action::kScroll},
    {"door_open_red_switch", "Open Door (Red Key Switch)", Trigger::kUseOnce, Action::kDoorOpen, KeyColor::kRed},
    {"door_open_blue_switch", "Open Door (Blue Key Switch)", Trigger::kUseOnce, Action::kDoorOpen, KeyColor::kBlue},
    {"door_open_yellow_switch", "Open Door (Yellow Key Switch)", Trigger::kUseOnce, Action::kDoorOpen,
     KeyColor::kYellow},
};

struct Named {
    const char *name;  // in map files
    const char *label; // in the editor
};

constexpr std::array<Named, size_t(Trigger::kCount)> kTriggers = {{
    {"none", "Nothing"},
    {"walk_once", "Walk Over Once"},
    {"walk_repeat", "Walk Over"},
    {"use_once", "Use Once"},
    {"use_repeat", "Use"},
    {"shoot_once", "Shoot Once"},
    {"shoot_repeat", "Shoot"},
    {"killed", "Tagged Monsters Killed"},
}};

struct ActionInfo {
    const char *name;
    const char *label;
    Trigger trigger; // when a map gives none
};

constexpr std::array<ActionInfo, size_t(Action::kCount)> kActions = {{
    {"none", "Nothing", Trigger::kNone},
    {"door", "Door", Trigger::kUseRepeat},
    {"door_open", "Open Door", Trigger::kUseOnce},
    {"door_close", "Close Door", Trigger::kWalkOnce},
    {"lift", "Lift", Trigger::kUseRepeat},
    {"floor_raise", "Raise Floor", Trigger::kUseOnce},
    {"floor_lower", "Lower Floor", Trigger::kUseOnce},
    {"crusher", "Crusher", Trigger::kWalkOnce},
    {"lights_on", "Lights On", Trigger::kUseRepeat},
    {"lights_off", "Lights Off", Trigger::kUseRepeat},
    {"teleport", "Teleport", Trigger::kWalkRepeat},
    {"exit", "Exit", Trigger::kUseOnce},
    {"exit_secret", "Secret Exit", Trigger::kUseOnce},
    {"message", "Message", Trigger::kUseRepeat},
    {"scroll", "Scroll", Trigger::kNone},
    {"ceiling_raise", "Raise Ceiling", Trigger::kUseOnce},
    {"ceiling_lower", "Lower Ceiling", Trigger::kUseOnce},
    {"stairs", "Build Stairs", Trigger::kUseOnce},
    {"lift_endless", "Endless Lift", Trigger::kUseOnce},
    {"lift_stop", "Stop Lift", Trigger::kUseOnce},
    {"crusher_stop", "Stop Crusher", Trigger::kUseOnce},
    {"elevator", "Elevator", Trigger::kUseRepeat},
    {"travel", "Travel to a Floor", Trigger::kUseRepeat},
    {"push", "Push Wall", Trigger::kUseOnce},
    {"script", "Run Script", Trigger::kUseOnce},
}};

constexpr std::array<Named, size_t(MoveTo::kCount)> kMoveTos = {{
    {"own", "Own"},
    {"lowest", "Lowest beside it"},
    {"highest", "Highest beside it"},
    {"next", "Next beside it"},
    {"by", "A distance"},
    {"floor", "Its floor"},
    {"ceiling", "Its ceiling"},
}};

constexpr std::array<Named, size_t(KeyColor::kCount)> kKeys = {{
    {"none", "None"},
    {"red", "Red"},
    {"blue", "Blue"},
    {"yellow", "Yellow"},
}};

constexpr std::array<const char *, size_t(LightFx::kCount)> kLightFxNames = {"none", "flicker", "strobe", "strobe_slow",
                                                                             "glow"};

template<typename E, typename Table>
std::optional<E> fromName(const Table &table, std::string_view name) {
    for (size_t i = 0; i < table.size(); ++i)
        if (name == table[i].name)
            return E(i);
    return std::nullopt;
}

template<typename Table, typename E>
const auto &entry(const Table &table, E value) {
    const size_t i = size_t(value);
    return table[i < table.size() ? i : 0];
}

} // namespace

std::span<const LineSpecial> lineSpecials() {
    return kSpecials;
}

const LineSpecial *lineSpecialFor(const Special &s) {
    for (const LineSpecial &l : kSpecials)
        if (l.trigger == s.trigger && l.action == s.action && l.key == s.key)
            return &l;
    return nullptr;
}

std::optional<Special> specialNamed(std::string_view name) {
    if (const auto action = actionFromName(name))
        return Special{defaultTrigger(*action), *action};
    for (const LineSpecial &l : kSpecials)
        if (name == l.name)
            return l.special();
    return std::nullopt;
}

Trigger defaultTrigger(Action a) {
    return entry(kActions, a).trigger;
}

bool repeats(Trigger t) {
    return t == Trigger::kWalkRepeat || t == Trigger::kUseRepeat || t == Trigger::kShootRepeat;
}

bool takesSpeed(Action a) {
    switch (a) {
    case Action::kDoor:
    case Action::kDoorOpen:
    case Action::kDoorClose:
    case Action::kLift:
    case Action::kFloorRaise:
    case Action::kFloorLower:
    case Action::kCrusher:
    case Action::kScroll:
    case Action::kCeilingRaise:
    case Action::kCeilingLower:
    case Action::kStairs:
    case Action::kLiftEndless:
    case Action::kElevator:
    case Action::kPush:
        return true;
    default:
        return false;
    }
}

bool takesWait(Action a) {
    return a == Action::kDoor || a == Action::kLift || a == Action::kLiftEndless;
}

bool takesMoveTo(Action a) {
    return a == Action::kFloorRaise || a == Action::kFloorLower || a == Action::kCeilingRaise ||
           a == Action::kCeilingLower || a == Action::kStairs || a == Action::kElevator || a == Action::kPush;
}

bool movesCeiling(Action a) {
    return a == Action::kCeilingRaise || a == Action::kCeilingLower;
}

bool validMoveTo(Action a, MoveTo to) {
    if (!takesMoveTo(a) || to >= MoveTo::kCount)
        return to == MoveTo::kOwn;
    if (a == Action::kStairs || a == Action::kPush)
        return to == MoveTo::kOwn || to == MoveTo::kBy;
    if (a == Action::kElevator)
        return to == MoveTo::kOwn || to == MoveTo::kLowest || to == MoveTo::kHighest;
    if (to == MoveTo::kFloor)
        return movesCeiling(a);
    if (to == MoveTo::kCeiling)
        return !movesCeiling(a);
    return true;
}

bool monstersCan(const Special &s, Trigger how) {
    const bool use = how == Trigger::kUseOnce || how == Trigger::kUseRepeat;
    const bool walk = how == Trigger::kWalkOnce || how == Trigger::kWalkRepeat;
    if (s.key != KeyColor::kNone)
        return false;
    if ((s.action == Action::kDoor && use) || (s.action == Action::kTeleport && walk))
        return true;
    const bool players = s.action == Action::kExit || s.action == Action::kSecretExit || s.action == Action::kMessage ||
                         s.action == Action::kTravel;
    return s.monsters && !players && (use || walk);
}

const char *triggerName(Trigger t) {
    return entry(kTriggers, t).name;
}

const char *actionName(Action a) {
    return entry(kActions, a).name;
}

const char *keyName(KeyColor k) {
    return entry(kKeys, k).name;
}

const char *moveToName(MoveTo to) {
    return entry(kMoveTos, to).name;
}

std::optional<MoveTo> moveToFromName(std::string_view name) {
    return fromName<MoveTo>(kMoveTos, name);
}

const char *moveToLabel(MoveTo to, Action a) {
    if (to != MoveTo::kOwn)
        return entry(kMoveTos, to).label;
    switch (a) {
    case Action::kFloorRaise:
        return "Own, next beside it";
    case Action::kFloorLower:
        return "Own, lowest beside it";
    case Action::kCeilingRaise:
        return "Own, highest beside it";
    case Action::kCeilingLower:
        return "Own, its floor";
    case Action::kStairs:
        return "Own, steps of 16";
    case Action::kElevator:
        return "Own, the floor it's called from";
    case Action::kPush:
        return "Own, 128 back";
    default:
        return entry(kMoveTos, to).label;
    }
}

std::optional<Trigger> triggerFromName(std::string_view name) {
    return fromName<Trigger>(kTriggers, name);
}

std::optional<Action> actionFromName(std::string_view name) {
    return fromName<Action>(kActions, name);
}

std::optional<KeyColor> keyFromName(std::string_view name) {
    return fromName<KeyColor>(kKeys, name);
}

const char *triggerLabel(Trigger t) {
    return entry(kTriggers, t).label;
}

const char *actionLabel(Action a) {
    return entry(kActions, a).label;
}

const char *keyLabel(KeyColor k) {
    return entry(kKeys, k).label;
}

std::string specialLabel(const Special &s) {
    if (const LineSpecial *l = lineSpecialFor(s))
        return l->label;
    if (!s)
        return actionLabel(Action::kNone);
    std::string out = std::string(actionLabel(s.action)) + " (" + triggerLabel(s.trigger);
    if (s.key != KeyColor::kNone)
        out += std::string(", ") + keyLabel(s.key) + " Key";
    return out + ")";
}

const char *lightFxName(LightFx fx) {
    const size_t i = size_t(fx);
    return i < kLightFxNames.size() ? kLightFxNames[i] : "none";
}

LightFx lightFxFromName(std::string_view name) {
    for (size_t i = 0; i < kLightFxNames.size(); ++i)
        if (name == kLightFxNames[i])
            return LightFx(i);
    return LightFx::kNone;
}

} // namespace reluva::strata
