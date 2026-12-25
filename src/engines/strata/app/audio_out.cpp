// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/app/audio_out.h"

#include "audio/decode.h"
#include "audio/sample_synth.h"
#include "audio/tracker.h"
#include "common/fs.h"
#include "common/maths.h"
#include "common/settings.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

namespace reluva::strata {

namespace {

constexpr float kFullVolumeWithin = 160; // map units
constexpr float kSilentBeyond = 1800;

std::vector<uint8_t> readFile(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

} // namespace

void AudioOut::start(System &sys, const std::map<std::string, std::string> &settings) {
    _mixer = std::make_unique<audio::Mixer>(sys.audioRate() > 0 ? sys.audioRate() : 44100);
    _mixer->setMasterVolume(settings::volume(settings, settings::kMasterVolume));
    _running = !audio::startMixerOutput(sys, *_mixer);
    const auto instruments = settings.find(settings::kMidiInstruments);
    if (instruments != settings.end() && !instruments->second.empty())
        if (audio::loadInstruments(instruments->second, _instruments))
            _instruments = {};
    setVolumes(_effects, _musicVolume);
}

void AudioOut::stop(System &sys) {
    if (_running)
        sys.stopAudio();
    _running = false;
}

void AudioOut::setVolumes(int effects, int music) {
    _effects = std::clamp(effects, 0, 100);
    _musicVolume = std::clamp(music, 0, 100);
    if (!_mixer)
        return;
    _mixer->setTypeVolume(audio::SoundType::kEffects, _effects * audio::kMaxVolume / 100);
    _mixer->setTypeVolume(audio::SoundType::kMusic, _musicVolume * audio::kMaxVolume / 100);
}

void AudioOut::play(const SoundBank &bank, const SoundEvent &e, Vec2 listener, float angle) {
    if (!_mixer || e.sound == Sound::kNone)
        return;
    int volume = audio::kMaxVolume;
    int pan = 0;
    if (!e.local) {
        const Vec2 rel = e.pos - listener;
        const float d = length(rel);
        if (d >= kSilentBeyond)
            return;
        const float fall = std::clamp((d - kFullVolumeWithin) / (kSilentBeyond - kFullVolumeWithin), 0.0f, 1.0f);
        volume = int(float(audio::kMaxVolume) * (1 - fall) * (1 - fall));
        if (d > 8) {
            // Left is positive angle: the sound to the left pans left.
            const float side = maths::sin(angleOf(rel) - angle);
            pan = int(-side * float(audio::kMaxPan) * 0.8f);
        }
    }
    if (volume <= 2)
        return;
    const audio::SoundHandle h = _mixer->play(bank.get(e.sound), audio::SoundType::kEffects, volume, pan);
    if (e.actor > 0) {
        auto &voice = _voices[e.actor];
        const bool cry = e.sound != Sound::kRifle && e.sound != Sound::kShotgun && e.sound != Sound::kBolt &&
                         e.sound != Sound::kRocket && e.sound != Sound::kPlasma && e.sound != Sound::kExplode;
        if (cry) {
            if (voice != audio::kNoSound)
                _mixer->stop(voice);
            voice = h;
        }
    }
}

void AudioOut::playLocal(const SoundBank &bank, Sound s) {
    if (_mixer && s != Sound::kNone)
        _mixer->play(bank.get(s), audio::SoundType::kEffects);
}

void AudioOut::stopEffects() {
    if (_mixer)
        _mixer->stopType(audio::SoundType::kEffects);
    _voices.clear();
}

void AudioOut::music(const Project &project, const std::string &name) {
    if (!_mixer || name == _musicName)
        return;
    _mixer->stopType(audio::SoundType::kMusic);
    _midi.reset();
    _musicHandle = audio::kNoSound;
    _musicName = name;
    if (name.empty())
        return;

    std::shared_ptr<audio::MidiFile> midi = composeMusic(name);
    if (!midi) {
        const auto file = fs::findFile(project.folder(kMusicFolder), name);
        if (!file)
            return;
        const std::vector<uint8_t> data = readFile(*file);
        const std::string ext = fs::toLower(file->extension().string());
        if (ext == ".mid" || ext == ".midi" || ext == ".rmi") {
            midi = std::make_shared<audio::MidiFile>();
            if (audio::readMidi(data, *midi))
                return;
        } else if (ext == ".mod" || ext == ".s3m" || ext == ".xm" || ext == ".it") {
            audio::TrackerModule module;
            auto sound = std::make_shared<audio::Sound>();
            // Rendered whole, so it loops as a recording does: four minutes at most.
            if (audio::loadTrackerModule(data, module) || audio::renderTrackerModule(module, 44100, 0, 240, *sound))
                return;
            _musicHandle = _mixer->play(sound, audio::SoundType::kMusic, audio::kMaxVolume, 0, true);
            return;
        } else {
            auto sound = std::make_shared<audio::Sound>();
            if (audio::decodeSound(data, *sound))
                return;
            _musicHandle = _mixer->play(sound, audio::SoundType::kMusic, audio::kMaxVolume, 0, true);
            return;
        }
    }
    _midi = std::make_shared<audio::MidiPlayer>(midi, _instruments);
    _midi->setLoop(true);
    _musicHandle = _mixer->playOutput(_midi, audio::SoundType::kMusic);
}

void AudioOut::pauseMusic(bool paused) {
    if (_mixer && _musicHandle != audio::kNoSound)
        _mixer->setPaused(_musicHandle, paused);
}

} // namespace reluva::strata
