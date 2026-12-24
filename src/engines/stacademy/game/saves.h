// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::stacademy {

/** A game the player saved, which the game's Load page would list. */
struct SavedMission {
    int slot = 0;
    std::string name; ///< As the player typed it.
    std::filesystem::path file;
};

/** A variable of the game's scripts, as a save keeps it (docs/engines/stacademy/formats/saves.md). */
struct SavedVariable {
    enum class Kind { kInteger, kFloat, kText };

    uint32_t place = 0; ///< In the program's table.
    uint16_t type = 0;  ///< As in the file.
    uint32_t bits = 0;  ///< The value, unless it's a text: a float's as they are in memory.
    std::string text;
    std::string name;
    std::string script; ///< The one it belongs to.

    Kind kind() const;
    /** The value, written out. */
    std::string value() const;
    /** Makes it the value `written`, of the kind it has. @return False, changing nothing, if it isn't one. */
    bool setValue(const std::string &written);
};

/** Reads a save's variables. @return False if the bytes aren't a whole save. */
bool readSave(const std::vector<uint8_t> &bytes, std::vector<SavedVariable> &variables);
/** A save's bytes, as readSave() reads them. */
std::vector<uint8_t> writeSave(const std::vector<SavedVariable> &variables);

/** Whether a file's bytes are a whole save. */
bool isSave(const std::vector<uint8_t> &bytes);

/**
 * The saves in `saveDir`'s savegame folder that are named in its list and
 * whole, by slot. Nothing is written.
 */
std::vector<SavedMission> savedMissions(const std::filesystem::path &saveDir);

} // namespace reluva::stacademy
