// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/game_files.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::jedi {

/** Reads one of the game's files with its format's parser; what fails says which file it was. */
template<typename Parse, typename Out>
Error readFile(const GameFiles &files, const std::string &name, Parse parse, Out &out) {
    std::vector<uint8_t> data;
    Error err = files.read(name, data);
    if (!err)
        err = parse(data, out);
    return err ? Error::fail(name + ": " + err.message) : err;
}

} // namespace reluva::jedi
