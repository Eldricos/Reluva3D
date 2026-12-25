// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace reluva::strata {

enum class LightFx; // level.h

/** How a wall's special is set off. Saves keep these numbers: new ones go before kCount. */
enum class Trigger {
    kNone,        // by nothing: a scroll's, which is on from the start
    kWalkOnce,    // the player crossing the wall, the first time
    kWalkRepeat,  // the player crossing it, every time
    kUseOnce,     // the player pressing Use at it, the first time (a switch)
    kUseRepeat,   // pressing Use at it, every time
    kShoot,       // a shot hitting it, the first time
    kShootRepeat, // a shot hitting it, every time
    kCount
};

/** What a wall's special does. Saves keep these numbers: new ones go before kCount. */
enum class Action {
    kNone,
    kDoor,       // open the door, wait, close it
    kDoorOpen,   // open the door for good
    kDoorClose,  // close the door
    kLift,       // lower the floor to the lowest beside it, wait, raise it again
    kFloorRaise, // raise the floor to the next higher one beside it
    kFloorLower, // lower the floor to the lowest beside it
    kCrusher,    // the ceiling goes down to the floor and up again, for good, hurting what's under it
    kLightsOn,   // the light up to the brightest beside it
    kLightsOff,  // the light down to the darkest beside it
    kTeleport,   // the player (or monster) to the teleport destination with the wall's tag
    kExit,       // end the map
    kSecretExit, // end the map, to its secret next one
    kMessage,    // show the map's message number tag
    kScroll,     // the wall's textures move sideways, for good
    kCount
};

/** Which key a special asks for. */
enum class KeyColor { kNone, kRed, kBlue, kYellow, kCount };

/**
 * What a wall does: how it's set off, what it does then and the key it
 * asks for, in any combination. With tag 0 it works the sector across the
 * wall from whoever sets it off; with a tag, every sector so tagged.
 */
struct Special {
    Trigger trigger = Trigger::kNone;
    Action action = Action::kNone;
    KeyColor key = KeyColor::kNone;

    /** Whether it does anything at all. */
    explicit operator bool() const { return action != Action::kNone; }
    bool operator==(const Special &) const = default;
};

/**
 * A special ready-made under a name: what maps named specials by before
 * they gave the trigger and key apart, and the editor's quick picks.
 */
struct LineSpecial {
    const char *name;  // in map files
    const char *label; // in the editor
    Trigger trigger;
    Action action;
    KeyColor key = KeyColor::kNone;

    /** The special it stands for. */
    Special special() const { return {trigger, action, key}; }
};

/** Every ready-made special, in the editor's order. */
std::span<const LineSpecial> lineSpecials();
/** The ready-made special with these trigger, action and key, or nullptr. */
const LineSpecial *lineSpecialFor(const Special &s);

/**
 * What a map's `special=` names: an action, with its own trigger
 * (defaultTrigger), or one of the ready-made specials' names, which maps
 * written before `trigger=` use. An empty special for `none`; nullopt for
 * a name that's neither.
 */
std::optional<Special> specialNamed(std::string_view name);

/** The trigger a map's special has when it names none. */
Trigger defaultTrigger(Action a);

/** Whether a trigger stays after setting its special off, to do it again. */
bool repeats(Trigger t);

/** The names of triggers, actions and keys in map files, and back: nullopt for a name there's none of. */
///@{
const char *triggerName(Trigger t);
const char *actionName(Action a);
const char *keyName(KeyColor k);
std::optional<Trigger> triggerFromName(std::string_view name);
std::optional<Action> actionFromName(std::string_view name);
std::optional<KeyColor> keyFromName(std::string_view name);
///@}

/** Their names in the editor. */
///@{
const char *triggerLabel(Trigger t);
const char *actionLabel(Action a);
const char *keyLabel(KeyColor k);
///@}

/** A special's name in the editor: the ready-made one's, or its action's and trigger's. */
std::string specialLabel(const Special &s);

/** The name of a light effect in map files and the editor, and back. */
///@{
const char *lightFxName(LightFx fx);
LightFx lightFxFromName(std::string_view name);
///@}

} // namespace reluva::strata
