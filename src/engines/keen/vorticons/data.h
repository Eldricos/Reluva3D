// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// All that one of episodes 1 to 3 has in its files, read at once.

#include "common/types.h"
#include "engines/keen/vorticons/graphics.h"
#include "engines/keen/vorticons/level.h"
#include "engines/keen/vorticons/program.h"
#include "engines/keen/vorticons/sounds.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::keen::vorticons {

/** An episode's data. */
struct Data {
    /** A level, by its file's name without the ending. */
    struct NamedLevel {
        std::string name;
        Level level;
    };
    /** A text, likewise. */
    struct Text {
        std::string name;
        std::vector<uint8_t> bytes; ///< With its end's mark.
    };
    int episode = 0;
    Program program;
    Graphics graphics;
    std::vector<NamedLevel> levels;
    std::vector<NamedPicture> screens;
    std::vector<SoundEffect> sounds;
    std::vector<Text> texts;
};

/** Reads every file of the episode in a folder. An error names the file that's at fault. */
Error load(const std::filesystem::path &dir, int episode, Data &out);

} // namespace reluva::keen::vorticons
