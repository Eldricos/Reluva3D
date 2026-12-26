// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/game/check.h"

#include <cstddef>
#include <string>
#include <vector>

namespace reluva::tilepuzzle {

/** A line of the editor's list of the whole game: the game itself, its hub, a chapter's heading, a level or the ending. */
struct GameRow {
    /** What the line is of. */
    enum class Kind { kGame, kHub, kChapter, kLevel, kEnding };
    Kind kind = Kind::kGame;
    size_t index = 0; // of the chapter or the level
    /** Equal when both are of the same. */
    bool operator==(const GameRow &) const = default;
};

/** The game's rows, in the order they're played: the hub before them and the ending last, whether it has one or not. */
std::vector<GameRow> gameRows(const Pack &pack);

/** Changes to the list. Those that add return the new row. */
///@{
/** Puts a level after a row, in the same chapter; with the game's row, the hub's or the ending's, at the end. */
GameRow addLevel(Pack &pack, GameRow after, Pack::Entry level);
/**
 * Makes a chapter that starts with the row's level and has the rest of the
 * chapter that was in; with a chapter's row, an empty one after it; with
 * the ending's, an empty one at the end; with the game's or the hub's, one
 * of the levels that weren't in any.
 */
GameRow addChapter(Pack &pack, GameRow here, const std::string &title);
/**
 * Moves a level past the one beside it, or over a heading into the next
 * chapter; or a chapter with all its levels past the one beside it. `row`
 * goes along. False if there's nowhere to go: no chapter goes before levels
 * that aren't in one.
 */
bool moveRow(Pack &pack, GameRow &row, bool up);
/** Takes a level off the list, with its stories; or the hub or the ending; or a heading: its levels are the one's before it. */
void removeRow(Pack &pack, GameRow row);
///@}
/**
 * A hub to start from: a room for each chapter one below the other, with a
 * door for each of its levels, behind a gate of the chapter's colour if it
 * needs something and there's a colour for it. If they don't all fit, the
 * last ones are left out.
 */
Level startingHub(const Pack &pack);

/** Something wrong with a game, and the row it's about. */
struct GameProblem {
    GameRow row;
    std::string text;
};
/**
 * What's wrong with the list: files that aren't there, stories that can't be
 * read, chapters without levels or that can't be opened, what checkHub finds. The levels are looked at by checkLevel, and
 * whether the files can be played only `reluva-tool tilepuzzle check` finds out.
 */
std::vector<GameProblem> checkGame(const Pack &pack);
/** What checkHub finds in the game's hub. */
std::vector<Problem> hubProblems(const Pack &pack);
/** Of those, the chapters without levels, that can't be opened, or that are open whatever they need. */
std::vector<GameProblem> checkChapters(const Pack &pack);

/**
 * Whether the files of a level's row, the hub's or the ending's have all of it, stories
 * and all: taking it off the list loses nothing then.
 * @param saved The game as its files have it.
 */
bool isSaved(const Pack &saved, const Pack &pack, GameRow row);

} // namespace reluva::tilepuzzle
