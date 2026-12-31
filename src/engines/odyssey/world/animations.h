// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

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

/** The creature's animation for `number`; nullptr for one that isn't a creature's. */
const ScriptAnimation *scriptAnimation(int number);

/** Whether `number` loops: the ANIMATION_LOOPING_ ones, below 100. */
bool loopingAnimation(int number);

/** A placeable's animation for `number`, 200 to 213, such as "open"; nullptr for any other. */
const char *placeableAnimation(int number);

} // namespace reluva::odyssey
