// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Plays a game from a script, with no window and its own clock, so that a
// script always gives the same: what engines' tests with the game's files
// run (tests/engines/simant/gamedata.cmake). An engine's `play` command
// calls playScript() with its id.

namespace reluva::tool {

/** What the command takes and does, for its Command. */
///@{
constexpr const char *kPlayArguments =
    "<game folder> <save folder> <script> [--frames <folder>] [<setting>=<value>...]";
constexpr const char *kPlayDescription =
    "play the game from a script (lines of a time in ms, then move or click <x> <y>, press, let, key, "
    "down or up <key>, pad <buttons held>, shot <name>, sound, quit)";
///@}

/**
 * The command, for the engine with this id: plays the game found in the
 * folder, and prints what the script asks for.
 * @return What reluva-tool ends with.
 */
int playScript(const char *engineId, int argc, char **argv);

} // namespace reluva::tool
