// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/game/things.h"
#include "engines/strata/world/specials.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::strata {

/** What sets off a script's handler. Saves keep these numbers: new ones go at the end. */
enum class ScriptEvent : uint8_t {
    kStart,   // the map's first tick
    kTrigger, // a wall's `script` special with the handler's tag set off
    kEnter,   // a player entering a sector with its tag
    kKilled,  // the last living monster with its tag killed
    kEvery,   // every so many ticks (its arg)
};

/** What one step of a handler does. */
enum class ScriptOp : uint8_t {
    kMessage, // text to every player
    kSpecial, // special's action on the sectors tagged `tag`
    kSet,     // var = value
    kAdd,     // var += value
    kIf,      // on to `target` unless var compares to value
    kJump,    // on to `target`
    kWait,    // value ticks before the next step
    kSound,   // sound, heard by every player
    kSpawn,   // a def at each teleport destination tagged `tag`
    kGive,    // a def's pickup to every living player
    kLight,   // the sectors tagged `tag` to light value
    kExit,    // end the map
    kSecretExit,
    kStop, // end this run
};

/** How an `if` compares a variable to a value. */
enum class ScriptCompare : uint8_t { kNonZero, kZero, kEqual, kNotEqual, kLess, kGreater, kLessEqual, kGreaterEqual };

/** A number, or a variable by its place in Script::variables. */
struct ScriptValue {
    bool variable = false;
    int number = 0;
};

/** One compiled step: which fields mean anything is by its op. */
struct ScriptStep {
    ScriptOp op = ScriptOp::kStop;
    int var = -1;
    ScriptValue value;
    ScriptCompare compare = ScriptCompare::kNonZero;
    int target = 0; // the step jumped to
    int tag = 0;
    int def = -1; // in the ThingCatalog
    Special special;
    Sound sound = Sound::kNone;
    std::string text;
    int line = 0; // in the script, from 1
};

/** An `on` block: what sets it off, and its steps. */
struct ScriptHandler {
    ScriptEvent event = ScriptEvent::kStart;
    int arg = 0; // a tag, or for kEvery ticks
    int line = 0;
    std::vector<ScriptStep> steps;
};

/** A map's script, compiled: its handlers in the file's order and its variables' names. */
struct Script {
    std::vector<ScriptHandler> handlers;
    std::vector<std::string> variables;
    bool empty() const { return handlers.empty(); }
};

/** What's wrong with a script, and on which line, from 1. */
struct ScriptError {
    int line = 0;
    std::string message;
};

/** Whether a script's `special` can run action `a`: those that work the sectors with a tag. */
bool worksSectors(Action a);

/** A word of a script's line, and where it starts in it, in bytes: a quoted one keeps its quotes. */
struct ScriptWord {
    size_t at = 0;
    std::string text;
};

/**
 * A line's words, as compileScript() splits it.
 * @param comment Set to where a # comment starts, or the line's length.
 * @return False for a quote with none closing it: the words before it are
 *         in `out`, and the quote, to the line's end, is the last.
 */
bool scriptWords(std::string_view line, std::vector<ScriptWord> &out, size_t &comment);

/** What a script's words may be, as compileScript() reads them: for the editor's colours and completion. */
///@{
const std::vector<std::string> &scriptEvents();
const std::vector<std::string> &scriptCommands(); // what a line in an "on" block may start with, bar if, else and end
const std::vector<std::string> &scriptComparisons();
std::vector<std::string> scriptActions(); // what "special" can run
std::vector<std::string> scriptSounds();
///@}

/** Whether `s` is a variable's name, as a script has them. */
bool scriptName(std::string_view s);

/**
 * Compiles a map's script (docs/engines/strata/formats/script.md), naming
 * things by `things`' types. On an error `out` is left empty.
 */
std::optional<ScriptError> compileScript(std::string_view text, const ThingCatalog &things, Script &out);

} // namespace reluva::strata
