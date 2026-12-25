// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/wave_playback.h"

#include "audio/adpcm.h"
#include "audio/wav.h"
#include "common/bytes.h"

#include <algorithm>
#include <utility>

namespace reluva::x86 {

bool WavePlayback::Format::playable() const {
    return tag == 1 && channels >= 1 && channels <= 2 && (bits == 8 || bits == 16) && rate && rate <= 192000 &&
           blockAlign == channels * (bits / 8);
}

bool WavePlayback::Format::decodable(bool mp3) const {
    if (channels < 1 || channels > 2 || !rate || rate > 192000)
        return false;
    const auto align = size_t(blockAlign);
    if (tag == audio::kWaveMSADPCM || tag == audio::kWaveIMAADPCM)
        return bits == 4 && (tag == audio::kWaveMSADPCM ? audio::msAdpcmBlockFrames(channels, align)
                                                        : audio::imaBlockFrames(channels, align)) > 1;
    return mp3 && tag == audio::kWaveMpegLayer3 && audio::isMpegRate(int(rate)) && bytesPerSecond;
}

WavePlayback::WavePlayback(audio::Mixer &mixer, const Format &format, uint32_t volume)
    : _mixer(mixer), _format(format), _volume(volume) {
    if (format.tag == audio::kWaveMpegLayer3)
        _mp3 = std::make_unique<audio::Mp3Stream>();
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

// A buffer of a compressed format: ADPCM's blocks each stand alone, and
// what's left of MP3's last frame waits for the next buffer.
std::vector<int16_t> WavePlayback::decode(std::span<const uint8_t> data) {
    if (!_mp3) {
        audio::WavFormat format{_format.tag,  _format.channels,    int(_format.rate), size_t(_format.blockAlign),
                                _format.bits, _format.coefficients};
        audio::Sound sound;
        // A damaged block ends it; what's before it is as good as any.
        (void)audio::decodeWavData(format, data, 0, sound);
        return std::move(sound.samples);
    }
    std::vector<int16_t> samples;
    _mp3->feed(data, samples);
    if (_mp3->channels() == _format.channels || samples.empty())
        return samples;
    // Frames of the other number of channels than the format says.
    std::vector<int16_t> out;
    if (_format.channels == 2) {
        for (const int16_t s : samples)
            out.insert(out.end(), {s, s});
    } else {
        for (size_t i = 0; i + 1 < samples.size(); i += 2)
            out.push_back(int16_t((samples[i] + samples[i + 1]) / 2));
    }
    return out;
}

bool WavePlayback::write(uint32_t header, std::span<const uint8_t> data, uint32_t flags, uint32_t loops) {
    const bool pcm = _format.tag == audio::kWavePCM;
    if (data.empty() || (pcm && data.size() % size_t(_format.blockAlign)))
        return false;
    auto sound = std::make_shared<audio::Sound>();
    sound->rate = int(_format.rate);
    sound->channels = _format.channels;
    sound->sourceBits = pcm ? _format.bits : 16;
    if (pcm) {
        sound->samples.resize(data.size() / size_t(_format.bits / 8));
        for (size_t i = 0; i < sound->samples.size(); ++i)
            sound->samples[i] =
                _format.bits == 16 ? int16_t(readLE16(data.data() + i * 2)) : int16_t((int(data[i]) - 128) * 256);
    } else {
        sound->samples = decode(data);
    }
    _pending.push_back(header);
    const bool begins = flags & kBeginLoop && _held.empty();
    const bool ends = (flags & kEndLoop) != 0;
    _held.push_back({std::move(sound), {begins, ends, std::max(1u, loops)}});
    if (_held.front().loop.begins && !ends)
        return true;
    for (Held &held : _held)
        _queue->push(std::move(held.sound), 0, held.loop);
    _held.clear();
    return true;
}

bool WavePlayback::hasFinished() const {
    return _pending.size() > _queue->queued() + _held.size();
}

std::vector<uint32_t> WavePlayback::finished() {
    std::vector<uint32_t> headers;
    for (const size_t queued = _queue->queued() + _held.size(); _pending.size() > queued; _pending.pop_front())
        headers.push_back(_pending.front());
    return headers;
}

std::vector<uint32_t> WavePlayback::reset() {
    _mixer.stop(_output);
    _held.clear();
    if (_mp3)
        _mp3->reset();
    start();
    const std::deque<uint32_t> pending = std::exchange(_pending, {});
    return {pending.begin(), pending.end()};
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
    const uint64_t frames = _queue->played();
    if (kind == kMs)
        return uint32_t(frames * 1000 / _format.rate);
    if (kind == kSamples)
        return uint32_t(frames);
    kind = kBytes;
    if (_format.tag != audio::kWavePCM)
        return uint32_t(frames * _format.bytesPerSecond / _format.rate);
    return uint32_t(frames * uint64_t(_format.blockAlign));
}

} // namespace reluva::x86
