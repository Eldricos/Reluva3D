// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/wof/formats/champions.h"
#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game_data.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace reluva::wof {

/**
 * What goes on from one run to the next, in Reluva's folder for the game:
 * CLIST.DAT, the champions, and USED.DAT, the puzzles played. The original
 * writes both to the game's own folder.
 */
class Saves {
public:
    /** @param folder Need not exist yet. */
    explicit Saves(std::filesystem::path folder) : _folder(std::move(folder)) {}

    /**
     * Puts what has been saved in place of what the game's folder has.
     * @return An error that names the file, if one is damaged: starting without it would lose what it held.
     */
    Error load(GameData &data) const;

    /** Save them. If they can't be, it's said on the console and the game goes on. */
    ///@{
    void keep(const Puzzles &puzzles) const;
    void keep(std::span<const Champion> champions) const;
    ///@}

private:
    void write(const char *name, const std::vector<uint8_t> &bytes) const;

    std::filesystem::path _folder;
};

} // namespace reluva::wof
