// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/stamp.h"
#include "engines/platformer/formats/tileset.h"

#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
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

/** Where an object type, or one of its properties, does anything. */
enum class Where { kLevel, kMap, kBoth };

/** One property an object type takes. */
struct PropSpec {
    const char *key;
    const char *label;
    PropKind kind;
    const char *fallback; // its value when it isn't set
    std::vector<const char *> choices = {};
    int min = 0;
    int max = 0;
    bool optional = false;      // a kLevel that can be left unset
    bool lines = false;         // a kText of several lines, typed in a box: a sign's message
    Where where = Where::kBoth; // of a type placed in both, where it does anything; the editor offers it only there
};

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

/**
 * Whether a game has what an object type is for, so that the editor offers
 * it and a level places it: health and Health Ups only in a game with
 * health, a weapon only in one with weapons, a boost only in one with
 * boosts, an item to carry only in one with items, a box, a device, a
 * bonus word and its letters, each scripted event, a crate and a rope
 * only in one whose game.ini's `objects` has them; any other type in
 * every game.
 */
bool objectOffered(std::string_view type, const Project &project);

/** The most letters a Bonus Word has: those past it are left off. */
constexpr int kMaxWordLetters = 16;

/** Whether an Item Box can hold a pickup of this type: an item's, not "none". */
bool boxCanHold(std::string_view type);

/**
 * What an Item Box holds, as the pickup it would be placed alone: of its
 * Holds' type, with the rest of the box's properties, its own left out
 * (docs/engines/platformer/systems/objects.md#boxes-devices-and-letters).
 */
LevelObject boxContents(const LevelObject &box);

/** A Bonus Word's letters: its Word in capitals, to kMaxWordLetters letters, in UTF-8. */
std::string wordLetters(const LevelObject &word);

/** A word's letters, each a character of its UTF-8. */
std::vector<std::string> splitLetters(std::string_view word);

/** The Bonus Word a letter is of, by its Word; null for none in the level. */
const LevelObject *letterWord(const Level &level, const LevelObject &letter);

/** A Bonus Letter's letter: its place in its word; empty for one of no word, or past its end. */
std::string letterOf(const Level &level, const LevelObject &letter);

/** The spec of an object type; null for one the engine doesn't know. */
const ObjectSpec *findObjectSpec(std::string_view type);

/** A property's spec in a type's; null when the type takes none of that name. */
const PropSpec *findPropSpec(const ObjectSpec &spec, std::string_view key);

/** Whether a property does anything in a level, or a map, as `kind` says: its PropSpec::where. */
bool propHere(const PropSpec &prop, LevelKind kind);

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

/**
 * Whether a name can mark an exit taken in the finished levels: a plain
 * file name (plainFileName) that isn't a level's, which end in .lvl.
 */
bool markName(std::string_view name);

/** How many levels the finished ones include, leaving out exits' marks. */
int levelsDone(const std::set<std::string> &done);

/** The names a gate needs finished: its Opened By, then each of its Also Needs, split at spaces and commas. */
std::vector<std::string> gateNeeds(const LevelObject &gate);

/**
 * Whether a gate is open: each name it needs finished, at least its Levels
 * Done of levels finished, its Goal Items collected, and its Ability had.
 * One that needs nothing at all stays shut.
 * @param goals Goal items collected so far.
 * @param abilities The player's Ability bits.
 */
bool gateOpen(const LevelObject &gate, const std::set<std::string> &done, int goals, int abilities = kAllAbilities);

/** The Ability bits a level's power-ups give; none on a map, where a power-up does nothing. */
int abilitiesGiven(const Level &level);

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

/** Something Check finds wrong with a game, which its author would want to know. */
struct Problem {
    std::string level; // the level it's in, by its file in its episode's folder; empty: the game's own
    std::string text;  // a sentence
    int object = -1;   // the object it's about, by its place in the level's objects; -1: none
    int x = -1;        // that object's tile; -1 with none
    int y = -1;
    std::string episode = {}; // the episode it's of, by its id; empty: the whole game's, or a game without episodes

