// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/terraglyph/formats/art.h"
#include "engines/terraglyph/formats/objects.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::terraglyph {

/**
 * Where the program puts an object a room places, which decides what it's
 * drawn over (docs/engines/terraglyph/formats/art.md, Drawing a room).
 */
struct DrawSlot {
    bool inBackground = false; // a child of the background, else of the room
    int32_t key = 0;           // higher in front, among the same parent's
};

/** The background's own key. */
constexpr int32_t kBackgroundKey = -110000;

/** Stands for the background in drawOrder's list. */
constexpr size_t kBackgroundPicture = SIZE_MAX;

/**
 * Where an object goes as the room is loaded: by the room's own code where
 * Reluva knows it does, else by the object's kind in `object.ini`.
 */
DrawSlot drawSlot(const std::string &room, const ArtPlacement &placed, const ObjectIni &objects);

/**
 * The order to paint a room in, back to front: indices into `placements`,
 * and kBackgroundPicture where the background goes.
 */
std::vector<size_t> drawOrder(const std::string &room, const std::vector<ArtPlacement> &placements,
                              const ObjectIni &objects);

} // namespace reluva::terraglyph
