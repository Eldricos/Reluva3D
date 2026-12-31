// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"

#include <cstddef>
#include <cstdint>

namespace reluva::audio {

/**
 * One stream of Ogg Vorbis whose floors are of type 0, as Xiph's encoder
 * made them until 2001: stb_vorbis reads only type 1. decodeVorbis
 * (compressed.h) calls it for these; see docs/common/audio/vorbis.md.
 * @param maxSamples How many to stop after, all channels counted.
 * @return False if it isn't such a stream; a damaged one is decoded as far
 *         as it can be read.
 */
bool decodeVorbisFloor0(const uint8_t *data, size_t size, size_t maxSamples, Sound &out);

} // namespace reluva::audio
