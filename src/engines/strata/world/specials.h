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
    kKilled,      // the last monster with the wall's tag dying, once
    kCount
};

/** What a wall's special does. Saves keep these numbers: new ones go before kCount. */
enum class Action {
    kNone,
    kDoor,         // open the door, wait, close it
    kDoorOpen,     // open the door for good
    kDoorClose,    // close the door
    kLift,         // lower the floor to the lowest beside it, wait, raise it again
    kFloorRaise,   // raise the floor to the next higher one beside it
    kFloorLower,   // lower the floor to the lowest beside it
    kCrusher,      // the ceiling goes down to the floor and up again, for good, hurting what's under it
    kLightsOn,     // the light up to the brightest beside it
    kLightsOff,    // the light down to the darkest beside it
    kTeleport,     // the player (or monster) to the teleport destination with the wall's tag
    kExit,         // end the map
    kSecretExit,   // end the map, to its secret next one
    kMessage,      // show the map's message number tag
    kScroll,       // the wall's textures move sideways, for good
    kCeilingRaise, // raise the ceiling to the highest beside it
    kCeilingLower, // lower the ceiling to its floor
    kStairs,       // raise the floor a step, and the floors beyond with its texture a step more each
    kLiftEndless,  // a lift between the lowest and highest floor beside it, waiting at each, until stopped
    kLiftStop,     // stop an endless lift where it is
    kCrusherStop,  // stop a crusher where it is
    kElevator,     // floor and ceiling together, to the floor of the sector it's set off from
    kTravel,       // to the episode's floor numbered the wall's tag, the map left kept; tag 0 asks which
    kPush,         // slide the free-standing block the wall is on back, away from whoever pushed it
    kScript,       // the map script's "on trigger" handlers for the wall's tag
    kCount
};

/**
 * Where a floor or ceiling mover goes: beside it means the floors of the
 * sectors through its openings for a floor, their ceilings for a
 * ceiling. Saves keep these numbers: new ones go before kCount.
 */
enum class MoveTo {
    kOwn,     // the action's own: kNext for a floor raised, kLowest lowered, kHighest a ceiling raised, kFloor lowered
    kLowest,  // the lowest beside it
    kHighest, // the highest beside it
    kNext,    // the nearest beside it the way it goes
    kBy,      // Special::by units the way it goes
    kFloor,   // a ceiling down to its own floor
    kCeiling, // a floor up to its own ceiling
    kCount
};

/** The most a special's MoveTo::kBy distance may be, in map units; the least is 1. */
constexpr float kMaxSpecialBy = 4096;

/** How high each step of a stairs special is when its map gives no by=, in map units. */
constexpr float kStairStep = 16;

/** How far a push wall slides when its map gives no by=, in map units: two cells of the editor's 64 grid. */
constexpr float kPushDistance = 128;

/** Which key a special asks for. */
enum class KeyColor { kNone, kRed, kBlue, kYellow, kCount };

/**
 * The least and most a special's speed may be, in map units a second, and
 * its wait, in seconds: the least are as written in maps, to three
 * decimals, so that what's written reads back.
 */
///@{
constexpr float kMinSpecialSpeed = 1;
constexpr float kMaxSpecialSpeed = 4096;
constexpr float kMinSpecialWait = 0.01f;
constexpr float kMaxSpecialWait = 3600;
///@}

/** Whether a speed or wait is one a special may have: 0 (its action's own), or from the least to the most. */
///@{
inline bool validSpeed(float speed) {
    return speed == 0 || (speed >= kMinSpecialSpeed && speed <= kMaxSpecialSpeed);
}
inline bool validWait(float wait) {
    return wait == 0 || (wait >= kMinSpecialWait && wait <= kMaxSpecialWait);
}
///@}

/**
 * What a wall does: how it's set off, what it does then and the key it
 * asks for, in any combination, and how fast and how long what it moves
 * goes. With tag 0 it works the sector across the wall from whoever sets
 * it off; with a tag, every sector so tagged.
 */
struct Special {
    Trigger trigger = Trigger::kNone;
    Action action = Action::kNone;
    KeyColor key = KeyColor::kNone;
    float speed = 0;          // map units a second (a scroll's texels a second); 0 for the action's own
    float wait = 0;           // seconds a door stays open or a lift down; 0 for the action's own
    MoveTo to = MoveTo::kOwn; // where a floor or ceiling mover goes
    float by = 0;             // map units, 1 to kMaxSpecialBy, with MoveTo::kBy; else 0
    bool monsters = false;    // monsters set it off too, by walking over it or into it (monstersCan)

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

    /** The special it stands for, at its action's own speed and wait. */
    Special special() const { return {trigger, action, key}; }
};

/** Every ready-made special, in the editor's order. */
std::span<const LineSpecial> lineSpecials();
/** The ready-made special with the trigger, action and key `s` has, its speed and wait aside; or nullptr. */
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

/** Whether an action moves something at a speed (a scroll's texture, a mover), whether it waits, and whether it
 * moves a floor or ceiling somewhere (MoveTo). */
///@{
bool takesSpeed(Action a);
bool takesWait(Action a);
bool takesMoveTo(Action a);
///@}

/**
 * Whether a mover of action `a` can go to `to`: only a ceiling to its
 * floor, and only a floor to its ceiling; stairs only a distance, each
 * step's; an elevator only the lowest or highest floor beside it.
 */
bool validMoveTo(Action a, MoveTo to);

/** Whether action `a` moves a ceiling, not a floor. */
bool movesCeiling(Action a);

/**
 * Whether a monster can set `s` off with `how`: a door with no key that's
 * used, and a teleport walked over, always; with Special::monsters, any
 * special with no key walked over or used, but never an exit or a
 * message, which are the player's.
 */
bool monstersCan(const Special &s, Trigger how);

/** The names of triggers, actions and keys in map files, and back: nullopt for a name there's none of. */
///@{
const char *triggerName(Trigger t);
const char *actionName(Action a);
const char *keyName(KeyColor k);
const char *moveToName(MoveTo to);
std::optional<MoveTo> moveToFromName(std::string_view name);
std::optional<Trigger> triggerFromName(std::string_view name);
std::optional<Action> actionFromName(std::string_view name);
std::optional<KeyColor> keyFromName(std::string_view name);
///@}

/** Their names in the editor. */
///@{
const char *triggerLabel(Trigger t);
const char *actionLabel(Action a);
const char *keyLabel(KeyColor k);
/** Where a mover of action `a` goes, as the editor says it. */
const char *moveToLabel(MoveTo to, Action a);
///@}

/** A special's name in the editor: the ready-made one's, or its action's and trigger's. */
std::string specialLabel(const Special &s);

/** The name of a light effect in map files and the editor, and back. */
///@{
const char *lightFxName(LightFx fx);
LightFx lightFxFromName(std::string_view name);
///@}

} // namespace reluva::strata
