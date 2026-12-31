// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>

// The animations a script's ANIMATION_ number plays
// (docs/engines/odyssey/games/kotor/systems/animations.md).

namespace reluva::odyssey {

/** What a creature plays for one of the scripts' ANIMATION_ numbers. */
struct ScriptAnimation {
    int number;
    int program;          ///< The program's own number, from 10000 up, as conversations name it; -1 for none
    const char *humanoid; ///< animations.2da's name, for a humanoid's model
    const char *creature; ///< the name for any other model; nullptr for none
};

/**
 * The creature's animation the program numbers `program`, as a
 * conversation's line names it (formats/dlg.md); nullptr for one no
 * script's number reaches.
 */
const ScriptAnimation *programAnimation(int program);

/**
 * The name the program gives a cut-scene's animation number, 1000 to
 * 1727, as a line's CameraAnimation and its stunts' animations name them:
 * "cut001" up, "cut001w" from 1200, "cut001l" from 1400 and "cut001wl"
 * from 1600, 128 of each (0x620ea0); "" for any other.
 */
std::string cutAnimation(int number);

/** The creature's animation for `number`; nullptr for one that isn't a creature's. */
const ScriptAnimation *scriptAnimation(int number);

/** Whether `number` loops: the ANIMATION_LOOPING_ ones, below 100. */
bool loopingAnimation(int number);

/** A placeable's animation for `number`, 200 to 213, such as "open"; nullptr for any other. */
const char *placeableAnimation(int number);

} // namespace reluva::odyssey
