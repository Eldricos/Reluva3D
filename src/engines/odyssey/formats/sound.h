// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::odyssey {

/** How a `.wav` of the game holds its sound (sounds.md). */
enum class SoundWrapping : uint8_t {
    kPlain,       // a WAV, as the archives' are
    kEmptyHeader, // a WAV header that claims no sound, then MP3: the voices and most music
    kMP3Before,   // three MPEG frames, then a whole WAV: streamsounds/, the rest of the music
};

/**
 * Where a `.wav`'s own sound starts, past the wrapping the stream folders
 * add, and which wrapping it is. Reluva skips the wrapping, where how the
 * program reads it isn't traced (sounds.md, Open questions).
 */
SoundWrapping soundWrapping(const std::vector<uint8_t> &bytes, size_t &start);

/**
 * A `.wav` of the game decoded: the WAV or MP3 past its wrapping, by the
 * shared decoders.
 * @return An error naming what doesn't decode; `out` is then empty.
 */
Error decodeGameSound(const std::vector<uint8_t> &bytes, audio::Sound &out);

} // namespace reluva::odyssey
