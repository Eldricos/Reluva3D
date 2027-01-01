// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstdint>
#include <span>

namespace reluva::director {

/** A sound member, from its `sndH` and `sndS` (docs/engines/director/formats/cast-members.md#sounds). */
Error readSound(std::span<const uint8_t> header, std::span<const uint8_t> samples, audio::Sound &out);

} // namespace reluva::director
