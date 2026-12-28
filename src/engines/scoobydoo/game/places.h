// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/scoobydoo/formats/scripts.h"
#include "engines/scoobydoo/game/scene_player.h"

#include <cstdint>
#include <optional>

namespace reluva::scoobydoo {

/**
 * The scene entry the game makes for `place`, as the stage's maker picks it
 * from `MummyApplication`'s references (0x4027c0, its table at 0x403d30):
 * for places with more than one, by `game`'s flags, items and variables.
 * @return The entry, or -1 for a place with no scene or scripts without one.
 */
int placeScene(const ScriptFile &scripts, uint32_t place, const ScenePlayer &game);

/** The place whose scene is entry `scene`, whichever of the place's scenes it is. */
std::optional<uint32_t> placeOf(const ScriptFile &scripts, size_t scene);

} // namespace reluva::scoobydoo
