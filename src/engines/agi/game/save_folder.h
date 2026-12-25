// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/agi/formats/save.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>

namespace reluva::agi {

/** How many saved games there can be at once. */
constexpr int kSaveSlots = 12;

/** What the file for one of them is called. */
std::string saveFileName(const std::string &gameId, int number);

/**
 * Where a game's saved games are: files named as the original's, by what
 * the game calls itself: MGSG.1 to MGSG.12 for `MG`
 * (docs/engines/agi/games/mumg/systems/saving.md).
 */
class SaveFolder {
public:
    /** One of the places for a saved game. */
    struct Slot {
        int number = 0;          ///< From 1.
        bool taken = false;      ///< A game is saved there.
        std::string description; ///< Its name; empty for none.
        std::filesystem::file_time_type time;
    };

    /** @param dir Made when it's first written to; empty for nowhere, so that nothing can be saved. */
    void setPath(const std::filesystem::path &dir) { _dir = dir; }
    /** Whether there's somewhere to save. */
    bool usable() const { return !_dir.empty(); }

    /** Every slot, in order. One with another game's file counts as free, as in the original. */
    std::array<Slot, kSaveSlots> slots(const std::string &gameId) const;
    /** Reads a saved game. @return An error if it's damaged, or can't be read. */
    Error read(const std::string &gameId, int number, SavedGame &out) const;
    /** Writes one, in place of any there: whole, or not at all. @return An error if it can't be written. */
    Error write(int number, const SavedGame &game) const;

private:
    std::filesystem::path _dir;
};

/** Whether a folder has a file named as any of a game's saved games is. */
bool holdsSaves(const std::string &gameId, const std::filesystem::path &dir);

/**
 * Copies the saved games in one folder to another, if that has none: those
 * the original left with the game's own files.
 */
void copySavesOnce(const std::string &gameId, const std::filesystem::path &from, const std::filesystem::path &to);

} // namespace reluva::agi
