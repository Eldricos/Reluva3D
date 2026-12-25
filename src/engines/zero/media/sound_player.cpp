// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/media/sound_player.h"

#include "common/log.h"
#include "common/maths.h"
#include "common/random.h"

#include <algorithm>
#include <cmath>

namespace reluva::zero {

namespace {

constexpr int kDeepest = 8;         // sounds within sounds
constexpr float kDelayUnit = 0.25f; // a scripts' delay of 1, in seconds (0x42c5eb)
constexpr size_t kHeard = 32;       // samples at once (0x6fb0c0)
constexpr size_t kKept = 96;        // with those that play on unheard
constexpr size_t kLongestQueue = 4; // pieces waiting for one stream (0x5e0a9b)

audio::SoundType typeOf(uint32_t bus) {
    if (bus == hashName("music") || bus == hashName("shellmusic") || bus == hashName("ingamemusic"))
        return audio::SoundType::kMusic;
    return bus == hashName("voiceover") ? audio::SoundType::kSpeech : audio::SoundType::kEffects;
}

bool isStream(const SoundSettings::Sound &sound) {
    return sound.kind == SoundSettings::Sound::Kind::kStream;
}

} // namespace

void SoundPlayer::Fade::start(float first, float last, float seconds) {
    from = first;
    to = last;
    time = 0;
    length = std::max(seconds, 0.0f);
    now = length > 0 ? from : to;
}

void SoundPlayer::Fade::update(float seconds) {
    if (time >= length)
        return;
    time = std::min(time + seconds, length);
    now = from + (to - from) * (time / length);
}

// The bus all others go through.
uint32_t SoundPlayer::rootBus() {
    return hashName("root");
}

void SoundPlayer::learn(const ConfigItem &settings) {
    _settings.learn(settings);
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

std::shared_ptr<const audio::Sound> SoundPlayer::load(const Sound &sound, uint32_t id) {
    const Pack *pack = nullptr;
    const PackItem *item = nullptr;
    if (isStream(sound)) {
        for (const Pack &p : _packs)
            if (p.kind == Pack::Kind::kStream && p.name == sound.stream && !item) {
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
    auto loaded = std::make_shared<audio::Sound>();
    if (Error err = loadPackSound(*pack, *item, *loaded)) {
        log::warning("%s", err.message.c_str());
        return nullptr;
    }
    // Streams are long, and seldom the same twice.
    if (!isStream(sound))
        _loaded[id] = loaded;
    return loaded;
}

// By 0x5f2000: a chance that fails uses up the interval too.
bool SoundPlayer::isDue(uint32_t name, const Sound &sound) {
    SoundState &state = _states[name];
    if (_now < state.allowed)
        return false;
    if (sound.interval != 0 || sound.intervalDev != 0) {
        const float stray = random::between(_random, -sound.intervalDev, sound.intervalDev);
        state.allowed = _now + double(sound.interval + stray);
    }
    return sound.probability >= 1 || random::unit(_random) < sound.probability;
}

size_t SoundPlayer::choose(uint32_t name, const Sound &sound) {
    if (sound.inOrder)
        return _states[name].next++ % sound.parts.size();
    float all = 0;
    for (const SoundSettings::Part &part : sound.parts)
        all += part.weight;
    float left = random::unit(_random) * all;
    for (size_t i = 0; i < sound.parts.size(); ++i) {
        left -= sound.parts[i].weight;
        if (left < 0)
            return i;
    }
    return 0;
}

size_t SoundPlayer::streamsPlaying(uint32_t stream) const {
    return size_t(std::count_if(_playing.begin(), _playing.end(), [&](const Playing &p) {
        return isStream(*p.sound) && p.sound->stream == stream && _mixer.isPlaying(p.handle);
    }));
}

size_t SoundPlayer::streamsOpen(uint32_t stream) const {
    const auto it = _opened.find(stream);
    return it == _opened.end() ? 1 : std::max<size_t>(it->second, 1);
}

float SoundPlayer::distanceGain(const Sound &sound, const std::optional<SoundPlace> &place,
                                const SoundFactors &factors) const {
    if (!sound.placed || !place)
        return 1;
    SoundRange range = place->rangeOf(sound.range);
    range.minimum *= factors.minimum;
    range.maximum *= factors.maximum;
    range.mute *= factors.mute;
    range.rollOff *= factors.rollOff;
    range.rollInDistance *= factors.rollInDistance;
    const gfx::Vec3 &at = place->position;
    const gfx::Vec3 &from = _listener.position;
    return gainAt(range, maths::hypot(at[0] - from[0], at[1] - from[1], at[2] - from[2]));
}

// By 0x5f1d27 and 0x5f1d70: how much a sound matters among the others, by
// its priority and loudness.
float SoundPlayer::rankOf(const Sound &sound, float gain) const {
    return sound.priority * sound.bias + (1 - sound.bias) * gain;
}

PlayId SoundPlayer::play(uint32_t name, const std::optional<SoundPlace> &place) {
    if (!_enabled)
        return kNotPlayed;
    const PlayId id = ++_lastId;
    return playNow({id, name, 0, nullptr, place, 0}, 0) ? id : kNotPlayed;
}

bool SoundPlayer::playNow(const Request &request, int depth) {
    const Sound *sound = _settings.sound(request.name);
    if (!sound || depth > kDeepest)
        return false;
    if (sound->kind == Sound::Kind::kParameterized) {
        Request layers = request;
        layers.name = sound->layered;
        layers.graphs = sound;
        return playNow(layers, depth + 1);
    }
    if (sound->kind == Sound::Kind::kLayered) {
        bool any = false;
        for (const SoundSettings::Layer &layer : sound->layers) {
            Request part = request;
            part.name = layer.sound;
            part.layer = layer.name;
            part.seconds = layer.delay;
            if (layer.delayDev != 0)
                part.seconds += random::between(_random, -layer.delayDev, layer.delayDev);
            if (part.seconds > 0) {
                _delayed.push_back(part);
                any = true;
            } else if (playNow(part, depth + 1)) {
                any = true;
            }
        }
        return any;
    }
    if (sound->parts.empty() || distanceGain(*sound, request.place, {}) <= 0 || !isDue(request.name, *sound))
        return false;
    const std::shared_ptr<const audio::Sound> loaded = load(*sound, sound->parts[choose(request.name, *sound)].id);
    if (!loaded)
        return false;
    if (isStream(*sound) && streamsPlaying(sound->stream) >= streamsOpen(sound->stream)) {
        const auto last = std::find_if(_playing.rbegin(), _playing.rend(), [sound](const Playing &p) {
            return isStream(*p.sound) && p.sound->stream == sound->stream;
        });
        _mixer.stop(last->handle);
        _playing.erase(std::next(last).base());
    }
    Playing playing;
    playing.id = request.id;
    playing.name = request.name;
    playing.layer = request.layer;
    playing.sound = sound;
    playing.graphs = request.graphs;
    playing.place = request.place;
    playing.gain = sound->gain + random::between(_random, -sound->gainDev, sound->gainDev);
    playing.pitch = sound->pitch + random::between(_random, -sound->pitchDev, sound->pitchDev);
    playing.handle = _mixer.play(loaded, typeOf(sound->bus), 0, 0, sound->looping);
    if (sound->startsAnywhere)
        _mixer.seek(playing.handle, double(random::unit(_random)) * double(loaded->frames()));
    this->place(playing);
    _playing.push_back(std::move(playing));
    return true;
}

void SoundPlayer::playInTurn(const std::string &name) {
    const Sound *sound = _settings.sound(hashName(name));
    if (!sound || !isStream(*sound) || !_enabled)
        return;
    if (streamsPlaying(sound->stream) < streamsOpen(sound->stream)) {
        play(name);
        return;
    }
    const auto less = [this](const Request &a, const Request &b) {
        return rankOf(*_settings.sound(a.name), 1) < rankOf(*_settings.sound(b.name), 1);
    };
    _queue.push_back({++_lastId, hashName(name), 0, nullptr, {}, 0});
    std::vector<size_t> same;
    for (size_t i = 0; i < _queue.size(); ++i)
        if (_settings.sound(_queue[i].name)->stream == sound->stream)
            same.push_back(i);
    if (same.size() <= kLongestQueue)
        return;
    const size_t least =
        *std::min_element(same.begin(), same.end(), [&](size_t a, size_t b) { return less(_queue[a], _queue[b]); });
    _queue.erase(_queue.begin() + std::ptrdiff_t(least));
}

// How a sound is heard, but for how many there are.
void SoundPlayer::place(Playing &playing) {
    const Sound &sound = *playing.sound;
    SoundFactors factors;
    if (const auto inputs = _inputs.find(playing.id); playing.graphs && inputs != _inputs.end())
        factors = _settings.factors(*playing.graphs, playing.layer, inputs->second);
    float gain = std::clamp(playing.gain * playing.ownGain * factors.gain, 0.0f, 1.0f) *
                 distanceGain(sound, playing.place, factors);
    playing.rank = rankOf(sound, gain);
    if (const auto fade = _fades.find(playing.id); fade != _fades.end())
        gain *= fade->second.now;
    const bool placed = sound.placed && playing.place;
    const SpeakerGains to =
        placed ? speakersFor(_listener, playing.place->position) : speakersFor(sound.pan * factors.pan);
    const float louder = std::max(to.left, to.right);
    const float pan = to.right >= to.left ? 1 - to.left / louder : to.right / louder - 1;
    float pitch = playing.pitch * playing.ownPitch * factors.pitch;
    if (placed && sound.doppler)
        pitch *= dopplerOf(_listener, *playing.place);
    _mixer.setPan(playing.handle, int(std::lround(pan * float(audio::kMaxPan))));
    _mixer.setRate(playing.handle, double(std::max(pitch, 0.0f)));
    const float volume = _enabled ? gain * louder * gainOf(sound.bus) : 0;
    _mixer.setVolume(playing.handle,
                     std::clamp(int(std::lround(volume * float(audio::kMaxVolume))), 0, audio::kMaxVolume));
}

// Of more samples than there are voices, those that matter least play on
// unheard, and of too many of those the rest are dropped.
void SoundPlayer::rank() {
    std::vector<size_t> order;
    for (size_t i = 0; i < _playing.size(); ++i)
        if (!isStream(*_playing[i].sound))
            order.push_back(i);
    if (order.size() <= kHeard)
        return;
    std::stable_sort(order.begin(), order.end(),
                     [this](size_t a, size_t b) { return _playing[a].rank > _playing[b].rank; });
    for (size_t i = kHeard; i < order.size(); ++i) {
        if (i < kKept)
            _mixer.setVolume(_playing[order[i]].handle, 0);
        else
            _mixer.stop(_playing[order[i]].handle);
    }
}

void SoundPlayer::stop(PlayId id) {
    for (const Playing &playing : _playing)
        if (playing.id == id)
            _mixer.stop(playing.handle);
    std::erase_if(_delayed, [id](const Request &r) { return r.id == id; });
}

void SoundPlayer::stop(const std::string &name) {
    for (const Playing &playing : _playing)
        if (playing.name == hashName(name))
            _mixer.stop(playing.handle);
}

bool SoundPlayer::isPlaying(PlayId id) const {
    return std::any_of(_delayed.begin(), _delayed.end(), [id](const Request &r) { return r.id == id; }) ||
           std::any_of(_playing.begin(), _playing.end(),
                       [this, id](const Playing &p) { return p.id == id && _mixer.isPlaying(p.handle); });
}

bool SoundPlayer::isPlaying(const std::string &name) const {
    return std::any_of(_playing.begin(), _playing.end(), [this, hashed = hashName(name)](const Playing &playing) {
        return playing.name == hashed && _mixer.isPlaying(playing.handle);
    });
}

void SoundPlayer::move(PlayId id, const SoundPlace &place) {
    for (Playing &playing : _playing)
        if (playing.id == id)
            playing.place = place;
    for (Request &request : _delayed)
        if (request.id == id)
            request.place = place;
}

void SoundPlayer::tune(PlayId id, float gain, float pitch) {
    for (Playing &playing : _playing)
        if (playing.id == id) {
            playing.ownGain = gain;
            playing.ownPitch = pitch;
        }
}

void SoundPlayer::setInput(PlayId id, const std::string &input, float value) {
    if (isPlaying(id))
        _inputs[id][hashName(input)] = value;
}

void SoundPlayer::fade(PlayId id, float from, float gain, float seconds) {
    if (isPlaying(id))
        _fades[id].start(from, gain, seconds);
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
                if (isStream(*playing.sound) && playing.sound->stream == pack.name)
                    _mixer.stop(playing.handle);
}

void SoundPlayer::setMusic(const std::string &name) {
    const uint32_t wanted = name.empty() ? 0 : hashName(name);
    if (wanted == _music)
        return;
    if (const Sound *before = _settings.sound(_music))
        for (const Playing &playing : _playing)
            if (isStream(*playing.sound) && playing.sound->stream == before->stream)
                _mixer.stop(playing.handle);
    _music = wanted;
    _musicPause = 0;
    if (_music)
        play(_music);
}

bool SoundPlayer::isMusic(const std::string &name) const {
    return _music != 0 && _music == hashName(name);
}

void SoundPlayer::fadeBus(const std::string &name, float gain, float seconds, float from) {
    if (!_settings.bus(hashName(name)))
        return;
    Fade &fade = _buses[hashName(name)].fade;
    fade.start(from < 0 ? fade.now : from, gain, seconds);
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
        const SoundSettings::Bus *bus = _settings.bus(name);
        if (bus)
            gain *= bus->gain;
        if (const auto state = _buses.find(name); state != _buses.end())
            gain *= state->second.volume * state->second.fade.now;
        if (name == rootBus())
            break;
        // A bus whose parent isn't there goes straight to the last.
        name = bus && _settings.bus(bus->parent) ? bus->parent : rootBus();
    }
    return gain;
}

float SoundPlayer::busGain(const std::string &bus) const {
    return _enabled ? gainOf(hashName(bus)) : 0;
}

void SoundPlayer::setEnabled(bool on) {
    _enabled = on;
}

void SoundPlayer::updateBuses(float seconds) {
    // Speech makes the rest quieter (0x5ddcc0): the bus it does it to fades
    // as the scripts would fade it.
    for (const auto &[name, bus] : _settings.buses()) {
        if (!bus.quietens)
            continue;
        const bool sounding = std::any_of(_playing.begin(), _playing.end(),
                                          [name = name](const Playing &p) { return p.sound->bus == name; });
        if (std::exchange(_buses[name].sounding, sounding) == sounding)
            continue;
        Fade &fade = _buses[bus.quietens].fade;
        fade.start(fade.now, sounding ? 1 - bus.quieter : 1, sounding ? bus.leadIn : bus.leadOut);
    }
    for (auto &[name, bus] : _buses)
        bus.fade.update(seconds);
    for (auto &[id, fade] : _fades)
        fade.update(seconds);
}

void SoundPlayer::updateWaiting(float seconds) {
    std::vector<Request> due;
    for (Request &request : _delayed)
        if ((request.seconds -= seconds) <= 0)
            due.push_back(request);
    std::erase_if(_delayed, [](const Request &r) { return r.seconds <= 0; });
    for (const Request &request : due)
        playNow(request, 1);

    std::stable_sort(_queue.begin(), _queue.end(), [this](const Request &a, const Request &b) {
        return rankOf(*_settings.sound(a.name), 1) > rankOf(*_settings.sound(b.name), 1);
    });
    for (size_t i = 0; i < _queue.size();) {
        const uint32_t stream = _settings.sound(_queue[i].name)->stream;
        if (streamsPlaying(stream) >= streamsOpen(stream)) {
            ++i;
            continue;
        }
        playNow(_queue[i], 0);
        _queue.erase(_queue.begin() + std::ptrdiff_t(i));
    }

    for (Waiting &waiting : _waiting) {
        if (waiting.name.empty())
            continue;
        waiting.seconds -= seconds;
        if (waiting.seconds > 0)
            continue;
        play(waiting.name);
        waiting = {};
    }
}

void SoundPlayer::updateMusic(float seconds) {
    const Sound *music = _settings.sound(_music);
    if (!music || streamsPlaying(music->stream) > 0)
        return;
    _musicPause += seconds;
    if (_musicPause < _musicInterval)
        return;
    _musicPause = 0;
    play(_music);
}

void SoundPlayer::update(float seconds) {
    _now += double(seconds);
    std::erase_if(_playing, [this](const Playing &p) { return !_mixer.isPlaying(p.handle); });
    const auto over = [this](const auto &item) { return !isPlaying(item.first); };
    std::erase_if(_inputs, over);
    std::erase_if(_fades, over);
    updateWaiting(seconds);
    updateMusic(seconds);
    updateBuses(seconds);
    for (Playing &playing : _playing)
        place(playing);
    rank();
}

} // namespace reluva::zero
