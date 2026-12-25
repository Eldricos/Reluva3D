// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"

namespace reluva::jedi {

/** The pan of a sound that's heard as much on both sides. */
constexpr int kMiddlePan = 64;

/**
 * Makes a sound as loud on each side as iMUSE does.
 * @param allVolume How loud all of them are, @param volume and this one,
 * each up to audio::kImuseMaxVolume.
 * @param pan From 0, the left, to 127.
 */
void setLevels(audio::Mixer &mixer, audio::SoundHandle sound, int allVolume, int volume, int pan);

} // namespace reluva::jedi
