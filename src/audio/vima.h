// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::audio {

/**
 * Decodes a block of VIMA, LucasArts' ADPCM with codes of 4 to 7 bits
 * (docs/common/audio/vima.md).
 * @param frames How many samples it has for each channel, which it doesn't say.
 * @param out Added to: 16-bit samples, interleaved when stereo.
 * @param channels Set to 1 or 2, by the block.
 */
Error decodeVima(std::span<const uint8_t> data, size_t frames, std::vector<int16_t> &out, int &channels);

} // namespace reluva::audio
