// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/world/level.h"

namespace reluva::strata::edit {

/**
 * Pastes a wall's look onto another, part by part: its sides' textures
 * and offsets, as they fit the other's kind. A solid wall's texture goes
 * on an opening's upper and lower parts, an opening's upper (or lower)
 * on a solid wall; a part with no texture never takes one away, but for
 * an opening's grate, which can be none.
 * @param everything Its flags, special and tag too.
 */
void pasteWall(Wall &to, const Wall &from, bool everything);

/**
 * Pastes a sector's floor and ceiling textures onto another, but none for
 * one it has.
 * @param everything Its heights, light, light changes, damage, flags and tag too.
 */
void pasteSector(Sector &to, const Sector &from, bool everything);

} // namespace reluva::strata::edit
