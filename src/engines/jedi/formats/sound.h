// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::jedi {

/**
 * A sound (.voc, VOIC): a Creative Voice file, whole to its last block, or
 * no bytes at all, which is silence
 * (docs/engines/jedi/games/darkforces/formats/voc.md).
 */
Error parseSound(const std::vector<uint8_t> &data, audio::Sound &out);

} // namespace reluva::jedi
