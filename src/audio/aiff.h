// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::audio {

/** Whether the file starts as an AIFF or AIFF-C does. */
bool isAiff(const std::vector<uint8_t> &data);

/**
 * Decodes an AIFF or AIFF-C file (docs/common/audio/aiff.md): 8 or 16-bit
 * PCM, or Apple's IMA ADPCM ('ima4'), mono or stereo.
 */
Error decodeAiff(const std::vector<uint8_t> &data, Sound &out);

} // namespace reluva::audio
