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
#include <queue>
#include <cmath>
#include <fstream>
#include <iterator>

namespace reluva::strata {

namespace {

constexpr float kFullVolumeWithin = 160; // map units

std::vector<uint8_t> readFile(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

} // namespace

Acoustics listen(const Level &level, int sector, Vec2 listener, int sky) {
    Acoustics a;
    if (sector == kNone || size_t(sector) >= level.sectors.size())
        return a;
    a.level = &level;
    const size_t n = level.sectors.size();
    a.way.assign(n, kSilentBeyond + 1);
    a.entered.assign(n, listener);
    a.shut.assign(n, 0);
    // As a monster's hearing goes (World::noiseAlert), the nearest way first, by the middles of the openings
    // passed; but a shut door or a wall blocking sound only costs more, and muffles, rather than stopping it.
    std::vector<char> done(n, 0);
    using Way = std::pair<float, int>;
    std::priority_queue<Way, std::vector<Way>, std::greater<>> ways;
    a.way[size_t(sector)] = 0;
    ways.emplace(0.0f, sector);
    while (!ways.empty()) {
        const int s = ways.top().second;
        ways.pop();
        if (done[size_t(s)])
            continue;
        done[size_t(s)] = 1;
        for (int wi : level.sectors[size_t(s)].walls) {
            const Wall &w = level.walls[size_t(wi)];
            if (!w.twoSided())
                continue;
            const int other = w.other(s);
            if (other == s || done[size_t(other)])
                continue;
            const Sector &f = level.sectors[size_t(w.front)];
            const Sector &b = level.sectors[size_t(w.back)];
            const bool shut =
                (w.flags & wallflag::kBlockSound) || std::min(f.ceilZ, b.ceilZ) - std::max(f.floorZ, b.floorZ) <= 0;
            const Vec2 mid = (level.start(w) + level.end(w)) * 0.5f;
            const float d = a.way[size_t(s)] + length(mid - a.entered[size_t(s)]) + (shut ? kShutCost : 0);
            if (d <= kSilentBeyond && d < a.way[size_t(other)]) {
                a.way[size_t(other)] = d;
                a.entered[size_t(other)] = mid;
                a.shut[size_t(other)] = uint8_t(a.shut[size_t(s)] || shut);
                ways.emplace(d, other);
            }
        }
    }

    // The room's echo, from its floor's size and its height: none in a small low room, a little out of doors.
    const Sector &here = level.sectors[size_t(sector)];
    Vec2 lo{1e9f, 1e9f};
    Vec2 hi{-1e9f, -1e9f};
    for (int wi : here.walls)
        for (const Vec2 p : {level.start(level.walls[size_t(wi)]), level.end(level.walls[size_t(wi)])}) {
            lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)};
            hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)};
        }
    const float size = here.walls.empty() ? 0 : std::sqrt((hi.x - lo.x) * (hi.y - lo.y));
    const float height = here.ceilZ - here.floorZ;
    if (sky != kNone && here.ceilTex == sky) {
        a.reverb = {0.04f, 0.6f, 3000, 0.02f, 0.4f};
    } else {
        const float mix = std::clamp((size - 256) / 4096 + (height - 128) / 1024, 0.0f, 0.3f);
        if (mix > 0.01f)
            a.reverb = {mix, std::clamp(0.4f + size / 1024 + height / 512, 0.4f, 3.0f), 4000,
                        std::clamp(size / 40000, 0.0f, 0.05f), 0.8f};
    }
    return a;
}

std::vector<Heard> hear(const std::vector<SoundEvent> &events, Vec2 listener, float angle, const Acoustics *acoustics) {
    std::vector<Heard> heard;
    std::vector<Vec2> from; // where each of `heard` was first made
    for (const SoundEvent &e : events) {
        if (e.sound == Sound::kNone)
            continue;
        Heard h{e.sound, audio::kMaxVolume, 0, 0, 0, e.local, {}};
        if (!e.local) {
            const Vec2 rel = e.pos - listener;
            float d = length(rel);
            if (acoustics && acoustics->level) {
                const Level &level = *acoustics->level;
                const int s = level.sectorAt(e.pos);
                if (s == kNone || acoustics->way[size_t(s)] > kSilentBeyond) {
                    // No way through at all: only through solid walls, much quieter, and as muffled as can be.
                    d = d * 2 + kShutCost;
                    h.muffle = 1;
                } else {
                    const float way = acoustics->way[size_t(s)] + length(e.pos - acoustics->entered[size_t(s)]);
                    // The longer the way round than straight, the more of it is round corners: muffled a little.
                    h.muffle = std::clamp((way - d) / 1200, 0.0f, 0.3f) + (acoustics->shut[size_t(s)] ? 0.7f : 0);
                    d = std::max(d, way);
                }
            }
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
        first.muffle = std::min(first.muffle, h.muffle);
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

void AudioOut::play(const SoundBank &bank, const std::vector<SoundEvent> &events, Vec2 listener, float angle,
                    const Acoustics *acoustics) {
    if (!_mixer)
        return;
    const audio::Mixer::Reverb reverb = acoustics ? acoustics->reverb : audio::Mixer::Reverb{};
    for (const Heard &h : hear(events, listener, angle, acoustics))
        startEffect(bank, h, reverb);
}

void AudioOut::startEffect(const SoundBank &bank, const Heard &h, const audio::Mixer::Reverb &reverb) {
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
    if (h.muffle > 0)
        _mixer->setMuffle(handle, h.muffle);
    if (reverb.mix > 0)
        _mixer->setReverb(handle, reverb);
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
