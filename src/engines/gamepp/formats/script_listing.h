// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/script.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::gamepp {

/** What a line of a script calls (a command), or a part of an expression (an operator). */
struct ScriptFunction {
    std::string name;     ///< Empty if the program gives it none.
    uint32_t address = 0; ///< In the program; 0 if only named.
};

/** One of the script language's libraries (docs/engines/gamepp/systems/scripts.md). */
struct ScriptLibrary {
    std::string name; ///< Empty if the program gives it none.
    std::map<uint32_t, std::string> groups;
    std::map<uint32_t, ScriptFunction> commands; ///< By group << 16 | number, as in a line.
    std::map<uint32_t, ScriptFunction> operators;
};

/** What a listing calls things by. Whatever isn't there is listed by its number. */
struct ScriptWords {
    std::map<uint32_t, ScriptLibrary> libraries; ///< By their ids.
    /** The project's enumerations (enumset.pro): their names, and their options'. */
    struct Enumeration {
        std::string name;
        std::map<int32_t, std::string> options;
    };
    std::map<uint32_t, Enumeration> enumerations; ///< By their ids.
};

/**
 * A script as text for people to read, a line of it each: what it
 * declares, then its code. A line that's switched off starts with "-".
 */
std::vector<std::string> listScript(const Script &script, const ScriptWords &words);

/** How much of the scripts' code a listing could read. */
struct ScriptReading {
    uint64_t lines = 0;
    uint64_t withUnknownWords = 0; ///< Lines with a word that's neither an operand, an operator nor a small number.
};
ScriptReading readingOf(const Script &script, const ScriptWords &words);

/** A command or an operator, by its library and number. */
struct ScriptUse {
    bool isOperator = false;
    uint32_t library = 0;
    uint32_t number = 0;

    auto operator<=>(const ScriptUse &) const = default;
};
/** Adds how many lines call each command, and how often each operator is used; not in lines switched off. */
void countUses(const Script &script, const ScriptWords &words, std::map<ScriptUse, uint64_t> &out);

} // namespace reluva::gamepp
