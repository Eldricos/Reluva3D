// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// config.cfg and myconfig.cfg: settings by name, as the program's LConfig
// reads them. See docs/engines/stlegacy/formats/config-cfg.md.

#include "common/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::stlegacy {

/** One line that does something. */
struct ConfigStatement {
    enum class Kind {
        kSet,      // name = value
        kAdd,      // name += value
        kMultiply, // name *= value
        kHandler,  // PREFIX: the lines after it are that handler's, until the next
        kInclude,  // INCLUDE file
    };
    Kind kind = Kind::kSet;
    /** The setting's, the handler's or the file's name. */
    std::string name;
    /** The value's text: a number, or a string's without its quotes. */
    std::string value;
    /** Whether `value` is a number, and which. */
    ///@{
    bool number = false;
    bool integer = false;
    ///@}
    /** The handler whose lines these are; empty for the settings'. */
    std::string handler;
    int line = 0;
};

/** A whole file. */
struct ConfigFile {
    std::vector<ConfigStatement> statements;
    /** The lines, by number from 1, that are none of those and aren't blank or a comment. */
    std::vector<int> unread;

    /**
     * The last `=` of a setting outside any handler's lines, its name in
     * any case as the program's lookup has it (0x652a60); null when none
     * sets it.
     */
    const ConfigStatement *find(std::string_view name) const;
};

/**
 * Reads a file. A line is `name = value` (or `+=`, `*=`), `PREFIX:` or
 * `INCLUDE file`; `//` starts a comment, and what follows a value on its
 * line (a `;`) is passed over. Names keep their case.
 */
ConfigFile parseConfig(std::string_view data);

} // namespace reluva::stlegacy
