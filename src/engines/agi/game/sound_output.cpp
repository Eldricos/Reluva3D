// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/agi/game/sound_output.h"

#include <algorithm>
#include <utility>

namespace reluva::agi {

void SoundOutput::play(std::shared_ptr<const Sound> sound) {
    const std::scoped_lock lock(_mutex);
    _player.stop(*this);
    _player.start(std::move(sound));
    _played = 0;
}

void SoundOutput::stop() {
    const std::scoped_lock lock(_mutex);
    _player.stop(*this);
}

void SoundOutput::setQuieter(uint8_t steps) {
    const std::scoped_lock lock(_mutex);
    _quieter = steps;
}

bool SoundOutput::playing() const {
    const std::scoped_lock lock(_mutex);
    return _player.playing();
}

uint32_t SoundOutput::played() const {
    const std::scoped_lock lock(_mutex);
    return _played;
}

void SoundOutput::read(int16_t *out, int frames, int rate) {
    // The original sets the PC's timer to run out every so many of its ticks, 60 times a second (0x8370).
    constexpr int64_t kStep = 19886;
    constexpr int64_t kFrame = audio::PcSpeaker::kClock;
    const std::scoped_lock lock(_mutex);
    _mono.resize(size_t(frames));
    for (int done = 0; done < frames;) {
        if (_untilStep <= 0) {
            _player.step(_quieter, *this);
            ++_played;
            _untilStep += kStep * rate;
        }
        const int count = int(std::min<int64_t>(frames - done, (_untilStep + kFrame - 1) / kFrame));
        if (_player.device() == SoundDevice::kTandy)
            _chip.render(&_mono[size_t(done)], count, rate);
        else
            _speaker.render(&_mono[size_t(done)], count, rate);
        _untilStep -= count * kFrame;
        done += count;
    }
    for (const int16_t sample : _mono) {
        *out++ = sample;
        *out++ = sample;
    }
}

audio::Sound renderSound(std::shared_ptr<const Sound> sound, SoundDevice device, int rate) {
    constexpr int kFrames = 256;
    SoundOutput output(device);
    output.play(std::move(sound));
    audio::Sound heard;
    heard.rate = rate;
    heard.channels = 1;
    std::array<int16_t, 2 * kFrames> pairs{};
    while (output.playing()) {
        output.read(pairs.data(), kFrames, rate);
        for (size_t i = 0; i < pairs.size(); i += 2)
            heard.samples.push_back(pairs[i]);
    }
    return heard;
}

} // namespace reluva::agi
