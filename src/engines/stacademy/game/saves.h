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

/** Whether a file's bytes are a whole save (docs/engines/stacademy/formats/saves.md). */
bool isSave(const std::vector<uint8_t> &bytes);

/**
 * The saves in `saveDir`'s savegame folder that are named in its list and
 * whole, by slot. Nothing is written.
 */
std::vector<SavedMission> savedMissions(const std::filesystem::path &saveDir);

} // namespace reluva::stacademy
