// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <filesystem>
#include <string>

namespace reluva::agi {

/** What the interpreter itself says to the player, whatever the game. Laid out as messages are. */
struct OwnTexts {
    std::string quit;        ///< Whether to end the game: Enter for yes, Esc for no.
    std::string chooseSave;  ///< Over the list of saved games: which to go on with.
    std::string replaceSave; ///< The same when there's no room for another: which to save over.
};

/** The words of the interpreter in a game's folder, if it's one that is known; Reluva's own otherwise. */
OwnTexts readOwnTexts(const std::filesystem::path &dir);

} // namespace reluva::agi
