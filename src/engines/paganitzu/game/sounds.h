// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/pc_speaker.h"
#include "audio/sound.h"

#include <vector>

namespace reluva::paganitzu {

/** How many sounds Part `part` (1-3) has, numbered from 1. */
int soundCount(int part);

/** What a sound is made of, one note after another. */
struct Notes {
    std::vector<audio::SpeakerNote> notes;
    bool isTune = false; ///< By PLAY, in the background from its end on; else by SOUND.
};

/** One of the sounds, by its part and number as for makeSound(). */
Notes makeNotes(int part, int number);

/**
 * One of the sounds the part's program makes with the PC speaker
 * (docs/engines/paganitzu/systems/sounds.md); empty for a number it has no
 * sound for.
 */
audio::Sound makeSound(int part, int number);

} // namespace reluva::paganitzu
