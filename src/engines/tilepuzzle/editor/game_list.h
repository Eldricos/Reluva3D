// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "engines/tilepuzzle/formats/pack.h"

#include <cstddef>
#include <string>
#include <vector>

namespace reluva::tilepuzzle {

/** A line of the editor's list of the whole game: the game itself, a chapter's heading or a level. */
struct GameRow {
    /** What the line is of. */
    enum class Kind { kGame, kChapter, kLevel };
    Kind kind = Kind::kGame;
    size_t index = 0; // of the chapter or the level
    /** Equal when both are of the same. */
    bool operator==(const GameRow &) const = default;
};

/** The game's rows, in the order of its file. */
std::vector<GameRow> gameRows(const Pack &pack);

/** Changes to the list. Those that add return the new row. */
///@{
/** Puts a level after a row, in the same chapter; with the game's row, at the end. */
GameRow addLevel(Pack &pack, GameRow after, Pack::Entry level);
/**
 * Makes a chapter that starts with the row's level and has the rest of the
 * chapter that was in; with a chapter's row, an empty one after it; with
 * the game's, one of the levels that weren't in any.
 */
GameRow addChapter(Pack &pack, GameRow here, const std::string &title);
/**
 * Moves a level past the one beside it, or over a heading into the next
 * chapter; or a chapter with all its levels past the one beside it. `row`
 * goes along. False if there's nowhere to go: no chapter goes before levels
 * that aren't in one.
 */
bool moveRow(Pack &pack, GameRow &row, bool up);
/** Takes a level off the list, or a heading: its levels are then the chapter's before it. */
void removeRow(Pack &pack, GameRow row);
///@}

/** Something wrong with a game, and the row it's about. */
struct GameProblem {
    GameRow row;
    std::string text;
};
/**
 * What's wrong with the list: files that aren't there, chapters without
 * levels or that can't be opened. The levels are looked at by checkLevel, and
 * whether the files can be played only `reluva-tool tilepuzzle check` finds out.
 */
std::vector<GameProblem> checkGame(const Pack &pack);
/** Of those, the chapters without levels, that can't be opened, or that are open whatever they need. */
std::vector<GameProblem> checkChapters(const Pack &pack);

/**
 * Whether the file of a level's row has all of it: taking it off the list
 * loses nothing then.
 * @param saved The game as its files have it.
 */
bool isSaved(const Pack &saved, const Pack &pack, GameRow row);

} // namespace reluva::tilepuzzle
