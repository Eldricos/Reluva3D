// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/ui/progress.h"
#include "engines/tilepuzzle/ui/screen.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace reluva::tilepuzzle {

/** A chapter as a player has it: how much of it is done, and whether it's open. */
struct ChapterStanding {
    std::string title;
    size_t first = 0; // its levels, up to the one before `end`
    size_t end = 0;
    int beaten = 0;
    int medals = 0;
    int treasures = 0;
    bool open = true;
    std::string missing; // of a shut one: what it needs, and what the player has
};

/**
 * How a player stands in each of a game's chapters, but for those without
 * levels. A game without chapters has one, and so has the part of a game
 * before its first: under the game's title.
 */
std::vector<ChapterStanding> standing(const Pack &pack, const Progress &progress);

/** The place in `chapters` of the one a level is in. */
size_t chapterOf(const std::vector<ChapterStanding> &chapters, size_t level);
/** The level that comes after one, passing over shut chapters; none after the last. */
std::optional<size_t> levelAfter(const std::vector<ChapterStanding> &chapters, size_t level);
/** The first level not beaten yet in an open chapter; the first of all if there's none. */
size_t levelToPlay(const std::vector<ChapterStanding> &chapters, const Pack &pack, const Progress &progress);

/** The link colours whose gates open chapters work in the hub, a bit for each: the first chapter's is red. */
uint8_t openedColors(const Pack &pack, const std::vector<ChapterStanding> &chapters);

/** Whether every level is beaten, which is when the game's ending is told. */
bool isFinished(const std::vector<ChapterStanding> &chapters);
/**
 * The level the lists show at first: the one played last or the one after it, else the one left
 * unfinished last, else the one to play.
 */
size_t levelToShow(const std::vector<ChapterStanding> &chapters, const Context &ctx);

} // namespace reluva::tilepuzzle
