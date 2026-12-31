// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/formats/script.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The compiler: a TorqueScript text to the code that the program's own
// compiler makes of it, which was found by giving that one scripts of ours
// (docs/engines/tgb/games/majestymanor/systems/scripts.md, The compiler).

namespace reluva::tgb {

struct CompiledText {
    /** Something odd in a script that compiles all the same. */
    struct Message {
        uint32_t line;
        std::string text;
    };

    CompiledScript script;
    std::vector<Message> messages; ///< In the program's order.
    uint32_t errorLine = 0;        ///< Where it isn't TorqueScript, and there's then no script; 0 for nowhere.
};

CompiledText compileScript(std::string_view text);

} // namespace reluva::tgb
