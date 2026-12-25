// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/match.h"

#include <filesystem>
#include <string>

// What the original prints, as text files
// (docs/engines/cluemd/systems/playing.md).

namespace reluva::cluemd {

/** An empty sheet for notes by hand: the suspects, the weapons and the rooms, each with boxes to tick. */
std::string printedNotes(const GameText &text);
/** Everything said in a match, and who answered, in three columns; empty if nothing was. */
std::string printedGame(const GameText &text, const Match &match);

/**
 * Writes such a text in a folder of its own in `folder`: as `name`, or `name`
 * and a number if there's one with something else in it. The file's name from
 * `folder` on; empty if it couldn't be.
 */
std::string storePrinted(const std::filesystem::path &folder, const std::string &name, const std::string &text);

} // namespace reluva::cluemd
