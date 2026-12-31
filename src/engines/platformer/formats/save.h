// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/platformer/formats/words.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** How many saved games a game keeps, each in a slot of its own. */
constexpr int kSaveSlots = 6;
/** The largest saved game read: a big level's state can be long. */
constexpr size_t kMaxSaveBytes = 16u << 20;

/**
 * Where a game being played has got to: what a saved game holds
 * (docs/engines/platformer/formats/sav.md). A game saved during a level
 * goes on from where it was, by the level's state; without one (an older
 * save, or a level changed since), from the level's start, the rest as it
 * was when the level began.
 */
struct Progress {
    std::string name;    // the label the player gave it
    std::string episode; // the episode's id (Episode::id); empty: the game's first, or a game without episodes
    int skill = 1;       // a Skill
    int players = 1;     // 1, or 2 playing together
    int64_t score = 0;
    int64_t nextLife = 0; // the score that gives the next life; 0: none
    int lives = 3;
    int ammo = 5;
    int drops = 0;
    int goals = 0;                      // goal items collected
    int abilities = 0;                  // the Ability bits found in levels; those game.ini's start with are had besides
    int healthUps = 0;                  // the more health Health Ups have given
    std::map<std::string, int> weapons; // the game's weapons had, by name, and each one's shots
    std::array<std::string, 2> weapon;  // each player's in hand, by name; empty: the blaster
    std::map<std::string, int> items;   // the game's items carried, by name, and how many of each
    std::array<std::string, 2> item;    // each player's chosen to use, by name; empty: none
    std::string map;                    // the map walked; empty in a game without one
    int mapX = 0;                       // the player's feet on it, in pixels
    int mapY = 0;
    std::string level;           // the level being played; empty on the map
    std::string place;           // the name of the level or map it was saved in, to list it by; empty unknown
    std::set<std::string> done;  // the levels finished
    std::set<std::string> taken; // goal items collected, as "<level>#<x>,<y>", by the goal's tile
    bool assisted = false;       // a life kept by Lives Never Run Out, so no high score
    bool cheated = false;        // a cheat or a debug key used, so no high score and no best time
    int64_t saved = 0;           // Unix seconds (UTC); 0 unknown
    // The level as it was saved, and as at its last checkpoint touched: World::saveState's lines; empty for none.
    std::vector<std::string> levelState;
    std::vector<std::string> checkpointState;
    // The map as it was saved on, for one whose wanderers have walked on: World::saveState's lines; empty for none.
    std::vector<std::string> mapState;

    /** Equal when every field is. */
    bool operator==(const Progress &) const = default;
};

/** Reads a saved game. @return An error naming the line at fault. */
Error parseProgress(std::string_view text, Progress &out);

/** A saved game as parseProgress reads it back. */
std::string writeProgress(const Progress &progress);

/** A difficulty's name, as the launcher shows it: "Easy", "Normal" or "Hard". */
const char *skillName(int skill);
/** The same, as the game shows it, in its words. */
std::string skillWord(int skill, const Words &words);

/**
 * Where a saved game was saved, at what difficulty, and its score, as its
 * slot and the launcher list it: "Bramble Meadow, Normal, score 1200". The
 * place is its level's or map's file for a save that doesn't name it; a
 * two-player game says so after the difficulty: "..., Normal, 2 players, score 900".
 * @param characters The most it may take, its place shortened to fit and
 *     ended with "..."; 0 for no limit.
 * @param words What it says it in.
 * @param episode The name of the episode it's in, said first: "Lost Hills, Bramble Meadow, ..."; empty for none.
 */
std::string progressSummary(const Progress &progress, size_t characters = 0, const Words &words = Words::english(),
                            const std::string &episode = {});

/** A slot's file in a game's folder of saves; slots count from 1. */
std::filesystem::path saveFile(const std::filesystem::path &savePath, int slot);

/**
 * A file of the save folder kept for each episode, by its name without
 * ".txt": `scores.txt` for a game without episodes (an empty id), else
 * `scores-<id>.txt`.
 */
std::filesystem::path episodeFile(const std::filesystem::path &savePath, const std::string &name,
                                  const std::string &episode);

/** The save folder's file of the episodes finished, that `needs` asks for. */
constexpr const char *kFinishedFile = "episodes.txt";

/** The episodes finished, by their ids, in an episodes.txt; what can't be read is left out. */
std::set<std::string> parseFinished(std::string_view text);
/** The episodes finished as parseFinished reads them back. */
std::string writeFinished(const std::set<std::string> &episodes);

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
