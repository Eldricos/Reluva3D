// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/world/unit_register.h"

#include <cstdint>
#include <vector>

namespace reluva::gamepp {

/**
 * How clear each cell of the land is to the player, by rows from the least z: 255 for what's
 * seen now, 127 for what has been and 0 for the rest (0x6acbe0).
 */
std::vector<uint8_t> clearOf(UnitRegister &units);

/** The light on the land's corners by what's known there; an empty one before a mission's units are. */
Scene::Shade shadeOf(UnitRegister &units);

} // namespace reluva::gamepp
