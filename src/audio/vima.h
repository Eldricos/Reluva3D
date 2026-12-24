// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::audio {

/**
 * Decodes a block of LucasArts' VIMA sound (docs/common/audio/vima.md), an
 * IMA ADPCM whose codes are 4 to 7 bits long, as X-Wing Alliance's music
 * and movies have it.
 * @param frames How many samples each channel has: the block doesn't say.
 * @param out The samples are added to it, interleaved when stereo.
 * @return The block's channels, 1 or 2; 0, with nothing added, if it's cut
 *         short.
 */
int decodeVima(const uint8_t *data, size_t size, size_t frames, std::vector<int16_t> &out);

/** The channels a block has, by its first byte; 0 for an empty one. */
int vimaChannels(const uint8_t *data, size_t size);

} // namespace reluva::audio
