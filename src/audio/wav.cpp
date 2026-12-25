// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/wav.h"

#include "audio/adpcm.h"
#include "audio/ima.h"
#include "audio/mp3.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

namespace reluva::audio {

namespace {

uint16_t u16(std::span<const uint8_t> d, size_t o) {
    return uint16_t(d[o] | d[o + 1] << 8);
}
uint32_t u32(std::span<const uint8_t> d, size_t o) {
    return uint32_t(u16(d, o)) | uint32_t(u16(d, o + 2)) << 16;
}

} // namespace

int16_t decodeALaw(uint8_t value) {
    // Every other bit is stored inverted.
    const int v = value ^ 0x55;
    const int exponent = (v >> 4) & 7;
    int magnitude = ((v & 15) << 4) + 8;
    if (exponent)
        magnitude = (magnitude + 0x100) << (exponent - 1);
    return int16_t(v & 0x80 ? magnitude : -magnitude);
}

int16_t decodeMuLaw(uint8_t value) {
    constexpr int kBias = 0x84;
    const int v = uint8_t(~value);
    const int magnitude = ((((v & 15) << 3) + kBias) << ((v >> 4) & 7)) - kBias;
    return int16_t(v & 0x80 ? -magnitude : magnitude);
}

Error readWavFormat(std::span<const uint8_t> d, WavFormat &out) {
    out = WavFormat{};
    if (d.size() < 16)
        return Error::fail("WAVE file without a format chunk");
    out.tag = u16(d, 0);
    out.channels = u16(d, 2);
    out.rate = int(u32(d, 4));
    out.blockAlign = u16(d, 12);
    out.bits = u16(d, 14);
    // After its size word: frames to a block, then the pairs, counted.
    if (out.tag == kWaveMSADPCM && d.size() >= 22)
        for (size_t i = 0; i < size_t(u16(d, 20)) * 2 && 22 + i * 2 + 2 <= d.size(); ++i)
            out.coefficients.push_back(int16_t(u16(d, 22 + i * 2)));
    if (out.channels < 1 || out.channels > 2 || out.rate <= 0)
        return Error::fail("WAVE file with " + std::to_string(out.channels) + " channels at " +
                           std::to_string(out.rate) + " Hz");
    return Error::success();
}

Error decodeWavData(const WavFormat &f, std::span<const uint8_t> d, size_t frameLimit, Sound &out) {
    out = Sound{};
    if (f.channels < 1 || f.channels > 2 || f.rate <= 0)
        return Error::fail("sound with " + std::to_string(f.channels) + " channels at " + std::to_string(f.rate) +
                           " Hz");
    out.format = f.tag;
    out.channels = f.channels;
    out.rate = f.rate;
    if (f.tag == kWavePCM && f.bits == 16) {
        for (size_t i = 0; i + 1 < d.size(); i += 2)
            out.samples.push_back(int16_t(u16(d, i)));
    } else if (f.tag == kWavePCM && f.bits == 8) {
        out.sourceBits = 8;
        for (const uint8_t v : d)
            out.samples.push_back(int16_t((int(v) - 128) << 8));
    } else if ((f.tag == kWaveALaw || f.tag == kWaveMuLaw) && f.bits == 8) {
        for (const uint8_t v : d)
            out.samples.push_back(f.tag == kWaveALaw ? decodeALaw(v) : decodeMuLaw(v));
    } else if (f.tag == kWaveIMAADPCM && f.bits == 4) {
        return decodeImaAdpcm(d.data(), d.size(), f.channels, f.rate, f.blockAlign, frameLimit, out);
    } else if (f.tag == kWaveMSADPCM && f.bits == 4) {
        std::vector<AdpcmPredictor> predictors;
        for (size_t i = 0; i + 1 < f.coefficients.size(); i += 2)
            predictors.emplace_back(f.coefficients[i], f.coefficients[i + 1]);
        return decodeMsAdpcm(d.data(), d.size(), f.channels, f.rate, f.blockAlign, frameLimit,
                             predictors.empty() ? msAdpcmPredictors() : predictors, out);
    } else if (f.tag == kWaveMpegLayer3) {
        // The frames say their own rate and channels; a file that says
        // others than they do is refused.
        if (Error err = decodeMp3({d.begin(), d.end()}, out))
            return err;
        if (out.rate != f.rate || out.channels != f.channels)
            return Error::fail("MP3 of " + std::to_string(out.rate) + " Hz in a WAVE file of " +
                               std::to_string(f.rate) + " Hz");
        // At most as many frames as "fact" says the file holds.
        if (frameLimit && out.frames() > frameLimit)
            out.samples.resize(frameLimit * size_t(out.channels));
    } else {
        return Error::fail("WAVE format " + std::to_string(f.tag) + " with " + std::to_string(f.bits) +
                           " bits isn't supported");
    }
    return Error::success();
}

int wavFormatTag(std::span<const uint8_t> d) {
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0)
        return 0;
    for (size_t p = 12; p + 8 <= d.size();) {
        const size_t size = u32(d, p + 4);
        if (std::memcmp(d.data() + p, "fmt ", 4) == 0)
            return size >= 2 && p + 10 <= d.size() ? u16(d, p + 8) : 0;
        p += 8 + size + (size & 1);
    }
    return 0;
}

