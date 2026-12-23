// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/wav.h"

#include "audio/adpcm.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>

namespace reluva::audio {

namespace {

uint16_t u16(const std::vector<uint8_t> &d, size_t o) {
    return uint16_t(d[o] | d[o + 1] << 8);
}
uint32_t u32(const std::vector<uint8_t> &d, size_t o) {
    return uint32_t(u16(d, o)) | uint32_t(u16(d, o + 2)) << 16;
}

} // namespace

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
    if (!fmt || fmtSize < 16)
        return Error::fail("WAVE file without a format chunk");
    if (!data)
        return Error::fail("WAVE file without sound data");
    out.format = u16(d, fmt);
    out.channels = u16(d, fmt + 2);
    out.rate = int(u32(d, fmt + 4));
    const size_t blockAlign = u16(d, fmt + 12);
    const int bits = u16(d, fmt + 14);
    if (out.channels < 1 || out.channels > 2 || out.rate <= 0)
        return Error::fail("WAVE file with " + std::to_string(out.channels) + " channels at " +
                           std::to_string(out.rate) + " Hz");
    Sound part;
    if (out.format == 1 && bits == 16) {
        for (size_t i = 0; i + 1 < dataSize; i += 2)
            out.samples.push_back(int16_t(u16(d, data + i)));
    } else if (out.format == 1 && bits == 8) {
        out.sourceBits = 8;
        for (size_t i = 0; i < dataSize; ++i)
            out.samples.push_back(int16_t((int(d[data + i]) - 128) << 8));
    } else if (out.format == 0x11 && bits == 4) {
        if (Error err = decodeImaAdpcm(d.data() + data, dataSize, out.channels, out.rate, blockAlign, factFrames, part))
            return err;
        out.samples = std::move(part.samples);
    } else if (out.format == 2 && bits == 4) {
        // After the size of what follows: samples a block, how many predictors, and those.
        std::vector<AdpcmPredictor> predictors;
        const size_t count = fmtSize >= 22 ? u16(d, fmt + 20) : 0;
        for (size_t i = 0; i < count && 26 + 4 * i <= fmtSize; ++i)
            predictors.emplace_back(int16_t(u16(d, fmt + 22 + 4 * i)), int16_t(u16(d, fmt + 24 + 4 * i)));
        if (Error err = decodeMsAdpcm(d.data() + data, dataSize, out.channels, out.rate, blockAlign, factFrames,
                                      predictors.empty() ? msAdpcmPredictors() : predictors, part))
            return err;
        out.samples = std::move(part.samples);
    } else {
        return Error::fail("WAVE format " + std::to_string(out.format) + " with " + std::to_string(bits) +
                           " bits isn't supported");
    }
    if (out.loopEnd > out.frames() || out.loopStart >= out.loopEnd)
        out.loopStart = out.loopEnd = 0;
    return Error::success();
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
    put32(uint32_t(s.rate * s.channels * 2));
    put16(uint32_t(s.channels * 2));
    put16(16);
    b.insert(b.end(), {'d', 'a', 't', 'a'});
    put32(bytes);
    for (int16_t v : s.samples)
        put16(uint16_t(v));
    return b;
}

} // namespace reluva::audio
