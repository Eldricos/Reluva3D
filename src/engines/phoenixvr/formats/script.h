// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Phoenix VR's scripts (script.lst). See docs/engines/phoenixvr/games/shmummy/formats/script.md.

#include "common/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::phoenixvr {

/** One comparison of an `[ifand]` or `[ifor]`: `left op right`, each a variable's name or a number. */
struct Condition {
    std::string left;
    std::string op; // "=", "!=", "<" or ">"
    std::string right;
};

/** A line of a script that does something, or a condition and the lines it governs. */
struct Statement {
    enum class Kind {
        kCommand, // name(args...)
        kAssign,  // name = args[0]
        kIf,      // [ifand] or [ifor]: conditions, then `then`, else `otherwise`
    };
    Kind kind = Kind::kCommand;
    int line = 0;     // in the script, from 1
    std::string name; // the command, as written ("sh_goto_warp"), or the variable assigned
    // A command's arguments, as written but for the spaces around them; an
    // assignment's value (a number or a variable's name).
    std::vector<std::string> args;
    bool any = false; // [ifor]: one condition is enough
    std::vector<Condition> conditions;
    std::vector<Statement> then;
    std::vector<Statement> otherwise;
};

/**
 * A hot spot's script: a `[test]:n` (or a `[stest]:n`, which a click
 * doesn't start) and its three parts: what a click does (the lines before
 * any part's mark, or after `[clic]`), and what the pointer's coming over
 * it (`[in]`) and leaving it (`[out]`) do. Test -1 is run on entering the
 * warp.
 */
struct Test {
    int id = 0;
    bool sub = false; // a [stest]
    int line = 0;
    std::vector<Statement> click;
    std::vector<Statement> enter;
    std::vector<Statement> leave;
};

/** A place: its picture (.vr), its hot spots (.tst), and their scripts. */
struct Warp {
    std::string picture;
    std::string hotSpots;
    int line = 0;
    std::vector<Test> tests;

    /** Its test `id` (a [stest] if `sub`), or nullptr. */
    const Test *test(int id, bool sub = false) const;
};

/** A variable a script declares, and the value it starts with ("" when none is given). */
struct Variable {
    std::string name;
    std::string value;
    int line = 0;
};

/** A script file: its variables and its warps, in the order written. */
struct Script {
    std::vector<Variable> variables;
    std::vector<Warp> warps;

    /** The warp showing `picture` (in any case), or nullptr. */
    const Warp *warp(std::string_view picture) const;
};

/**
 * Reads a script. Its keywords and names are in any case, `;` and `//`
 * start a comment, lines end in CR LF or LF. Fails, naming the line, on
 * what it can't read: an unknown mark, a line outside a test, an
 * `[endif]` or `[else]` with no `[ifand]` open, or an `[ifand]` not closed
 * by the end of its test.
 */
Error parseScript(std::string_view text, Script &out);

} // namespace reluva::phoenixvr
