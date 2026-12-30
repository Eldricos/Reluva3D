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

std::vector<Heard> hear(const std::vector<SoundEvent> &events, Vec2 listener, float angle) {
    std::vector<Heard> heard;
    std::vector<Vec2> from; // where each of `heard` was first made
    for (const SoundEvent &e : events) {
        if (e.sound == Sound::kNone)
            continue;
        Heard h{e.sound, audio::kMaxVolume, 0, 0, e.local, {}};
        if (!e.local) {
            const Vec2 rel = e.pos - listener;
            const float d = length(rel);
            if (d >= kSilentBeyond)
                continue;
            const float fall = std::clamp((d - kFullVolumeWithin) / (kSilentBeyond - kFullVolumeWithin), 0.0f, 1.0f);
            h.volume = int(float(audio::kMaxVolume) * (1 - fall) * (1 - fall));
            if (d > 8) {
                // Left is positive angle: the sound to the left pans left.
                h.bearing = angleOf(rel) - angle;
                const float side = maths::sin(h.bearing);
                h.pan = int(-side * float(audio::kMaxPan) * 0.8f);
            }
        }
        if (h.volume <= 2)
            continue;
        const bool cry = e.cry && e.actor > 0;
        size_t same = 0;
        while (same < heard.size() && (heard[same].sound != h.sound || heard[same].local != h.local ||
                                       (!h.local && length(from[same] - e.pos) > kMergeWithin)))
            ++same;
        if (same == heard.size()) {
            if (cry)
                h.criers.push_back(e.actor);
            heard.push_back(std::move(h));
            from.push_back(e.pos);
            continue;
        }
        // Two of one sound at once, near enough in step, sum their power, not their loudness: louder, but not
        // twice as loud, and a crowd's never past the top.
        Heard &first = heard[same];
        const double v = maths::hypot(double(first.volume), double(h.volume));
        first.volume = std::min(audio::kMaxVolume, int(v));
        if (cry)
            first.criers.push_back(e.actor);
    }
    return heard;
}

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

std::vector<int> AudioOut::voices() const {
    std::vector<int> volumes;
    for (const Voice &v : _playing)
        if (_mixer && _mixer->isPlaying(v.handle))
            volumes.push_back(v.volume);
    return volumes;
}

void AudioOut::play(const SoundBank &bank, const std::vector<SoundEvent> &events, Vec2 listener, float angle) {
    if (!_mixer)
        return;
    for (const Heard &h : hear(events, listener, angle))
        startEffect(bank, h);
}

void AudioOut::startEffect(const SoundBank &bank, const Heard &h) {
    std::erase_if(_playing, [&](const Voice &v) { return !_mixer->isPlaying(v.handle); });
    // The new sound's cry cutting its monster's last makes room before any other is cut.
    std::vector<audio::SoundHandle> cut;
    for (int actor : h.criers) {
        const auto it = _voices.find(actor);
        if (it != _voices.end())
            cut.push_back(it->second);
    }
    const auto room = [&] {
        return std::count_if(_playing.begin(), _playing.end(), [&](const Voice &v) {
                   return std::find(cut.begin(), cut.end(), v.handle) == cut.end();
               }) < std::ptrdiff_t(kMaxVoices);
    };
    auto quietest = _playing.end();
    if (!room()) {
        for (auto it = _playing.begin(); it != _playing.end(); ++it)
            if (!it->local && std::find(cut.begin(), cut.end(), it->handle) == cut.end() &&
                (quietest == _playing.end() || it->volume < quietest->volume))
                quietest = it;
        // The player's own always plays; any other only over a quieter one.
        if (!h.local && (quietest == _playing.end() || quietest->volume >= h.volume))
            return;
    }
    if (quietest != _playing.end())
        cut.push_back(quietest->handle);
    for (audio::SoundHandle old : cut)
        _mixer->stop(old);
    std::erase_if(_playing, [&](const Voice &v) { return std::find(cut.begin(), cut.end(), v.handle) != cut.end(); });
    const audio::SoundHandle handle = _mixer->play(bank.get(h.sound), audio::SoundType::kEffects, h.volume, h.pan);
    _playing.push_back({handle, h.volume, h.local});
    for (int actor : h.criers)
        _voices[actor] = handle;
}

void AudioOut::playLocal(const SoundBank &bank, Sound s) {
    if (_mixer && s != Sound::kNone)
        _mixer->play(bank.get(s), audio::SoundType::kEffects);
}

void AudioOut::stopEffects() {
    if (_mixer)
        _mixer->stopType(audio::SoundType::kEffects);
    _voices.clear();
    _playing.clear();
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
