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

} // namespace reluva::awe::euts
