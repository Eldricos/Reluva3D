// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/sounds.h"

#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace reluva::phoenixvr {

namespace {

// The name a sound is known by: the game's in upper case (0x43ce4e), so any case matches.
std::string key(const std::string &file) {
    std::string k = fs::toLower(file);
    std::replace(k.begin(), k.end(), '\\', '/');
    return k;
}

} // namespace

Error Sounds::play(const std::string &file, int loops, audio::SoundType type, int volume) {
    // A free channel, else the one playing longest (0x43cd7b to 0x43ce07).
    Channel *channel = nullptr;
    for (Channel &c : _channels)
        if (!isPlaying(c)) {
            channel = &c;
            break;
        }
    if (!channel)
        channel = &*std::min_element(_channels.begin(), _channels.end(),
                                     [](const Channel &a, const Channel &b) { return a.started < b.started; });
    return start(*channel, file, loops, type, volume);
}

void Sounds::stop(const std::string &file) {
    const std::string k = key(file);
    Channel *longest = nullptr;
    for (Channel &c : _channels)
        if (c.used && c.name == k && (!longest || c.started < longest->started))
            longest = &c;
    if (longest)
        halt(*longest);
}

void Sounds::stopAll() {
    for (Channel &c : _channels)
        halt(c);
}

Error Sounds::playMusic(const std::string &file, int loops, int volume) {
    return start(_music, file, loops, audio::SoundType::kMusic, volume);
}

void Sounds::stopMusic() {
    halt(_music);
}

int Sounds::playing(const std::string &file) const {
    const std::string k = key(file);
    return int(std::count_if(_channels.begin(), _channels.end(),
                             [&](const Channel &c) { return c.name == k && isPlaying(c); }));
}

Error Sounds::start(Channel &channel, const std::string &file, int loops, audio::SoundType type, int volume) {
    halt(channel);
    const std::string k = key(file);
    std::shared_ptr<const audio::Sound> &sound = _decoded[k];
    if (!sound) {
        const auto path = fs::findFile(_folder, k);
        std::vector<uint8_t> data;
        if (!path || !readFile(*path, data)) {
            _decoded.erase(k);
            return Error::fail("Couldn't read " + file);
        }
        auto decoded = std::make_shared<audio::Sound>();
        if (Error err = audio::decodeWav(data, *decoded)) {
            _decoded.erase(k);
            return Error::fail(file + ": " + err.message);
        }
        sound = std::move(decoded);
    }
    channel.name = k;
    channel.started = ++_started;
    _startedFiles.push_back((&channel == &_music ? "music " : "sound ") + k);
    channel.used = true;
    channel.playsLeft = std::max(loops - 1, 0);
    channel.sound = sound;
    channel.type = type;
    channel.volume = volume;
    if (_mixer)
        channel.handle = _mixer->play(sound, type, volume, 0, loops == 0);
    return Error::success();
}

void Sounds::step() {
    // The music's channel is counted with the sounds' (0x43cbe1: 128 channels).
    auto again = [this](Channel &c) {
        if (!c.used || c.playsLeft == 0 || !_mixer || _mixer->isPlaying(c.handle))
            return;
        c.playsLeft--;
        c.handle = _mixer->play(c.sound, c.type, c.volume, 0, false);
    };
    for (Channel &c : _channels)
        again(c);
    again(_music);
}

std::vector<std::string> Sounds::takeStarted() {
    return std::exchange(_startedFiles, {});
}

void Sounds::halt(Channel &channel) {
    if (channel.used && _mixer)
        _mixer->stop(channel.handle);
    channel = Channel{};
}

bool Sounds::isPlaying(const Channel &channel) const {
    return channel.used && (!_mixer || _mixer->isPlaying(channel.handle));
}

} // namespace reluva::phoenixvr
