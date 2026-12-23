// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/wave_playback.h"

#include "common/bytes.h"

#include <algorithm>
#include <utility>

namespace reluva::x86 {

bool WavePlayback::Format::playable() const {
    return tag == 1 && channels >= 1 && channels <= 2 && (bits == 8 || bits == 16) && rate && rate <= 192000 &&
           blockAlign == channels * (bits / 8);
}

WavePlayback::WavePlayback(audio::Mixer &mixer, const Format &format, uint32_t volume)
    : _mixer(mixer), _format(format), _volume(volume) {
    start();
}

WavePlayback::~WavePlayback() {
    _mixer.stop(_output);
}

void WavePlayback::start() {
    _queue = std::make_shared<audio::SoundQueue>();
    _output = _mixer.playOutput(_queue, audio::SoundType::kEffects);
    setVolume(_volume);
}

bool WavePlayback::write(uint32_t header, std::span<const uint8_t> data, uint32_t flags, uint32_t loops) {
    if (data.empty() || data.size() % size_t(_format.blockAlign))
        return false;
    auto sound = std::make_shared<audio::Sound>();
    sound->rate = int(_format.rate);
    sound->channels = _format.channels;
    sound->sourceBits = _format.bits;
    sound->samples.resize(data.size() / size_t(_format.bits / 8));
    for (size_t i = 0; i < sound->samples.size(); ++i)
        sound->samples[i] =
            _format.bits == 16 ? int16_t(readLE16(data.data() + i * 2)) : int16_t((int(data[i]) - 128) * 256);
    if (flags & kBeginLoop && !_loop) {
        _loop = std::move(sound);
        _loopCount = std::max(1u, loops);
    } else if (_loop) {
        _loop->samples.insert(_loop->samples.end(), sound->samples.begin(), sound->samples.end());
    } else {
        _pending.push_back({header});
        _queue->push(std::move(sound), 0);
        return true;
    }
    _loopHeaders.push_back(header);
    if (flags & kEndLoop) {
        _pending.push_back(std::exchange(_loopHeaders, {}));
        _queue->push(std::exchange(_loop, nullptr), 0, _loopCount - 1);
    }
    return true;
}

bool WavePlayback::hasFinished() const {
    return !_pending.empty() && _pending.size() > _queue->queued();
}

std::vector<uint32_t> WavePlayback::finished() {
    std::vector<uint32_t> headers;
    for (const size_t queued = _queue->queued(); _pending.size() > queued; _pending.pop_front())
        headers.insert(headers.end(), _pending.front().begin(), _pending.front().end());
    return headers;
}

std::vector<uint32_t> WavePlayback::reset() {
    _mixer.stop(_output);
    start();
    std::vector<uint32_t> headers;
    for (const std::vector<uint32_t> &each : std::exchange(_pending, {}))
        headers.insert(headers.end(), each.begin(), each.end());
    headers.insert(headers.end(), _loopHeaders.begin(), _loopHeaders.end());
    _loopHeaders.clear();
    _loop = nullptr;
    return headers;
}

void WavePlayback::setVolume(uint32_t volume) {
    _volume = volume;
    const int left = int(volume & 0xffff);
    const int right = int(volume >> 16);
    const int peak = std::max(left, right);
    _mixer.setVolume(_output, peak * audio::kMaxVolume / 65535);
    _mixer.setPan(_output, peak ? (right - left) * audio::kMaxPan / peak : 0);
}

uint32_t WavePlayback::position(uint32_t &kind) const {
    constexpr uint32_t kMs = 1;
    constexpr uint32_t kSamples = 2;
    constexpr uint32_t kBytes = 4;
    const auto frames = uint64_t(_queue->played());
    if (kind == kMs)
        return uint32_t(frames * 1000 / _format.rate);
    if (kind == kSamples)
        return uint32_t(frames);
    kind = kBytes;
    return uint32_t(frames * uint64_t(_format.blockAlign));
}

} // namespace reluva::x86
