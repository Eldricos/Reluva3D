// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Galaxy Angel's scripts (docs/engines/ikusa/games/galaxyangel/formats/scripts.md).

namespace reluva::ikusa::galaxyangel {

/** One thing a script says. Its text is given as UTF-8. */
struct Statement {
    enum class Kind : uint8_t {
        kBlock,    ///< IDS0101:{    `name` is the block's
        kBlockEnd, ///< }/
        kLabel,    ///< :L1010001    `name` is the label's
        kGoTo,     ///< >0101->L1010001    `script`, empty for this one, and the block or label, `name`
        kRun,      ///< <9999->IDS2000    the same, to come back from
        kReturn,   ///< /
        kSet,      ///< w001 = w002 + 1    `name` is the variable, `values` the rest: "=", "w002", "+", "1"
        kTest,     ///< a condition    `name` is what's tested, `values` the rest: "==", "1"
        kThen,     ///< ]{    what's done if the tests hold, to kEnd
        kEnd,      ///< }
        kText,     ///< a speaker's lines, `values`; `name` is the number after '@'
        kChoice,   ///< the answers to choose from, `values`
        kCommand,  ///< \Face(001,0,0,0)    `name` in lower case, without the '\', and its `values`
        kUnknown   ///< a line of none of these shapes, whole in `name`
    };
    Kind kind = Kind::kUnknown;
    int line = 0; ///< from 1
    std::string name;
    std::string script;
    std::vector<std::string> values;
};

/** A script read into statements; one of no known shape is given as kUnknown, not refused. */
std::vector<Statement> readScript(std::string_view shiftJis);

} // namespace reluva::ikusa::galaxyangel
