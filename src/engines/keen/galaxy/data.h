// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// All that episode 4 or 5 has in its files, read at once.

#include "common/types.h"
#include "engines/keen/galaxy/audio.h"
#include "engines/keen/galaxy/graphics.h"
#include "engines/keen/galaxy/maps.h"
#include "engines/keen/galaxy/program.h"

#include <filesystem>
#include <vector>

namespace reluva::keen::galaxy {

/** An episode's data. */
struct Data {
    int episode = 0;
    Program program;
    Graphics graphics;
    std::vector<Map> maps;
    Audio audio;
};

/** Reads every file of the episode in a folder. An error names the file that's at fault. */
Error load(const std::filesystem::path &dir, int episode, Data &out);

} // namespace reluva::keen::galaxy
