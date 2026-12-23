// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/wav.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>

namespace reluva::audio {

namespace {

uint16_t u16(std::span<const uint8_t> d, size_t o) {
    return uint16_t(d[o] | d[o + 1] << 8);
}
uint32_t u32(std::span<const uint8_t> d, size_t o) {
    return uint32_t(u16(d, o)) | uint32_t(u16(d, o + 2)) << 16;
}

// The IMA ADPCM tables (the published IMA/DVI standard): the quantiser step
// for each of the 89 step indices, and how each code changes the index.
constexpr int16_t kStepTable[89] = {
    7,    8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,   28,
    31,   34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,  118,
    130,  143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,  494,
    544,  598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878, 2066,
    2272, 2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr int kIndexTable[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

struct ImaChannel {
    int sample = 0;
    int index = 0;
    int16_t decode(unsigned code) {
        const int step = kStepTable[index];
        int diff = step >> 3;
        if (code & 4)
            diff += step;
        if (code & 2)
            diff += step >> 1;
        if (code & 1)
            diff += step >> 2;
        sample = std::clamp(code & 8 ? sample - diff : sample + diff, -32768, 32767);
        index = std::clamp(index + kIndexTable[code & 7], 0, 88);
        return int16_t(sample);
    }
};

// Microsoft's IMA ADPCM blocks: per channel a header (s16 first sample, u8
// step index, u8 0); then groups of 4 bytes per channel in turn, each 8
// codes, low nibble first.
Error decodeIma(std::span<const uint8_t> d, int channels, size_t blockAlign, std::vector<int16_t> &out) {
    if (blockAlign < 4 * size_t(channels))
        return Error::fail("ADPCM block of " + std::to_string(blockAlign) + " bytes is too small");
    for (size_t block = 0; block < d.size(); block += blockAlign) {
        const size_t len = std::min(blockAlign, d.size() - block);
        if (len < 4 * size_t(channels))
            break;
        ImaChannel ch[2];
        std::vector<int16_t> frames;
        for (int c = 0; c < channels; ++c) {
            ch[c].sample = int16_t(u16(d, block + 4 * size_t(c)));
            ch[c].index = std::min(int(d[block + 4 * size_t(c) + 2]), 88);
        }
        // The header's sample, then 2 per byte of each channel's codes.
        const size_t blockFrames = 1 + (len - 4 * size_t(channels)) * 2 / size_t(channels);
        frames.resize(blockFrames * size_t(channels));
        for (int c = 0; c < channels; ++c)
            frames[size_t(c)] = int16_t(ch[c].sample);
        size_t p = block + 4 * size_t(channels);
        for (size_t group = 0; p + 4 * size_t(channels) <= block + len; ++group)
            for (int c = 0; c < channels; ++c, p += 4)
                for (size_t k = 0; k < 8; ++k) {
                    const unsigned code = k % 2 ? d[p + k / 2] >> 4 : d[p + k / 2] & 15;
                    const size_t frame = 1 + group * 8 + k;
                    frames[frame * size_t(channels) + size_t(c)] = ch[c].decode(code);
                }
        out.insert(out.end(), frames.begin(), frames.end());
    }
    return Error::success();
}

// How much Microsoft ADPCM's step grows after each code, in 256ths, and the
// seven pairs of coefficients every encoder starts from.
constexpr int kAdaptation[16] = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};
constexpr int16_t kMSCoefficients[] = {256, 0, 512, -256, 0, 0, 192, 64, 240, 0, 460, -208, 392, -232};

struct MSChannel {
    int coefficient1 = 0;
    int coefficient2 = 0;
    int delta = 0;
    int sample1 = 0; // the last, and the one before
    int sample2 = 0;
    int16_t decode(int code) {
        // Wide enough for any coefficients a file may bring.
        const auto predicted = int((int64_t(sample1) * coefficient1 + int64_t(sample2) * coefficient2) / 256);
        const int sample = std::clamp(predicted + (code >= 8 ? code - 16 : code) * delta, -32768, 32767);
        sample2 = sample1;
        sample1 = sample;
        // Bounded so that a damaged file can't overflow it.
        delta = std::clamp(kAdaptation[code] * delta / 256, 16, 0x1fffff);
        return int16_t(sample);
    }
};

// Blocks of a header (for each channel in turn: the pair of coefficients;
// then the steps; then the last samples; then those before them), then a
// code for each channel in turn, high half first.
Error decodeMS(std::span<const uint8_t> d, const WavFormat &f, std::vector<int16_t> &out) {
    const std::span<const int16_t> pairs =
        f.coefficients.empty() ? std::span<const int16_t>(kMSCoefficients) : std::span(f.coefficients);
    const auto channels = size_t(f.channels);
    const size_t header = 7 * channels;
    if (f.blockAlign < header)
        return Error::fail("ADPCM block of " + std::to_string(f.blockAlign) + " bytes is too small");
    for (size_t block = 0; block + header <= d.size(); block += f.blockAlign) {
        const size_t end = std::min(block + f.blockAlign, d.size());
        MSChannel ch[2];
        for (size_t c = 0; c < channels; ++c) {
            const size_t pair = d[block + c];
            if (pair * 2 + 1 >= pairs.size())
                return Error::fail("ADPCM block with coefficients it doesn't have");
            ch[c].coefficient1 = pairs[pair * 2];
            ch[c].coefficient2 = pairs[pair * 2 + 1];
            ch[c].delta = int16_t(u16(d, block + channels + c * 2));
            ch[c].sample1 = int16_t(u16(d, block + channels * 3 + c * 2));
            ch[c].sample2 = int16_t(u16(d, block + channels * 5 + c * 2));
        }
        for (size_t c = 0; c < channels; ++c)
            out.push_back(int16_t(ch[c].sample2));
        for (size_t c = 0; c < channels; ++c)
            out.push_back(int16_t(ch[c].sample1));
        for (size_t p = block + header; p < end; ++p) {
            out.push_back(ch[0].decode(d[p] >> 4));
            out.push_back(ch[channels - 1].decode(d[p] & 15));
        }
    }
    return Error::success();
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
    bool compressed = false;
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
        compressed = true;
        if (Error err = decodeIma(d, f.channels, f.blockAlign, out.samples))
            return err;
    } else if (f.tag == kWaveMSADPCM && f.bits == 4) {
        compressed = true;
        if (Error err = decodeMS(d, f, out.samples))
            return err;
    } else {
        return Error::fail("WAVE format " + std::to_string(f.tag) + " with " + std::to_string(f.bits) +
                           " bits isn't supported");
    }
    if (compressed && frameLimit && out.samples.size() > frameLimit * size_t(f.channels))
        out.samples.resize(frameLimit * size_t(f.channels));
    return Error::success();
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

Error decodeImaAdpcm(const uint8_t *data, size_t size, int channels, int rate, size_t blockAlign, size_t frameLimit,
                     Sound &out) {
    WavFormat format;
    format.tag = kWaveIMAADPCM;
    format.channels = channels;
    format.rate = rate;
    format.blockAlign = blockAlign;
    format.bits = 4;
    return decodeWavData(format, {data, size}, frameLimit, out);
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
