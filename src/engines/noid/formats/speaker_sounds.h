// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// `SOUNDS.SND` and `LAUGH2`, sounds for the PC speaker
// (docs/engines/noid/formats/sounds.md).

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::noid {

/** A sound: single bits, the highest of each byte first. */
using SpeakerSound = std::vector<uint8_t>;

/**
 * How many bits a second the game means to play: it measures the PC to
 * wait 60.33 microseconds for each (0a04:01dc).
 */
constexpr double kSpeakerBitRate = 16576;

/** Reads the sounds of a file, one after another. */
Error readSpeakerSounds(std::span<const uint8_t> data, std::vector<SpeakerSound> &out);

} // namespace reluva::noid
