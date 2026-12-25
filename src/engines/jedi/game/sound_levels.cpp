// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/sound_levels.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reluva::jedi {

namespace {

// What a side gets of a sound, in sixteenths: 17 steps of volume by 17
// places from its own side to the other, as in iMUSE's table
// (IMUSE.ENG 0x186c0).
int gainOf(int level, int place) {
    return int(std::lround(level * maths::sin((8 + place) * std::numbers::pi / 32)));
}

} // namespace

// The mixer keeps the louder side whole and makes the other quieter by the pan.
void setLevels(audio::Mixer &mixer, audio::SoundHandle sound, int allVolume, int volume, int pan) {
    const int whole = allVolume * (volume + 1) >> 7;
    const int level = volume && whole ? std::min((whole >> 3) + 1, 16) : 0;
    const int place = (pan >> 3) - 8 + (pan > kMiddlePan);
    const int left = gainOf(level, -place);
    const int right = gainOf(level, place);
    const int loud = std::max(left, right);
    mixer.setVolume(sound, loud * audio::kMaxVolume / 16);
    const int mixerPan = loud ? audio::kMaxPan * (loud - std::min(left, right)) / loud : 0;
    mixer.setPan(sound, right < left ? -mixerPan : mixerPan);
}

} // namespace reluva::jedi
