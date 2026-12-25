// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/game/game.h"

#include <cstdint>
#include <filesystem>
#include <utility>
#include <vector>

namespace reluva::familyfeud {

/**
 * The two files the game keeps from one time to the next: its champions and
 * the questions it has asked. The original writes them in its own folder;
 * Reluva leaves that alone, and starts from what's there the first time.
 */
class RecordFiles {
public:
    /** @param saveFolder Where they're written; if empty, they aren't. */
    RecordFiles(std::filesystem::path gameFolder, std::filesystem::path saveFolder)
        : _gameFolder(std::move(gameFolder)), _saveFolder(std::move(saveFolder)) {}

    /** What's kept so far; none of what's in neither folder. */
    Records load() const;
    /** Writes one of the two. That it couldn't is only logged, as the game can go on. */
    ///@{
    void saveAsked(const Records &records) const;
    void saveChampions(const Records &records) const;
    ///@}

private:
    void write(const char *name, const std::vector<uint8_t> &bytes) const;

    std::filesystem::path _gameFolder;
    std::filesystem::path _saveFolder;
};

} // namespace reluva::familyfeud
