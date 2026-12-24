// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace reluva::audio {

// Windows' two ADPCM codecs of 4 bits a sample, in blocks that stand
// alone (docs/common/audio/adpcm.md). A block is given in bytes, for every
// channel; its frames count its header's.

/** IMA ADPCM (WAV format 0x11). */
///@{
/** Frames in a block of this size; 0 if it's too small for its header. */
size_t imaBlockFrames(int channels, size_t blockBytes);
/**
 * Decodes blocks without a WAV file around them, as Birth of the
 * Federation's .snd archives keep them. The last may be cut short.
 * @param frameLimit Frames to keep at most; 0 keeps them all.
 */
Error decodeImaAdpcm(const uint8_t *data, size_t size, int channels, int rate, size_t blockAlign, size_t frameLimit,
                     Sound &out);
/** Encodes frames; the last block is filled up with its last frame. */
std::vector<uint8_t> encodeImaAdpcm(const int16_t *samples, size_t frames, int channels, size_t blockAlign);
///@}

/** Microsoft ADPCM (WAV format 2). */
///@{
/** What the two samples before are multiplied by to predict the next, in 256ths. */
using AdpcmPredictor = std::pair<int, int>;
/** The seven every file has. */
const std::vector<AdpcmPredictor> &msAdpcmPredictors();
size_t msAdpcmBlockFrames(int channels, size_t blockBytes);
/** As decodeImaAdpcm; a file may bring more predictors than the seven. */
Error decodeMsAdpcm(const uint8_t *data, size_t size, int channels, int rate, size_t blockAlign, size_t frameLimit,
                    const std::vector<AdpcmPredictor> &predictors, Sound &out);
std::vector<uint8_t> encodeMsAdpcm(const int16_t *samples, size_t frames, int channels, size_t blockAlign);
///@}

} // namespace reluva::audio
