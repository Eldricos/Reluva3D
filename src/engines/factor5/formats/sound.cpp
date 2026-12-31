// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/sound.h"

#include "audio/gsm.h"
#include "audio/wav.h"
#include "common/bytes.h"
#include "engines/factor5/formats/read.h"

namespace reluva::factor5 {

namespace {

constexpr size_t kChunkHeader = 8;
constexpr uint32_t kListEnd = 0xffffffff;
constexpr uint32_t kClipPlace = 0xffffff;
constexpr size_t kClipHeader = 12;

// Speech's bits: from each big-endian word's lowest up (0x5bd7d3).
class SpeechBits {
public:
    explicit SpeechBits(std::span<const uint8_t> data) : _data(data) {}

    uint32_t take(int count) {
        uint32_t out = 0;
        for (int i = 0; i < count; ++i, ++_at) {
            const size_t byte = (_at / 32) * 4 + 3 - _at % 32 / 8;
            if (byte < _data.size())
                out |= uint32_t(_data[byte] >> _at % 8 & 1) << i;
        }
        return out;
    }
    bool past() const { return _at > _data.size() * 8; }

private:
    std::span<const uint8_t> _data;
    size_t _at = 0;
};

audio::GsmDecoder::Frame takeFrame(SpeechBits &bits) {
    audio::GsmDecoder::Frame frame;
    constexpr std::array<int, 8> kRatioBits = {6, 6, 5, 5, 4, 4, 3, 3};
    for (size_t i = 0; i < kRatioBits.size(); ++i)
        frame.ratios[i] = int(bits.take(kRatioBits[i]));
    for (auto &sub : frame.subframes) {
        sub.lag = int(bits.take(7));
        sub.gain = int(bits.take(2));
        sub.grid = int(bits.take(2));
        sub.peak = int(bits.take(6));
        for (int &pulse : sub.pulses)
            pulse = int(bits.take(3));
    }
    return frame;
}

} // namespace

Error parseFrontEndSound(std::span<const uint8_t> data, audio::Sound &out) {
    out = {};
    if (data.size() < kChunkHeader || readLE32(data.data()) != tagLE('S', 'A', 'U', 'D') ||
        readBE32(&data[4]) != data.size() - kChunkHeader)
        return Error::fail("Not a .SAD sound");
    std::span<const uint8_t> samples;
    for (size_t at = kChunkHeader; at < data.size();) {
        if (!inside(data, at, kChunkHeader) || !inside(data, at + kChunkHeader, readBE32(&data[at + 4])))
            return Error::fail("The .SAD sound is cut short");
        const auto chunk = data.subspan(at + kChunkHeader, readBE32(&data[at + 4]));
        const uint32_t name = readLE32(&data[at]);
        if (name == tagLE('S', 'D', '6', 'M'))
            samples = chunk;
        else if (name == tagLE('S', 'H', 'D', 'R') && chunk.size() >= 2)
            out.rate = readLE16(chunk.data());
        at += kChunkHeader + chunk.size();
    }
    if (samples.empty() || samples.size() % 2 != 0 || out.rate == 0)
        return Error::fail("The .SAD sound is damaged");
    out.channels = 1;
    out.format = audio::kWavePCM;
    out.samples.reserve(samples.size() / 2);
    for (size_t i = 0; i < samples.size(); i += 2) // silence is 0x8000
        out.samples.push_back(int16_t(readLE16(&samples[i]) ^ 0x8000));
    return Error::success();
}

Error parseSampleList(std::span<const uint8_t> data, std::vector<Sample> &out) {
    out.clear();
    for (size_t at = 0; inside(data, at, 4); at += kSampleEntrySize) {
        if (readLE32(&data[at]) == kListEnd)
            return Error::success();
        if (!inside(data, at, kSampleEntrySize))
            break;
        const uint8_t *p = &data[at];
        out.push_back({readLE16(p), readLE32(p + 4), readLE16(p + 8), p[11], readLE32(p + 12), readLE32(p + 16),
                       readLE32(p + 20)});
    }
    return Error::fail("The list of samples has no end");
}

Error readSample(const Sample &sample, std::span<const uint8_t> samples, audio::Sound &out) {
    out = {};
    if (sample.rate == 0 || !inside(samples, sample.offset, uint64_t(sample.frames) * 2) ||
        uint64_t(sample.loopStart) + sample.loopFrames > sample.frames)
        return Error::fail("A sample is damaged");
    out.rate = sample.rate;
    out.channels = 1;
    out.format = audio::kWavePCM;
    for (size_t i = 0; i < sample.frames; ++i)
        out.samples.push_back(readSigned16(&samples[sample.offset + i * 2]));
    if (sample.loopFrames != 0) {
        out.loopStart = sample.loopStart;
        out.loopEnd = size_t(sample.loopStart) + sample.loopFrames;
    }
    return Error::success();
}

Error parseSpeech(std::span<const uint8_t> data, std::vector<SpeechClip> &out) {
    out.clear();
    const Error damaged = Error::fail("The speech is damaged");
    if (data.size() < 4)
        return damaged;
    const uint64_t count = readBE32(data.data());
    if (!inside(data, 4, count * 4))
        return damaged;
    for (size_t i = 0; i < count; ++i) {
        const uint32_t place = readBE32(&data[4 + i * 4]);
        SpeechClip clip;
        clip.offset = place & kClipPlace;
        clip.flagged = (place & ~kClipPlace) != 0;
        if (clip.offset != data.size()) {
            if (!inside(data, clip.offset, kClipHeader))
                return damaged;
            const uint8_t *p = &data[clip.offset];
            if (readLE32(p) != tagLE('M', 'O', 'R', 'T'))
                return damaged;
            clip.frames = readBE16(p + 4);
            clip.rate = readBE16(p + 6);
            clip.size = readBE32(p + 8) * 4;
            if (clip.size < kClipHeader || !inside(data, clip.offset, clip.size))
                return damaged;
        }
        out.push_back(clip);
    }
    return Error::success();
}

Error readSpeech(const SpeechClip &clip, std::span<const uint8_t> data, audio::Sound &out) {
    out = {};
    out.rate = clip.rate;
    out.channels = 1;
    if (clip.size == 0)
        return Error::success();
    SpeechBits bits(data.subspan(clip.offset + kClipHeader, clip.size - kClipHeader));
    audio::GsmDecoder decoder;
    // Frames come in runs (0x5bd7d3): silent ones, which the decoder never
    // hears of, or ones with sound.
    for (int left = clip.frames; left > 0;) {
        const bool silent = bits.take(1) != 0;
        const int run = std::min(int(bits.take(silent ? 4 : 7)) + 1, left);
        left -= run;
        for (int i = 0; i < run; ++i) {
            std::array<int16_t, audio::GsmDecoder::kFrameSamples> samples{};
            if (!silent)
                decoder.decode(takeFrame(bits), samples);
            if (bits.past())
                return Error::fail("The speech clip ends early");
            out.samples.insert(out.samples.end(), samples.begin(), samples.end());
        }
    }
    return Error::success();
}

} // namespace reluva::factor5
