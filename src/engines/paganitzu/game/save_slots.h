// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/game/part_state.h"

#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace reluva::paganitzu {

/**
 * The five places a part's menu offers for a saved game, numbered from 1.
 * Reluva writes into a folder of its own; what the original left beside
 * its files is read where that folder has none in the same place.
 */
class SaveSlots {
public:
    static constexpr int kCount = 5;

    SaveSlots(int part, std::filesystem::path saves, std::filesystem::path game)
        : _part(part), _saves(std::move(saves)), _game(std::move(game)) {}

    /** "P1_GAME1.SAV". */
    std::string fileName(int slot) const;
    /** The file in that place, if there is one. */
    std::optional<std::filesystem::path> find(int slot) const;
    Error load(int slot, PartState &out) const;
    Error save(int slot, const PartState &state) const;

private:
    int _part;
    std::filesystem::path _saves;
    std::filesystem::path _game;
};

} // namespace reluva::paganitzu
