// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 1 to 3's sounds, all for the PC speaker (SOUNDS, or inside the
// program). See docs/engines/keen/formats/vorticons-sounds.md.

#include "audio/sound.h"
#include "common/types.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::keen::vorticons {

/** A sound: notes one after another. */
struct SoundEffect {
    std::string name;
    uint8_t priority = 0;           ///< It stops one playing whose own is no higher.
    std::vector<uint16_t> divisors; ///< Each note's, as audio::speakerSound takes them.
};

/**
 * Reads them, in the order the game counts them from 1.
 * @param data May go on after them, as a program does.
 */
Error readSounds(std::span<const uint8_t> data, std::vector<SoundEffect> &out);

/** A sound as the speaker plays it. */
audio::Sound toSound(const SoundEffect &effect, int rate = 44100);

} // namespace reluva::keen::vorticons
