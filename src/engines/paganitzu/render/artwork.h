// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/detection.h"
#include "engines/paganitzu/formats/font.h"
#include "engines/paganitzu/formats/messages.h"
#include "engines/paganitzu/formats/program.h"
#include "engines/paganitzu/formats/rooms.h"

#include <filesystem>
#include <vector>

namespace reluva::paganitzu {

/** What Part 1's play is drawn with, for an EGA screen. */
struct Artwork {
    Rooms rooms;
    std::vector<Surface> tiles;            ///< A room's.
    std::vector<Surface> digits;           ///< 0 to 9.
    std::vector<Surface> menuTiles;        ///< The menu's two pictures, answers, and "Game over".
    std::vector<Surface> inscriptionTiles; ///< The stone that inscriptions are on, column by column.
    Font font;
    Messages messages;
    ProgramTexts program; ///< Empty for a program Reluva doesn't know the texts' places in.

    /** Fails for a file that's missing or can't be read, naming it. */
    Error load(const Part &part, const std::filesystem::path &dir);
};

} // namespace reluva::paganitzu