    /** As reluva-tool prints it: its episode, its level's file, then the sentence. */
    std::string line() const {
        return (episode.empty() ? std::string() : "episode " + episode + ", ") +
               (level.empty() ? text : level + ": " + text);
    }
};

/**
 * Problems with a level that the game would play around but that its
 * author would want to know: no start, a link to no object, a level that
 * isn't there, a value a property can't have, two goal items on one tile,
 * a door or a holder that nothing in the level opens or fills, an area
 * with no front tiles to open. None for a level without any; each with
 * Problem::level empty.
 * @param levelExists Whether a level file of that name is in the game.
 */
std::vector<Problem> checkLevel(const Level &level, const std::function<bool(const std::string &)> &levelExists);

/**
 * Every level's problems (checkLevel), and the game's as a whole that keep
 * it from being played or finished as meant: a start level, music or
 * backdrop that isn't there, more goal items to collect than the levels
 * have, a game with a world map that nothing wins, a level of a game
 * without one that leads nowhere and doesn't win, an entrance or a gate
 * whose level is a map (docs/engines/platformer/systems/objects.md#checking-a-game).
 * @param project The game as the episode checked plays it (episodeProject).
 * @param levels The game's levels and maps, by file name in `folder`.
 * @param hasFile Whether the game has a file, by its path in the game's
 *        folder: "levels/caves.lvl", "music/caves.mid", "sky.png".
 * @param folder Where the levels are, as levelsFolder says: "levels", "levels/two".
 */
std::vector<Problem> checkGame(const Project &project, const std::vector<std::pair<std::string, Level>> &levels,
                               const std::function<bool(const std::string &)> &hasFile,
                               const std::string &folder = kLevelsFolder);

/**
 * What would go wrong pasting a stamp in a game: its tiles past the
 * tileset's `tiles`, and its objects of a type the engine doesn't know.
 * As sentences, each naming the stamp.
 */
std::vector<std::string> stampProblems(const std::string &name, const Stamp &stamp, int tiles);

/**
 * Where a level puts the player with no room for them, which only its
 * tiles' settings tell: its start, a checkpoint or a teleporter another
 * takes them to, where the player's body standing would be in tiles solid
 * at its sides or below (a ledge stood in from below is no problem), or
 * in an Item Box or a Crate; on a map, any solid tile, as the map's walker
 * has it. And an Item Box over a wall tile, left once it's opened; a Crate
 * in a wall, or walled in at both sides; a Rope hanging into a wall. Each
 * with Problem::level empty.
 */
std::vector<Problem> roomProblems(const Level &level, const TileSet &tiles);

/**
 * checkGame on a game's folder, as the editor's Check and reluva-tool
 * check it: each level in levels/ named so the game can use it (.lvl in
 * any case) read, one that can't be read a problem, and the files named so
 * that it can't (badlyNamedFiles) problems too; each level's roomProblems;
 * then each stamp's, one that can't be read and stampProblems. A game of
 * episodes has each episode's folder checked so, with the episode's
 * settings, its problems with Problem::episode; those every episode has
 * alike are the game's, said once. Then what's wrong with the episodes
 * themselves: episodeProblems, and a folder, picture, story or ending
 * that isn't there.
 * @param tiles The game's tileset.
 * @param open A level being edited, checked in place of what its file,
 *        `openFile`, holds; null for none.
 * @param levelCount Set to how many levels it found, read or not; null for none.
 * @param openEpisode The episode whose folder the open level is in, by its place; -1 for a game without.
 */
std::vector<Problem> checkGameFolder(const std::filesystem::path &dir, const Project &project, const TileSet &tiles,
                                     const std::string &openFile = {}, const Level *open = nullptr,
                                     int *levelCount = nullptr, int openEpisode = -1);

} // namespace reluva::platformer
