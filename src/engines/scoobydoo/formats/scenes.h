// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/scripts.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::scoobydoo {

/** A picture a still of a scene draws, and where. */
struct ScenePiece {
    ResourceRef picture;
    int x = 0; // its top left corner on the 640 by 480 screen
    int y = 0;
    /** Its depth, as the scene's record gives it: the deeper, the further in front *(inferred)*. */
    uint16_t depth = 0;
    std::string from; // the entry that puts it there: a picture object, a clickable's animation, a character
};

/** A scene as it stands before anything moves: its background, and the pictures over it. */
struct SceneStill {
    ResourceRef background;
    std::vector<ScenePiece> pieces; // in the order they're drawn: by depth, then as the scene lists them
};

/** The part of a character's animation that has them standing still. */
constexpr uint16_t kStandingMark = 2;

/**
 * The layers an animation shows at the first frame of the part starting
 * at `mark` that shows anything: each layer's picture and point. A mark
 * of 0 is the animation's first frame. The points are as the animation
 * gives them, so a character's are from their own point.
 * @return An error if no frame has that mark.
 */
Error animationStill(const ScriptAnimation &animation, uint16_t mark, std::vector<ScenePiece> &out);

/**
 * Reads a scene still from the scripts: entry `index` is a
 * `CommonInteractionScene`, or a scene that names one first, as a
 * `GenericScene` and the camp's `GameCenterScene` do. Its background (kind 0), its
 * pictures that come and go (kind 10), what can be clicked at its first
 * part (kind 8), and the characters standing (kind 3) are drawn, all of
 * them, whether or not the game would show them at that moment
 * (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Drawing a scene).
 */
Error readSceneStill(const ScriptFile &scripts, size_t index, SceneStill &out);

} // namespace reluva::scoobydoo
