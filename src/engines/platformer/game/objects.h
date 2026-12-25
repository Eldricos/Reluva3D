// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/formats/level.h"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** What kind of value an object's property holds, for the editor. */
enum class PropKind {
    kNumber, // a whole number, from `min` to `max`
    kText,   // anything typed
    kChoice, // one of `choices`
    kLink,   // another object's `id`
    kLevel,  // a level's file in levels/
};

/** One property an object type takes. */
struct PropSpec {
    const char *key;
    const char *label;
    PropKind kind;
    const char *fallback; // its value when it isn't set
    std::vector<const char *> choices = {};
    int min = 0;
    int max = 0;
};

/** Where an object type can be placed. */
enum class Where { kLevel, kMap, kBoth };

/**
 * A type of object a level can hold: its name in level files, how the
 * editor shows it, and the properties it takes.
 */
struct ObjectSpec {
    const char *type;
    const char *label;
    const char *group; // the editor's heading for it
    Where where;
    bool area; // it covers an area (w x h tiles) the editor can size
    int w;     // its size when placed, in tiles
    int h;
    const char *icon; // the sprite frame the editor shows; empty: drawn by the editor
    const char *help; // a sentence for the editor's status line
    std::vector<PropSpec> props;
};

/** Every object type, in the order the editor lists them. */
const std::vector<ObjectSpec> &objectSpecs();

/** The spec of an object type; null for one the engine doesn't know. */
const ObjectSpec *findObjectSpec(std::string_view type);

/** A property's spec in a type's; null when the type takes none of that name. */
const PropSpec *findPropSpec(const ObjectSpec &spec, std::string_view key);

/** An object's size in tiles: an area's own, else its type's. */
void objectSize(const LevelObject &object, int &w, int &h);

/**
 * An object's property as the game takes it: its type's default when it
 * isn't set or isn't one of its choices, a number brought into its range.
 */
std::string objectProp(const LevelObject &object, const std::string &key);

/** The same as a whole number, or `fallback` when it isn't one. */
int objectNumber(const LevelObject &object, const std::string &key, int fallback = 0);

/**
 * The difficulty a game is played at; an object whose `skill` is above it
 * is left out of the level.
 */
enum Skill { kEasy, kNormal, kHard };

/** Whether the object is in its level at the given difficulty. */
bool objectAtSkill(const LevelObject &object, int skill);

/** The colours of keys, holders and doors. */
///@{
constexpr int kKeyColors = 4;
extern const char *const kKeyColorNames[kKeyColors];
/** The colour's number, -1 for "none" or another name. */
int keyColor(std::string_view name);
///@}

/** A direction's number for an arrow or a platform (dx and dy each -1 to 1), and its name. */
struct Direction {
    int dx = 0;
    int dy = 0;
};
/** Reads one of "left", "right", "up", "down", "up-left" ... "stop"; false for anything else. */
bool parseDirection(std::string_view name, Direction &out);

/**
 * Problems with a level that the game would play around but that its
 * author would want to know: no start, a link to no object, a level that
 * isn't there, a value a property can't have, two goal items on one tile.
 * Each a sentence; none for a level without any.
 * @param levelExists Whether a level file of that name is in the game.
 */
std::vector<std::string> checkLevel(const Level &level, const std::function<bool(const std::string &)> &levelExists);

} // namespace reluva::platformer
