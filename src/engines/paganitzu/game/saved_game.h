// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/game/state.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reluva::paganitzu {

/**
 * Part 1's game as the original saves it, every variable known
 * (docs/engines/paganitzu/formats/saves.md): each loads the other's.
 */
///@{
std::vector<uint8_t> writeState(const State &state);
/** Fails unless the file is a saved game of Part 1 with Al in its room; `out` is then as it was. */
Error readState(std::span<const uint8_t> file, State &out);
///@}

/**
 * The five places the menu offers for a saved game, numbered from 1.
 * Reluva writes into a folder of its own; what the original left beside
 * its files is read where that folder has none in the same place.
 */
class SaveSlots {
public:
    static constexpr int kCount = 5;

    SaveSlots(std::filesystem::path saves, std::filesystem::path game)
        : _saves(std::move(saves)), _game(std::move(game)) {}

    /** "P1_GAME1.SAV". */
    static std::string fileName(int slot);
    /** The file in that place, if there is one. */
    std::optional<std::filesystem::path> find(int slot) const;
    Error load(int slot, State &out) const;
    Error save(int slot, const State &state) const;

private:
    std::filesystem::path _saves;
    std::filesystem::path _game;
};

} // namespace reluva::paganitzu
