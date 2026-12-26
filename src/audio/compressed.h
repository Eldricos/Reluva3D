// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::audio {

/**
 * An Ogg Vorbis file, decoded with stb_vorbis (third_party/stb) to 16-bit
 * samples. A damaged one is decoded as far as it can be read; fails if it
 * isn't one, no sound in it can be, or it has more than `mostFrames`.
 */
Error decodeVorbis(const std::vector<uint8_t> &data, Sound &out, size_t mostFrames = kAnyLength);

/**
 * A FLAC file, decoded with dr_flac (third_party/dr_flac) to 16-bit
 * samples, deeper ones cut down. Fails if it isn't one, can't be decoded
 * or has more than `mostFrames`.
 */
Error decodeFlac(const std::vector<uint8_t> &data, Sound &out, size_t mostFrames = kAnyLength);

} // namespace reluva::audio
