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

/** Reads the data of EGACLUE.EXE or CGACLUE.EXE, as readProgramData does. */
Error loadProgramData(const std::filesystem::path &dir, Display display, ProgramData &out);

/** What the game is played with. */
struct GameData {
    Display display = Display::kEga;
    Pictures pictures;
    std::vector<Surface> font;
    ProgramData program;
};

/** Reads it all for one display; fails too if the program's text isn't as the game's. */
Error loadGame(const std::filesystem::path &dir, Display display, GameData &out);

/**
 * Text of GameText::messages the game asks for by itself, by its place
 * there: whole, unless something is said of it.
 */
enum class Message : uint8_t {
    kNewGame = 1,
    kReallyQuit = 2,
    kAccuse = 3,
    kExit = 4,
    kOkCancel = 5,
    kStart = 7,
    kSaveGame = 11,
    kLoadGame = 13,
    kTooFewPlayers = 14,
    kStopBehind = 15,    ///< Follows a player's name; another's comes after it.
    kStopBehindEnd = 16, ///< Follows that.
    kStartsGame = 17,    ///< Follows a player's name.
    kYourTurn = 18,      ///< Follows a player's name.
    kWrong = 19,
    kReplyByHand = 21,     ///< Follows a player's name.
    kNobody = 22,          ///< Comes before kPassedCard.
    kPassedCard = 23,      ///< So do the names of those who did, in lines of their own.
    kSnoops = 24,          ///< Comes between two players' names.
    kSuggests = 25,        ///< Follows a player's name; then come the suspect's,
    kInThe = 26,           ///< and the room's after this,
    kWithThe = 27,         ///< and the weapon's after this.
    kAccuses = 28,         ///< As kSuggests.
    kPrintedSuspects = 29, ///< The first line of the notes on paper; then come two more of them.
    kPrintedWeapons = 30,
    kPrintedRooms = 31,
    kSuggestor = 33, ///< Over the columns of a game on paper, as the next two.
    kSuggested = 34,
    kPassedCards = 35,
    kAccused = 36,         ///< On paper, instead of what's suggested.
    kCongratulations = 37, ///< Comes before a player's name.
    kSolved = 38,          ///< Follows it.
    kPrintGame = 39,
    kSaid = 40, ///< Follows a player's name; then comes what they said.
};
constexpr size_t kMessages = 45;
/** The message; loadGame has made sure there is one. */
const std::string &message(const GameText &text, Message which);

} // namespace reluva::cluemd
