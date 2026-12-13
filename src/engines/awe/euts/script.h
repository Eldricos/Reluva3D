// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>
#include <vector>

// Evil Under the Sun's own script words, which Orient Express hasn't: the
// shared runner (game/script.cpp) asks these for words it doesn't know.
// See docs/engines/awe/games/euts/systems/dialogue.md.

namespace reluva::awe {
struct GameState;
} // namespace reluva::awe

namespace reluva::awe::euts {

/**
 * "`shuffle <conversation> <letter> <n>`" (euts.exe 0x409c40): one of the
 * conversation's n parts from that letter on, at random, run as `talk`;
 * one not heard yet if there's one. `then` gets the `talk`.
 * @return False if the verb isn't one of the game's own.
 */
bool verb(GameState &state, const std::vector<std::string> &words, std::string &then);

/**
 * "`eventsleft [<|>]<n>`" (euts.exe 0x408ba3): how many of the act's
 * Completion Conditions don't hold yet, against n; "notevalid"
 * (0x408cbd): whether an instruction in the notebook is shown and not
 * ticked; "fosvalid" (0x408c3f): whether the Finger of Suspicion has a
 * hint for this act.
 * @return False if the word isn't one of the game's own.
 */
bool condition(const GameState &state, const std::vector<std::string> &words, bool &holds);

/**
 * The drop-down bar's stopwatch (euts.exe 0x41ac30): in a place whose
 * walk to the island's summit Poirot times, the timing run once, else
 * a remark.
 * @param scene The scene shown, by its file name.
 * @return The commands to run; empty with no scene.
 */
std::string stopwatch(const GameState &state, const std::string &scene);

} // namespace reluva::awe::euts
