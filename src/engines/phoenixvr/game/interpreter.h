// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Phoenix VR's script interpreter: variables, conditions, commands and
// when a warp's tests run. See docs/engines/phoenixvr/games/shmummy/systems/interpreter.md.

#include "engines/phoenixvr/formats/script.h"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::phoenixvr {

/** Whether the lines after a command still run, or the block it is in ends there. */
enum class Flow {
    kGoOn,
    kStop,
};

class Interpreter;

/** A command: it reads its arguments from the statement, and says whether the block goes on. */
using Command = std::function<Flow(Interpreter &, const Statement &)>;

/** The value of one of the engine's constants (`_ON_TEST`, `_KEY_ESCAPE`), by its exact name. */
std::optional<float> constant(std::string_view name);

/**
 * Runs a script's lines: its float variables, the conditions of `[ifand]`
 * and `[ifor]`, assignments, and commands by name, as game.exe's runner
 * does (0x4390a0). A command not defined is reported and passed over.
 */
class Interpreter {
public:
    /** Every variable the script declares, at the value it starts with (0 when none is given). */
    void load(const Script &script);

    /** A variable's value, by its exact name (case counts, as in the game). */
    std::optional<float> variable(std::string_view name) const;

    /** Sets a variable that is declared; false, and nothing set, if it isn't. */
    bool setVariable(std::string_view name, float value);

    /**
     * A word's value, as the game finds it (0x439950): a constant if it
     * starts with `_`, else a variable, else the number it starts with.
     */
    std::optional<float> evaluate(std::string_view word) const;

    /** Defines (or replaces) a command; names are matched in any case. */
    void define(std::string_view name, Command command);

    /** What a command not defined does; by default it is reported, and the lines go on. */
    void defineUnknown(Command command) { _unknown = std::move(command); }

    /** Runs lines in order, until one stops the block. */
    Flow run(const std::vector<Statement> &lines);

    /** Whether an `[ifand]` or `[ifor]` holds (0x4399f0, 0x439f50). */
    bool holds(const Statement &statement);

    /**
     * Runs what entering a warp runs (0x438af0): its test -1's `[in]` if it
     * has one, else its unmarked lines.
     */
    Flow enter(const Warp &warp);

    /**
     * Runs what a click on a test runs: its `[clic]` if marked; else its
     * unmarked lines, but only if it has neither `[in]` nor `[out]`.
     */
    Flow click(const Test &test);

    /**
     * Forgets which hot spots and sprites the pointer was over; a warp
     * just entered has it over none.
     */
    void resetHover();

    /** What a step of the pointer came to. */
    struct Hovered {
        Flow flow = Flow::kGoOn;
        bool clickTaken = false; // a click found a test under the pointer, and goes no further
    };

    /**
     * One step of the pointer over a warp's hot spots (0x4497a0), or its
     * sprites (`sprites`, 0x43d650): the `[out]` of every one it left,
     * then the `[in]` of every one it came over, then, if `clicked`, the
     * click of every one it is over. A hot spot's click that ends its
     * lines stops the others'; a sprite's doesn't.
     *
     * @param inside Whether the pointer is over each one: hot spot n, in
     *               the `.tst`'s order, is `[test]:n`; warp sprite slot n
     *               is `[stest]:n`.
     */
    Hovered hover(const Warp &warp, const std::vector<bool> &inside, bool clicked, bool sprites = false);

    /**
     * `Event(n[, kind])` (0x448830, 0x438fd0): test n of the warp, its
     * `[in]` (kind 0), its `[out]` (1), or what a click on it runs (2, as
     * when no kind is given) but whatever its other parts.
     */
    Flow event(const Warp &warp, int n, int kind);

    /** Reports a problem with a line, as the game logs one. */
    void report(int line, const std::string &message);

    /** What has been reported since the last call, oldest first. */
    std::vector<std::string> takeReports();

    /** Ends the script: `end`, `end_script` and `quit_script` (0x43ab20). */
    void endScript() { _ended = true; }

    /** Whether the script has been ended. */
    bool ended() const { return _ended; }

private:
    struct Variable {
        std::string name;
        float value = 0.0f;
    };

    Flow statement(const Statement &st);
    std::optional<bool> condition(const Condition &cond, int line);

    std::vector<Variable> _variables;
    std::map<std::string, Command> _commands; // by lower-case name
    Command _unknown;
    std::vector<bool> _inside;
    std::vector<bool> _insideSprites;
    std::vector<std::string> _reports;
    bool _ended = false;
};

/**
 * Defines the commands that only work on variables and the block:
 * `add`, `sub`, `mul`, `div`, `and`, `or`, `not`, `break`, and `end`,
 * `end_script` and `quit_script`.
 */
void defineCoreCommands(Interpreter &interpreter);

/** Whether a command has `args` arguments; if not, reports it, as the game's commands do. */
bool checkArgs(Interpreter &interpreter, const Statement &st, size_t args);

} // namespace reluva::phoenixvr
