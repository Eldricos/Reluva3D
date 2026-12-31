// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reluva::starcraft {

/**
 * The game's scripts, in `scripts\`: the pictures' animations
 * (docs/engines/starcraft/formats/iscript.md) and the computer players'
 * (docs/engines/starcraft/formats/aiscript.md). Commands of a byte, each
 * with its operands, found by following the scripts from where they start.
 */
struct ScriptFile {
    enum class Kind {
        kAnimations, ///< iscript.bin
        kComputer,   ///< aiscript.bin
        kBroodWar,   ///< bwscript.bin: a computer's too, in a shorter list
    };

    struct Script {
        std::string name; ///< Its number, or a computer's four letters.
        /**
         * Where it starts: one place for a computer's; for a picture's, one
         * for each animation. 0 for an animation it hasn't, and for a
         * script that is in bwscript.bin instead.
         */
        std::vector<uint16_t> starts;
        uint32_t title = 0; ///< In aiscript.bin, its name's number in `stat_txt.tbl`; 0 for none.
        uint32_t flags = 0; ///< In aiscript.bin.
    };

    struct Command {
        uint8_t code = 0;
        std::vector<uint32_t> operands;
    };

    Kind kind = Kind::kAnimations;
    std::vector<Script> scripts;
    std::map<uint16_t, Command> commands; ///< By where they are in the file.

    /** Reads it; fails when a script leads out of the file, into another command, or to an unknown one. */
    Error open(std::span<const uint8_t> data, Kind as);

    /** A command as a line of text: its name and its operands. */
    std::string describe(const Command &command) const;
};

/** Which kind of script a file of the archives is, by its name; none for other files. */
std::optional<ScriptFile::Kind> scriptKind(const std::string &name);

/** What each animation of a picture is for, by its number; "?" for one that isn't known. */
std::string animationName(size_t animation);

} // namespace reluva::starcraft
