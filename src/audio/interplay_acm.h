// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>

namespace reluva::audio {

/** Sound::format for Interplay's ACM. */
constexpr int kFormatInterplayAcm = 0x32897;

/** Whether `data` starts as one of Interplay's ACM sounds (nothing to do with Windows' ACM). */
bool isInterplayAcm(const uint8_t *data, size_t size);

/**
 * Decodes an Interplay ACM sound (docs/common/audio/interplay-acm.md):
 * 16-bit samples, mono or stereo, packed in blocks by a subband transform.
 * As the games' decoder does, one cut short is decoded on as if zeros
 * followed, up to the length its header gives.
 * @return An error if the header or a block isn't one; `out` then has what
 *     was decoded before it.
 */
Error decodeInterplayAcm(const uint8_t *data, size_t size, Sound &out);

} // namespace reluva::audio
