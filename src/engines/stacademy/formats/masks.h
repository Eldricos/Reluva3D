// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::stacademy {

/**
 * The masks (`.MRA`) of a film of someone on the bridge: for each frame,
 * how much of the film covers what's behind it
 * (docs/engines/stacademy/formats/mra.md).
 */
struct FilmMask {
    int w = 0;
    int h = 0;
    std::vector<std::vector<uint8_t>> frames; ///< Row by row, 0 (behind) to 255 (the film).
};

/** Reads a film's masks. */
Error readMask(const uint8_t *data, size_t size, FilmMask &out);

} // namespace reluva::stacademy
