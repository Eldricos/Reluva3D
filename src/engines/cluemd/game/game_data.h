// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/cluemd/formats/pictures.h"
#include "engines/cluemd/formats/program_data.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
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

/** Reads EGACLUE.EXE's data, as readProgramData does. */
Error loadProgramData(const std::filesystem::path &dir, ProgramData &out);

/** What the game is played with. */
struct GameData {
    Pictures pictures;
    std::vector<Surface> font;
    ProgramData program;
};

/** Reads it all for one display; fails too if the program's text isn't as the game's. */
Error loadGame(const std::filesystem::path &dir, Display display, GameData &out);

/** Text of GameText::messages the game asks for by itself, by its place there. */
enum class Message : uint8_t { kNewGame = 1, kReallyQuit = 2, kExit = 4, kStart = 7, kTooFewPlayers = 14 };
constexpr size_t kMessages = 45;
/** The message; loadGame has made sure there is one. */
const std::string &message(const GameText &text, Message which);

} // namespace reluva::cluemd
