// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/game_audio.h"

#include "common/settings.h"

namespace reluva::audio {

GameAudio::GameAudio(System &sys, const std::map<std::string, std::string> &settings)
    : _sys(sys), _mixer(sys.audioRate()) {
    _mixer.setMasterVolume(settings::volume(settings, settings::kMasterVolume));
    _mixer.setPlayerVolume(SoundType::kMusic, settings::volume(settings, settings::kMusicVolume));
    _mixer.setPlayerVolume(SoundType::kSpeech, settings::volume(settings, settings::kSpeechVolume));
    _mixer.setPlayerVolume(SoundType::kEffects, settings::volume(settings, settings::kEffectsVolume));
    const auto resampling = settings.find(settings::kResampling);
    if (resampling != settings.end())
        _mixer.setResampling(resamplingFromSetting(resampling->second));
    const auto vintage = settings.find(settings::kSoundCharacter);
    if (vintage != settings.end())
        _mixer.setVintage(vintageFromSetting(vintage->second));
    const auto surround = settings.find(settings::kSurround);
    _error = startMixerOutput(sys, _mixer,
                              surroundFromSetting(surround == settings.end() ? std::string() : surround->second));
    _heard = !_error;
}

GameAudio::~GameAudio() {
    // The output reads the mixer from the audio thread: it stops first.
    stop();
}

void GameAudio::stop() {
    if (_heard)
        _sys.stopAudio();
    _heard = false;
}

} // namespace reluva::audio
