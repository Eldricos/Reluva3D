// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/formats/level.h"

#include <filesystem>
#include <string>
#include <vector>

/** Pieces of levels, to be put into others: turned, mirrored, and kept in the game's folder (`pieces/<name>.txt`). */
namespace reluva::tilepuzzle {

/** How a piece is put down. */
struct Placing {
    int quarters = 0;      // turned clockwise, 0 to 3, after it's mirrored
    bool mirrored = false; // left to right
    int colorsOn = 0;      // each link colour becomes the one so many further on

    /** Changes it as it's seen: a turn clockwise; and left to right, however it's turned. */
    ///@{
    void turn() { quarters = (quarters + 1) & 3; }
    void mirror();
    ///@}
};

/**
 * The piece as it's put down. What has a direction goes with it: rollers,
 * one-way doors and creatures; but a snake, which looks left or right, only
 * turns round with half a turn. A mirrored spider is a scorpion and the
 * other way round, for their walls are on the other side then.
 */
Level arranged(const Level &piece, const Placing &placing);
/** The link colour of the first cell that has one, line by line; -1 if none has. */
int firstLinkColor(const Level &piece);

/** What's wrong with a name for a piece, which its file has too; empty if nothing is. */
std::string pieceNameProblem(const std::string &name);
/** The names of the pieces in a game's folder, in order. */
std::vector<std::string> pieceNames(const std::filesystem::path &folder);
/** Whether there's one of that name, or that differs from it only in case. */
bool hasPiece(const std::filesystem::path &folder, const std::string &name);
/** Reads, writes and deletes a piece. */
///@{
Error loadPiece(const std::filesystem::path &folder, const std::string &name, Level &out);
Error savePiece(const std::filesystem::path &folder, const std::string &name, const Level &piece);
Error deletePiece(const std::filesystem::path &folder, const std::string &name);
///@}

} // namespace reluva::tilepuzzle
