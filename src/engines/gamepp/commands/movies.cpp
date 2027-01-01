// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/movies.h"

#include "common/log.h"
#include "engines/gamepp/commands/settings.h"

#include <algorithm>
#include <array>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kSmush = 0x335;
constexpr const char *kExtension = ".znm"; // (0x5d5780)

constexpr uint64_t kMicrosASecond = 1000000;
constexpr uint64_t kMicrosAStep =
    kMicrosASecond / uint64_t(ScriptMachine::kFramesASecond) / uint64_t(ScriptMachine::kStepsAFrame);

} // namespace

MovieCommands::MovieCommands(ScriptMachine &machine, Read read, const SettingsCommands &settings)
    : _read(std::move(read)), _settings(settings) {
    enum : uint32_t { kPlay = 0xa, kStop = 0x14, kIsPlaying = 0x1e, kSetGuard = 0x28 };
    machine.setCommand(kSmush, kPlay, [this](ScriptCall &c) { play(c.string(0)); });
    machine.setCommand(kSmush, kStop, [this](ScriptCall &) { stop(); });
    machine.setCommand(kSmush, kIsPlaying, [this](ScriptCall &c) { *c.at(0) = isPlaying(); });
    machine.setCommand(kSmush, kSetGuard, [this](ScriptCall &c) { _guard = c.number(0); });
}

void MovieCommands::setMixer(audio::Mixer *mixer) {
    if (_mixer)
        _mixer->stop(_handle);
    _handle = audio::kNoSound;
    _sound.reset();
    _mixer = mixer;
}

void MovieCommands::play(const std::string &name) {
    stop();
    if (!_isShown)
        return;
    std::vector<uint8_t> data;
    auto movie = std::make_unique<sanm::Decoder>();
    Error err = _read(name + kExtension, data);
    if (!err)
        err = movie->load(std::move(data));
    // Without it the game goes on, as the program does (0x68cef0).
    if (err)
        return log::warning("%s%s: %s", name.c_str(), kExtension, err.message.c_str());
    _movie = std::move(movie);
    _micros = 0;
    _queued = 0;
    if (_mixer && _movie->hasAudio()) {
        _sound = std::make_shared<audio::QueuingStream>(_movie->audioRate(), _movie->audioStereo());
        // The loudest of the three (0x68d190).
        const float volume = std::max({_settings.volume(SettingsCommands::kEffectsVolume),
                                       _settings.volume(SettingsCommands::kSpeechVolume),
                                       _settings.volume(SettingsCommands::kMusicVolume)});
        nextFrame();
        _handle = _mixer->play(_sound, audio::SoundType::kMusic, int(volume * audio::kMaxVolume));
    } else {
        nextFrame();
    }
}

void MovieCommands::stop() {
    setMixer(_mixer);
    _movie.reset();
    _picture.reset();
}

void MovieCommands::nextFrame() {
    if (Error err = _movie->decodeNextFrame())
        log::warning("The movie's frame %d: %s", _movie->currentFrame(), err.message.c_str());
    const std::vector<int16_t> sound = _movie->takeAudio();
    if (_sound) {
        _sound->queue(sound);
        _queued += sound.size();
    }
    const Surface &from = _movie->surface();
    image::Image picture{from.w, from.h, from.pixels};
    // (0x68c170)
    constexpr float kHalfAHundredth = 0.005f;
    const size_t row = size_t(from.w) * 4;
    const auto guard =
        ptrdiff_t(std::clamp(int(float(from.h) * _guard * kHalfAHundredth), 0, from.h / 2)) * ptrdiff_t(row);
    constexpr std::array<uint8_t, 4> kBlack = {0, 0, 0, 255};
    const auto blacken = [&](auto first, auto last) {
        for (; first != last; first += 4)
            std::copy(kBlack.begin(), kBlack.end(), first);
    };
    blacken(picture.rgba.begin(), picture.rgba.begin() + guard);
    blacken(picture.rgba.end() - guard, picture.rgba.end());
    _picture = std::make_shared<const image::Image>(std::move(picture));
}

void MovieCommands::step() {
    if (!_movie)
        return;
    _micros += kMicrosAStep;
    // The picture follows the sound, as long as there is some.
    if (const size_t left = _sound ? _sound->queued() : 0; left > 0) {
        const uint64_t played = (_queued - left) / (_sound->stereo() ? 2 : 1);
        _micros = played * kMicrosASecond / uint64_t(_sound->rate());
    }
    while (_movie && uint64_t(_movie->currentFrame()) < _micros / _movie->frameMicros()) {
        if (_movie->endOfVideo())
            return stop();
        nextFrame();
    }
}

SceneView MovieCommands::view() const {
    SceneView out{.flat = true, .width = 4, .batches = std::vector<SceneBatch>(1)};
    out.batches[0].picture = _picture;
    constexpr float kRight = 2;
    constexpr float kTop = kRight / Scene::kAspect;
    const auto corner = [&](float x, float y) {
        return SceneVertex{.place = {x * kRight, y * kTop, 0}, .uv = {(1 + x) / 2, (1 - y) / 2}};
    };
    const std::array<SceneVertex, 4> c = {corner(-1, 1), corner(1, 1), corner(1, -1), corner(-1, -1)};
    out.batches[0].vertices = {c[0], c[1], c[2], c[0], c[2], c[3]};
    return out;
}

} // namespace reluva::gamepp