Error decodeWav(const std::vector<uint8_t> &d, Sound &out) {
    out = Sound{};
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0)
        return Error::fail("not a RIFF WAVE file");
    size_t fmt = 0;
    size_t fmtSize = 0;
    size_t data = 0;
    size_t dataSize = 0;
    uint32_t factFrames = 0;
    for (size_t p = 12; p + 8 <= d.size();) {
        const size_t size = u32(d, p + 4);
        const size_t body = p + 8;
        const size_t avail = std::min(size, d.size() - body);
        if (std::memcmp(d.data() + p, "fmt ", 4) == 0)
            fmt = body, fmtSize = avail;
        else if (std::memcmp(d.data() + p, "data", 4) == 0)
            data = body, dataSize = avail;
        else if (std::memcmp(d.data() + p, "fact", 4) == 0 && avail >= 4)
            factFrames = u32(d, body);
        else if (std::memcmp(d.data() + p, "smpl", 4) == 0 && avail >= 36 + 24 && u32(d, body + 28) > 0) {
            // The first loop: its start and its last frame (inclusive).
            out.loopStart = u32(d, body + 36 + 8);
            out.loopEnd = size_t(u32(d, body + 36 + 12)) + 1;
        }
        p = body + size + (size & 1);
    }
    WavFormat format;
    if (Error err = readWavFormat(std::span(d).subspan(fmt, fmtSize), format))
        return err;
    if (!data)
        return Error::fail("WAVE file without sound data");
    const size_t loopStart = out.loopStart;
    const size_t loopEnd = out.loopEnd;
    if (Error err = decodeWavData(format, std::span(d).subspan(data, dataSize), factFrames, out))
        return err;
    out.loopStart = loopStart;
    out.loopEnd = loopEnd;
    if (out.loopEnd > out.frames() || out.loopStart >= out.loopEnd)
        out.loopStart = out.loopEnd = 0;
    return Error::success();
}

std::vector<int16_t> decodeAppleIma(std::span<const uint8_t> data, int channels) {
    const size_t width = size_t(std::max(1, channels));
    const size_t packets = data.size() / kAppleImaBytes / width * width;
    std::vector<int16_t> out(packets * kAppleImaFrames);
    std::vector<ImaChannel> state(width);
    for (size_t packet = 0; packet < packets; ++packet) {
        const uint8_t *p = &data[packet * kAppleImaBytes];
        // The top 9 bits of the sample before, and the step's index. A
        // channel that got there already has the sample whole, and keeps it.
        ImaChannel &ch = state[packet % width];
        const int start = int16_t(p[0] << 8 | (p[1] & 0x80));
        const int index = std::min(p[1] & 0x7f, 88);
        if (index != ch.index || std::abs(start - ch.sample) > 0x7f)
            ch = {start, index};
        int16_t *to = &out[packet / width * width * kAppleImaFrames + packet % width];
        for (size_t i = 0; i < kAppleImaFrames; ++i, to += width) {
            const uint8_t codes = p[2 + i / 2];
            *to = ch.decode(i % 2 ? codes >> 4 : codes & 15);
        }
    }
    return out;
}

std::vector<uint8_t> encodePcmWav(const Sound &s) {
    std::vector<uint8_t> b;
    auto put16 = [&](uint32_t v) {
        b.push_back(uint8_t(v));
        b.push_back(uint8_t(v >> 8));
    };
    auto put32 = [&](uint32_t v) {
        put16(v & 0xffff);
        put16(v >> 16);
    };
    const uint32_t bytes = uint32_t(s.samples.size() * 2);
    b.insert(b.end(), {'R', 'I', 'F', 'F'});
    put32(36 + bytes);
    b.insert(b.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    put32(16);
    put16(1);
    put16(uint32_t(s.channels));
    put32(uint32_t(s.rate));
    // (Unsigned: a rate read from a damaged file can't overflow it.)
    put32(uint32_t(s.rate) * uint32_t(s.channels) * 2);
    put16(uint32_t(s.channels) * 2);
    put16(16);
    b.insert(b.end(), {'d', 'a', 't', 'a'});
    put32(bytes);
    for (int16_t v : s.samples)
        put16(uint16_t(v));
    return b;
}

} // namespace reluva::audio
