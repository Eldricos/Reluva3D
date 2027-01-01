// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/formats/pack.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::tilepuzzle {

/**
 * The levels a player has beaten and how well, kept in `progress.txt` in the game's save folder; their place in its hub, in `hub.txt`; and
 * the lives they have left, in `lives.txt`.
 */
class Progress {
public:
    /** How well a level has been beaten. */
    struct Best {
        int ticks = -1;    // the fastest win; -1 if there's none
        int moves = -1;    // the win with the fewest; -1 if that's not known
        int treasures = 0; // the most found in a win
        std::string run;   // that win's recording (game/solution.h), the faster of two with as many moves
    };

    /** Reads what's there; a file that can't be read counts as no progress. */
    explicit Progress(const std::filesystem::path &folder);
    /** The best for a level's file. */
    Best best(const std::string &file) const;
    /**
     * Notes a win, and saves it if it's better than those before in some
     * way. If the best run doesn't beat the level any more, the level has
     * changed, and what was kept of it goes.
     */
    Error won(const std::string &file, const Level &level, const std::string &run);
    /** Forgets that these levels were beaten, by their files, and how well. */
    Error forget(const std::vector<std::string> &files);
    /** The lives left in a game that starts with so many. */
    ///@{
    int lives(int start) const { return _lives > 0 ? _lives : start; }
    Error setLives(int lives);
    ///@}
    /** The level whose door in the game's hub was gone in by last, by its file; empty if none was. */
    ///@{
    const std::string &lastDoor() const { return _lastDoor; }
    Error setLastDoor(const std::string &file);
    ///@}

private:
    Error save() const;

    std::filesystem::path _file;
    std::filesystem::path _hubFile;
    std::filesystem::path _livesFile;
    std::map<std::string, Best> _best;
    std::string _lastDoor;
    int _lives = 0; // 0: none have been lost or won yet
};

/** Ticks as minutes and seconds, "1:05", and counts, "12 moves" and "1 life". */
///@{
std::string timeText(int ticks);
std::string movesText(int moves);
std::string livesText(int lives);
///@}
/** Of a level's treasures, how many were found, "2 of 3 treasures"; no more than it has now. */
std::string treasuresText(int found, const Level &level);
/** How well a level has been beaten, "Best: 12 moves, 1:05". */
std::string bestText(const Progress::Best &best);

} // namespace reluva::tilepuzzle
