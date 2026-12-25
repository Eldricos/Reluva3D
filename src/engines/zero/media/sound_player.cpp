// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/media/sound_player.h"

#include "common/log.h"
#include "common/random.h"

#include <algorithm>
#include <cmath>

namespace reluva::zero {

namespace {

constexpr int kDeepest = 8; // sounds within sounds
// Settings whose names aren't known: whether the parts come in order, and a layer.
constexpr uint32_t kInOrder = 0x4d5af670;
constexpr uint32_t kLayer = 0x07a640f6;
constexpr float kDelayUnit = 0.25f; // a scripts' delay of 1, in seconds (0x42c5eb)

const ConfigItem *findHashed(const ConfigItem &item, uint32_t name) {
    const auto it =
        std::find_if(item.items.begin(), item.items.end(), [name](const ConfigItem &i) { return i.name == name; });
    return it == item.items.end() ? nullptr : &*it;
}

uint32_t hashOf(const ConfigItem &item, std::string_view name) {
    const ConfigItem *found = item.find(name);
    return found && !found->values.empty() ? found->values[0] : 0;
}

float numberOf(const ConfigItem &item, std::string_view name, float other) {
    const ConfigItem *found = item.find(name);
    return found && !found->values.empty() ? found->number(0) : other;
}

audio::SoundType typeOf(uint32_t bus) {
    if (bus == hashName("music") || bus == hashName("shellmusic") || bus == hashName("ingamemusic"))
        return audio::SoundType::kMusic;
    return bus == hashName("voiceover") ? audio::SoundType::kSpeech : audio::SoundType::kEffects;
}

} // namespace

// The bus all others go through.
uint32_t SoundPlayer::rootBus() {
    return hashName("root");
}

void SoundPlayer::learn(const ConfigItem &settings) {
    for (const ConfigItem &item : settings.items) {
        if (item.name == hashName("Bus")) {
            Bus &bus = _buses[hashOf(item, "Name")];
            bus.parent = hashOf(item, "Parent");
            bus.gain = numberOf(item, "Gain", 1);
        } else if (item.name == hashName("SoundProperties")) {
            learnOne(item, Properties::Kind::kSample);
        } else if (item.name == hashName("SoundStreamProperties")) {
            learnOne(item, Properties::Kind::kStream);
        } else if (item.name == hashName("SoundLayered")) {
            learnOne(item, Properties::Kind::kLayered);
        }
    }
}

void SoundPlayer::learnOne(const ConfigItem &item, Properties::Kind kind) {
    Properties p;
    const auto from = _sounds.find(hashOf(item, "Inherit"));
    if (from != _sounds.end())
        p = from->second;
    p.kind = kind;
    p.gain = numberOf(item, "Gain", p.gain);
    p.gainDev = numberOf(item, "GainDev", p.gainDev);
    p.pitch = numberOf(item, "Pitch", p.pitch);
    p.pitchDev = numberOf(item, "PitchDev", p.pitchDev);
    p.pan = numberOf(item, "Pan", p.pan);
    p.looping = numberOf(item, "Looping", p.looping ? 1.0f : 0.0f) != 0;
    if (const ConfigItem *order = findHashed(item, kInOrder))
        p.inOrder = order->number(0) != 0;
    if (const uint32_t bus = hashOf(item, "Bus"))
        p.bus = bus;
    if (const uint32_t stream = hashOf(item, "Stream"))
        p.stream = stream;
    const ConfigItem *list = item.find(kind == Properties::Kind::kStream ? "SegmentList" : "SampleList");
    if (kind == Properties::Kind::kLayered)
        list = &item;
    if (list) {
        p.parts.clear();
        for (const ConfigItem &part : list->items) {
            const bool named = kind == Properties::Kind::kLayered
                                   ? part.name == kLayer
                                   : part.name == hashName("Segment") || part.name == hashName("Sample");
            if (named && !part.values.empty())
                p.parts.push_back({part.values[0], part.values.size() > 1 ? part.number(1) : 1.0f});
        }
    }
    _sounds[hashOf(item, "Name")] = std::move(p);
}

Error SoundPlayer::addPacks(const std::filesystem::path &file) {
    std::vector<Pack> found;
    if (Error err = findPacks(file, found))
        return err;
    for (Pack &pack : found) {
        if (pack.hasData && pack.kind == Pack::Kind::kBank)
            for (size_t i = 0; i < pack.items.size(); ++i)
                _samples.try_emplace(pack.items[i].name, _packs.size(), i);
        _packs.push_back(std::move(pack));
    }
    return Error::success();
}

int SoundPlayer::streamNumber(const std::string &name) const {
    int number = 0;
    for (const Pack &pack : _packs) {
        if (pack.kind != Pack::Kind::kStream)
            continue;
        ++number;
        if (pack.name == hashName(name))
            return number;
    }
    return 0;
}

std::shared_ptr<const audio::Sound> SoundPlayer::load(const Properties &properties, uint32_t id) {
    const Pack *pack = nullptr;
    const PackItem *item = nullptr;
    const bool stream = properties.kind == Properties::Kind::kStream;
    if (stream) {
        for (const Pack &p : _packs)
            if (p.kind == Pack::Kind::kStream && p.name == properties.stream && !item) {
                pack = &p;
                item = p.find(id);
            }
    } else {
        if (const auto it = _loaded.find(id); it != _loaded.end())
            return it->second;
        if (const auto it = _samples.find(id); it != _samples.end()) {
            pack = &_packs[it->second.first];
            item = &pack->items[it->second.second];
        }
    }
    if (!item)
        return nullptr;
    auto sound = std::make_shared<audio::Sound>();
    if (Error err = loadPackSound(*pack, *item, *sound)) {
        log::warning("%s", err.message.c_str());
        return nullptr;
    }
    // Streams are long, and seldom the same twice.
    if (!stream)
        _loaded[id] = sound;
    return sound;
}

size_t SoundPlayer::choose(Properties &properties) {
    if (properties.inOrder) {
        const size_t chosen = properties.next % properties.parts.size();
        properties.next = chosen + 1;
        return chosen;
    }
    float all = 0;
    for (const Part &part : properties.parts)
        all += part.weight;
    float left = random::unit(_random) * all;
    for (size_t i = 0; i < properties.parts.size(); ++i) {
        left -= properties.parts[i].weight;
        if (left < 0)
            return i;
    }
    return 0;
}

int SoundPlayer::volumeOf(const Playing &playing) const {
    const float gain = _enabled ? playing.gain * gainOf(playing.bus) : 0;
    return std::clamp(int(std::lround(gain * float(audio::kMaxVolume))), 0, audio::kMaxVolume);
}

bool SoundPlayer::playNamed(uint32_t name, int depth) {
    const auto it = _sounds.find(name);
    if (it == _sounds.end() || it->second.parts.empty() || depth > kDeepest)
        return false;
    Properties &p = it->second;
    if (p.kind == Properties::Kind::kLayered) {
        for (const Part &part : p.parts)
            playNamed(part.id, depth + 1);
        return true;
    }
    const std::shared_ptr<const audio::Sound> sound = load(p, p.parts[choose(p)].id);
    if (!sound)
        return false;
    Playing playing;
    playing.name = name;
    playing.bus = p.bus;
    const float louder = random::between(_random, -p.gainDev, p.gainDev);
    playing.gain = p.gain + louder;
    if (p.kind == Properties::Kind::kStream) {
        playing.stream = p.stream;
        // A stream has one thing playing at a time.
        for (const Playing &other : _playing)
            if (other.stream == p.stream)
                _mixer.stop(other.handle);
    }
    playing.handle = _mixer.play(sound, typeOf(p.bus), volumeOf(playing),
                                 int(std::lround(p.pan * float(audio::kMaxPan))), p.looping);
    const float higher = random::between(_random, -p.pitchDev, p.pitchDev);
    if (p.pitch + higher > 0 && p.pitch + higher != 1)
        _mixer.setRate(playing.handle, double(p.pitch + higher));
    _playing.push_back(playing);
    return true;
}

bool SoundPlayer::play(const std::string &name) {
    return _enabled && playNamed(hashName(name), 0);
}

void SoundPlayer::stop(const std::string &name) {
    for (const Playing &playing : _playing)
        if (playing.name == hashName(name))
            _mixer.stop(playing.handle);
}

bool SoundPlayer::isPlaying(const std::string &name) const {
    return std::any_of(_playing.begin(), _playing.end(), [this, hashed = hashName(name)](const Playing &playing) {
        return playing.name == hashed && _mixer.isPlaying(playing.handle);
    });
}

void SoundPlayer::playLater(const std::string &name, int slot, float quarters) {
    if (slot >= 0 && size_t(slot) < _waiting.size())
        _waiting[size_t(slot)] = {name, quarters * kDelayUnit};
}

void SoundPlayer::stopStream(int number) {
    int n = 0;
    for (const Pack &pack : _packs)
        if (pack.kind == Pack::Kind::kStream && ++n == number)
            for (const Playing &playing : _playing)
                if (playing.stream == pack.name)
                    _mixer.stop(playing.handle);
}

void SoundPlayer::setMusic(const std::string &name) {
    const uint32_t wanted = name.empty() ? 0 : hashName(name);
    if (wanted == _music)
        return;
    const auto stop = [this](uint32_t music) {
        const auto it = _sounds.find(music);
        for (const Playing &playing : _playing)
            if (it != _sounds.end() && playing.stream && playing.stream == it->second.stream)
                _mixer.stop(playing.handle);
    };
    if (_music)
        stop(_music);
    _music = wanted;
    _musicPause = 0;
    if (_music)
        playNamed(_music, 0);
}

bool SoundPlayer::isMusic(const std::string &name) const {
    return _music != 0 && _music == hashName(name);
}

void SoundPlayer::fadeBus(const std::string &name, float gain, float seconds, float from) {
    const auto it = _buses.find(hashName(name));
    if (it == _buses.end())
        return;
    Bus &bus = it->second;
    bus.fadeFrom = from < 0 ? bus.fade : from;
    bus.fadeTo = gain;
    bus.fadeTime = 0;
    bus.fadeLength = seconds;
    bus.fade = seconds > 0 ? bus.fadeFrom : gain;
}

void SoundPlayer::setVolumes(float music, float effects, float voice, float master) {
    // Which volume is which bus's (0x56aed0).
    _buses[hashName("music")].volume = music;
    for (const char *name : {"soundfx", "ambience", "shellfx"})
        _buses[hashName(name)].volume = effects;
    _buses[hashName("voiceover")].volume = voice;
    _buses[rootBus()].volume = master;
}

float SoundPlayer::gainOf(uint32_t name) const {
    float gain = 1;
    for (int depth = 0; depth < kDeepest; ++depth) {
        const auto it = _buses.find(name);
        if (it != _buses.end())
            gain *= it->second.gain * it->second.volume * it->second.fade;
        if (name == rootBus())
            break;
        // A bus whose parent isn't there goes straight to the last.
        const uint32_t parent = it == _buses.end() ? 0 : it->second.parent;
        name = _buses.count(parent) ? parent : rootBus();
    }
    return gain;
}

float SoundPlayer::busGain(const std::string &bus) const {
    return _enabled ? gainOf(hashName(bus)) : 0;
}

void SoundPlayer::setEnabled(bool on) {
    _enabled = on;
}

void SoundPlayer::update(float seconds) {
    for (auto &[name, bus] : _buses) {
        if (bus.fadeTime >= bus.fadeLength)
            continue;
        bus.fadeTime = std::min(bus.fadeTime + seconds, bus.fadeLength);
        bus.fade = bus.fadeFrom + (bus.fadeTo - bus.fadeFrom) * (bus.fadeTime / bus.fadeLength);
    }
    std::erase_if(_playing, [this](const Playing &p) { return !_mixer.isPlaying(p.handle); });
    for (const Playing &playing : _playing)
        _mixer.setVolume(playing.handle, volumeOf(playing));
    for (Waiting &waiting : _waiting) {
        if (waiting.name.empty())
            continue;
        waiting.seconds -= seconds;
        if (waiting.seconds > 0)
            continue;
        play(waiting.name);
        waiting = {};
    }
    const auto music = _sounds.find(_music);
    if (music == _sounds.end())
        return;
    const uint32_t stream = music->second.stream;
    if (std::any_of(_playing.begin(), _playing.end(), [stream](const Playing &p) { return p.stream == stream; }))
        return;
    _musicPause += seconds;
    if (_musicPause < _musicInterval)
        return;
    _musicPause = 0;
    playNamed(_music, 0);
}

} // namespace reluva::zero
