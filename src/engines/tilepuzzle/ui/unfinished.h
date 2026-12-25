// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/game/playthrough.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace reluva::tilepuzzle {

/**
 * The games left before their end, the last of each level, kept in
 * `unfinished.txt` in the game's save folder. They are kept as what was held
 * on each tick, so going back a move still works in one that's gone on with.
 */
class Unfinished {
public:
    /** A game left. */
    struct Game {
        int64_t left = 0;   // when, in Unix seconds
        uint64_t level = 0; // a hash of the level it was played on
        int moves = 0;
        std::string run; // its recording (game/solution.h)
    };

    /** Reads what's there; a file that can't be read counts as none. */
    explicit Unfinished(const std::filesystem::path &folder);
    /** The game left in a level, by its file; null if there's none, or what decides a game has changed in the level. */
    const Game *find(const std::string &file, const Level &level) const &;
    const Game *find(const std::string &file, const Level &level) const && = delete; // it would be gone with the list
    /** The file of the level left last; empty if there's none. */
    std::string last() const;
    /**
     * Keeps a game in the place of the one left before, and saves it.
     * Without a move made there's nothing to keep, and the one before stays.
     * @param now In Unix seconds.
     */
    Error keep(const std::string &file, const Level &level, const Playthrough &game, int64_t now);
    /** Forgets the game left in a level, if there's one. */
    Error drop(const std::string &file);

private:
    Error save() const;

    std::filesystem::path _file;
    std::map<std::string, Game> _games;
};

/** A game as it was left; none if its recording doesn't lead there, as after a change to the rules. */
std::optional<Playthrough> resumed(const Level &level, const Unfinished::Game &game);

} // namespace reluva::tilepuzzle
