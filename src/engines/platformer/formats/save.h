// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** How many saved games a game keeps, each in a slot of its own. */
constexpr int kSaveSlots = 6;

/**
 * Where a game being played has got to: what a saved game holds
 * (docs/engines/platformer/formats/sav.md). A game saved during a level
 * goes on from that level's start, as it was when the level began.
 */
struct Progress {
    std::string name; // the label the player gave it
    int skill = 1;    // a Skill
    int64_t score = 0;
    int64_t nextLife = 0; // the score that gives the next life; 0: none
    int lives = 3;
    int ammo = 5;
    int drops = 0;
    int goals = 0;   // goal items collected
    std::string map; // the map walked; empty in a game without one
    int mapX = 0;    // the player's feet on it, in pixels
    int mapY = 0;
    std::string level;           // the level being played; empty on the map
    std::set<std::string> done;  // the levels finished
    std::set<std::string> taken; // goal items collected, as "<level>#<object>", the object's number in the level
    int64_t saved = 0;           // Unix seconds (UTC); 0 unknown

    /** Equal when every field is. */
    bool operator==(const Progress &) const = default;
};

/** Reads a saved game. @return An error naming the line at fault. */
Error parseProgress(std::string_view text, Progress &out);

/** A saved game as parseProgress reads it back. */
std::string writeProgress(const Progress &progress);

/** A slot's file in a game's folder of saves; slots count from 1. */
std::filesystem::path saveFile(const std::filesystem::path &savePath, int slot);

/** One of the best scores, for the table of them. */
struct HighScore {
    std::string name;
    int64_t score = 0;
    int goals = 0;

    /** Equal when every field is. */
    bool operator==(const HighScore &) const = default;
};

/** How many scores the table keeps. */
constexpr int kHighScores = 8;

/** The table of best scores, best first; what can't be read is left out. */
std::vector<HighScore> parseHighScores(std::string_view text);

/** The table as parseHighScores reads it back. */
std::string writeHighScores(const std::vector<HighScore> &scores);

/**
 * Where a score would go in the table, from 0; -1 when it isn't good
 * enough to go in at all, as no score of nothing is.
 */
int highScorePlace(const std::vector<HighScore> &scores, int64_t score);

} // namespace reluva::platformer
