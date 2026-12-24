// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::audio {

/** Whether the data starts as a Creative Voice file does. */
bool isVoc(const std::vector<uint8_t> &data);

/**
 * A Creative Voice (.voc) file, as Sound Blaster programs keep sounds: 8-
 * and 16-bit PCM, A-law and mu-law (docs/common/audio/voc.md). An endless
 * repeat becomes the Sound's loop; counted ones are written out. Fails for
 * Creative's own ADPCM, and where the format changes on the way.
 */
Error decodeVoc(const std::vector<uint8_t> &data, Sound &out);

} // namespace reluva::audio
