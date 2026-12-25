// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/bell.h"

#include "common/settings.h"

#include <cstdint>

namespace reluva::cluemd {

namespace {

// The speaker is on or off, and changes by the timer, which counts to 1331 at
// 1,193,182 Hz for it: 896 Hz. A rate with a whole number of samples to each
// time round keeps the tone clean. How long it lasts is a guess
// (docs/engines/cluemd/UNCONFIRMED.md).
std::shared_ptr<const audio::Sound> makeTone() {
    constexpr int kHalfSamples = 24;
    constexpr int kRate = int(1193182.0 / 1331 * 2 * kHalfSamples + 0.5);
    constexpr int kTimes = 448; // half a second
    constexpr int16_t kLoud = 5000;
    auto sound = std::make_shared<audio::Sound>();
    sound->rate = kRate;
    sound->channels = 1;
    for (int i = 0; i < kTimes; ++i) {
        sound->samples.insert(sound->samples.end(), kHalfSamples, kLoud);
        sound->samples.insert(sound->samples.end(), kHalfSamples, int16_t(-kLoud));
    }
    return sound;
}

} // namespace

Bell::Bell(System &system, const std::map<std::string, std::string> &settings)
    : _system(system), _mixer(system.audioRate()), _sound(makeTone()) {
    _mixer.setMasterVolume(settings::volume(settings, settings::kMasterVolume));
    _heard = !audio::startMixerOutput(_system, _mixer);
}

Bell::~Bell() {
    if (_heard)
        _system.stopAudio();
}

void Bell::ring() {
    _mixer.stopAll();
    if (_heard)
        _mixer.play(_sound, audio::SoundType::kEffects);
}

} // namespace reluva::cluemd
