// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/cluemd/formats/pictures.h"
#include "engines/cluemd/formats/program_data.h"

#include <array>
#include <filesystem>
#include <vector>

// The game's files, read from its folder. An error names the file.

namespace reluva::cluemd {

/** The four full screens. */
///@{
enum Screen { kTitleScreen, kAliveScreen, kDeadScreen, kBoardScreen, kScreens };
/** A screen's file, without its extension: "TITLE". */
const char *screenName(Screen screen);
///@}

/** One display's pictures. */
struct Pictures {
    std::array<Surface, kScreens> screens;
    std::vector<Surface> cards;   // kCards
    std::vector<Surface> figures; // kFigures
};

/** Reads TITLE, ALIVE, DEAD, BOARD, CARDS and SPRITES, as .EGA or .CGA. */
Error loadPictures(const std::filesystem::path &dir, Display display, Pictures &out);

/** Reads CHARSET, as readFont does. */
Error loadFont(const std::filesystem::path &dir, std::vector<Surface> &out);

/** Reads EGACLUE.EXE's text and board. */
Error loadProgramData(const std::filesystem::path &dir, GameText &text, Board &board);

} // namespace reluva::cluemd
