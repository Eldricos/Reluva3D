// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::audio {

/**
 * Decodes a sound file of any format audio reads, chosen by its
 * contents: RIFF WAVE (wav.h), Creative VOC (voc.h), AIFF (aiff.h), Ogg
 * Vorbis or FLAC (compressed.h), else MP3 (mp3.h). Fails for one of more
 * than `mostFrames`.
 */
Error decodeSound(const std::vector<uint8_t> &data, Sound &out, size_t mostFrames = kAnyLength);

/** A short name for a Sound's source format: "PCM", "IMA ADPCM", "MP3", ... ("?" for one it doesn't know). */
const char *formatName(int format);

} // namespace reluva::audio
