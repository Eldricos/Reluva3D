// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/formats/pack.h"

#include <filesystem>
#include <map>
#include <string>

namespace reluva::tilepuzzle {

/** The levels a player has beaten and their best times, kept in `progress.txt` in the game's save folder. */
class Progress {
public:
    /** Reads what's there; a file that can't be read counts as no progress. */
    explicit Progress(const std::filesystem::path &folder);
    /** The best time for a level's file, in ticks; -1 if it hasn't been beaten. */
    int best(const std::string &file) const;
    /** Notes a win, and saves it if it's the first or the fastest. */
    Error won(const std::string &file, int ticks);
    /** The first level not beaten yet; the first of all once every one is. */
    size_t next(const Pack &pack) const;

private:
    std::filesystem::path _file;
    std::map<std::string, int> _best;
};

/** Ticks as minutes and seconds, "1:05". */
std::string timeText(int ticks);

} // namespace reluva::tilepuzzle
