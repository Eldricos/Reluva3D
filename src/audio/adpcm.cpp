// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/adpcm.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <string>

namespace reluva::audio {

namespace {

uint16_t u16(const uint8_t *p) {
    return uint16_t(p[0] | p[1] << 8);
}
void put16(std::vector<uint8_t> &out, int v) {
    out.push_back(uint8_t(v));
    out.push_back(uint8_t(v >> 8));
}

Error checkFormat(const char *codec, int channels, int rate, size_t blockAlign, size_t header) {
    if (channels < 1 || channels > 2 || rate <= 0)
        return Error::fail(std::string(codec) + " with " + std::to_string(channels) + " channels at " +
                           std::to_string(rate) + " Hz");
    if (blockAlign < header * size_t(channels))
        return Error::fail(std::string(codec) + " block of " + std::to_string(blockAlign) + " bytes is too small");
    return Error::success();
}

Sound soundOf(int channels, int rate, int format) {
    Sound s;
    s.channels = channels;
    s.rate = rate;
    s.format = format;
    return s;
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
    // The code that comes nearest to `wanted`, which decoding it then makes the sample.
    unsigned encode(int wanted) {
        int diff = std::abs(wanted - sample);
        unsigned code = wanted < sample ? 8 : 0;
        int step = kStepTable[index];
        for (unsigned bit = 4; bit; bit >>= 1, step >>= 1)
            if (diff >= step) {
                code |= bit;
                diff -= step;
            }
        decode(code);
        return code;
    }
};

constexpr size_t kImaHeader = 4; // bytes a channel: its first sample, step index, and a 0
constexpr size_t kMsHeader = 7;  // a predictor's number, the step, and two samples

constexpr int kMsSmallestStep = 16;
// How a code changes the step, in 256ths: by the code's four bits.
constexpr int kMsAdaptation[16] = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};

struct MsChannel {
    AdpcmPredictor predictor;
    int step = kMsSmallestStep;
    int before = 0;  // the sample before
    int before2 = 0; // and the one before that

    int predicted() const { return (before * predictor.first + before2 * predictor.second) / 256; }
    int16_t decode(unsigned code) {
        const int error = code & 8 ? int(code) - 16 : int(code);
        const int sample = int(std::clamp<int64_t>(int64_t(predicted()) + int64_t(step) * error, -32768, 32767));
        step = int(std::clamp<int64_t>(int64_t(step) * kMsAdaptation[code] / 256, kMsSmallestStep, 0x7fffff));
        before2 = before;
        before = sample;
        return int16_t(sample);
    }
    unsigned encode(int wanted) {
        const int off = wanted - predicted();
        const int rounded = (off + (off < 0 ? -step / 2 : step / 2)) / step;
        const unsigned code = unsigned(std::clamp(rounded, -8, 7)) & 15;
        decode(code);
        return code;
    }
};

// A channel of a block, encoded with the predictor that comes nearest:
// its state at the start, and its codes.
struct MsEncoded {
    size_t predictor = 0;
    MsChannel start;
    std::vector<unsigned> codes;
};
MsEncoded encodeMsChannel(const std::vector<int> &samples) {
    MsEncoded best;
    double least = std::numeric_limits<double>::max();
    const std::vector<AdpcmPredictor> &all = msAdpcmPredictors();
    for (size_t i = 0; i < all.size(); ++i) {
        MsEncoded tried;
        tried.predictor = i;
        MsChannel &start = tried.start;
        start.predictor = all[i];
        start.before2 = samples[0];
        start.before = samples[1];
        // Such that the first codes come out about half as large as they can be.
        double off = 0;
        const size_t few = std::min<size_t>(samples.size(), 7);
        for (size_t s = 2; s < few; ++s)
            off += std::abs(samples[s] - (samples[s - 1] * all[i].first + samples[s - 2] * all[i].second) / 256);
        const int step = few > 2 ? int(off / double(few - 2) / 4) : 0;
        start.step = std::clamp(step, kMsSmallestStep, 32767);
        MsChannel now = start;
        double error = 0;
        for (size_t s = 2; s < samples.size(); ++s) {
            tried.codes.push_back(now.encode(samples[s]));
            error += double(samples[s] - now.before) * double(samples[s] - now.before);
        }
        if (error < least) {
            least = error;
            best = std::move(tried);
        }
    }
    return best;
}

// A channel of the block that starts at `first`, filled up with the last frame.
std::vector<int> channelOf(const int16_t *samples, size_t frames, size_t channels, size_t channel, size_t first,
                           size_t count) {
    std::vector<int> out(count);
    for (size_t i = 0; i < count; ++i)
        out[i] = samples[std::min(first + i, frames - 1) * channels + channel];
    return out;
}

} // namespace

size_t imaBlockFrames(int channels, size_t blockBytes) {
    const size_t c = size_t(channels);
    // Codes come in groups of 8 a channel.
    return blockBytes < kImaHeader * c ? 0 : 1 + (blockBytes - kImaHeader * c) / (4 * c) * 8;
}

// Each channel's header, then groups of 4 bytes per channel in turn, each 8
// codes, low nibble first.
Error decodeImaAdpcm(const uint8_t *data, size_t size, int channels, int rate, size_t blockAlign, size_t frameLimit,
                     Sound &out) {
    out = soundOf(channels, rate, 0x11);
    if (Error error = checkFormat("IMA ADPCM", channels, rate, blockAlign, kImaHeader))
        return error;
    const size_t each = size_t(channels);
    for (size_t at = 0; at < size; at += blockAlign) {
        const uint8_t *block = data + at;
        const size_t length = std::min(blockAlign, size - at);
        const size_t frames = imaBlockFrames(channels, length);
        if (!frames)
            break;
        const size_t base = out.samples.size();
        out.samples.resize(base + frames * each);
        for (size_t c = 0; c < each; ++c) {
            ImaChannel channel;
            channel.sample = int16_t(u16(block + kImaHeader * c));
            channel.index = std::min(int(block[kImaHeader * c + 2]), 88);
            out.samples[base + c] = int16_t(channel.sample);
            for (size_t i = 0; i + 1 < frames; ++i) {
                const uint8_t byte = block[kImaHeader * each + (i / 8 * each + c) * 4 + i % 8 / 2];
                out.samples[base + (i + 1) * each + c] = channel.decode(i % 2 ? byte >> 4 : byte & 15);
            }
        }
    }
    if (frameLimit && out.samples.size() > frameLimit * each)
        out.samples.resize(frameLimit * each);
    return Error::success();
}

std::vector<uint8_t> encodeImaAdpcm(const int16_t *samples, size_t frames, int channels, size_t blockAlign) {
    std::vector<uint8_t> out;
    const size_t each = size_t(channels);
    const size_t blockFrames = imaBlockFrames(channels, blockAlign);
    if (!blockFrames)
        return out;
    ImaChannel state[2]; // the step carries on from block to block
    for (size_t first = 0; first < frames; first += blockFrames) {
        const size_t base = out.size();
        out.resize(base + blockAlign);
        for (size_t c = 0; c < each; ++c) {
            const std::vector<int> wanted = channelOf(samples, frames, each, c, first, blockFrames);
            ImaChannel &channel = state[c];
            channel.sample = wanted[0];
            uint8_t *header = &out[base + kImaHeader * c];
            header[0] = uint8_t(wanted[0]);
            header[1] = uint8_t(wanted[0] >> 8);
            header[2] = uint8_t(channel.index);
            for (size_t i = 0; i + 1 < blockFrames; ++i) {
                const unsigned code = channel.encode(wanted[i + 1]);
                out[base + kImaHeader * each + (i / 8 * each + c) * 4 + i % 8 / 2] |= uint8_t(i % 2 ? code << 4 : code);
            }
        }
    }
    return out;
}

const std::vector<AdpcmPredictor> &msAdpcmPredictors() {
    static const std::vector<AdpcmPredictor> kSeven = {{256, 0}, {512, -256}, {0, 0},     {192, 64},
                                                       {240, 0}, {460, -208}, {392, -232}};
    return kSeven;
}

size_t msAdpcmBlockFrames(int channels, size_t blockBytes) {
    const size_t c = size_t(channels);
    return blockBytes < kMsHeader * c ? 0 : 2 + (blockBytes - kMsHeader * c) * 2 / c;
}

// The header has each field for both channels in turn, the later of its two
// samples first; then the codes, the high nibble first, the channels in turn.
Error decodeMsAdpcm(const uint8_t *data, size_t size, int channels, int rate, size_t blockAlign, size_t frameLimit,
                    const std::vector<AdpcmPredictor> &predictors, Sound &out) {
    out = soundOf(channels, rate, 2);
    if (Error error = checkFormat("Microsoft ADPCM", channels, rate, blockAlign, kMsHeader))
        return error;
    const size_t each = size_t(channels);
    for (size_t at = 0; at < size; at += blockAlign) {
        const uint8_t *block = data + at;
        const size_t length = std::min(blockAlign, size - at);
        const size_t frames = msAdpcmBlockFrames(channels, length);
        if (!frames)
            break;
        MsChannel state[2];
        for (size_t c = 0; c < each; ++c) {
            if (block[c] >= predictors.size())
                return Error::fail("Microsoft ADPCM block with predictor " + std::to_string(block[c]) + " of " +
                                   std::to_string(predictors.size()));
            state[c].predictor = predictors[block[c]];
            state[c].step = int16_t(u16(block + each + 2 * c));
            state[c].before = int16_t(u16(block + 3 * each + 2 * c));
            state[c].before2 = int16_t(u16(block + 5 * each + 2 * c));
        }
        for (size_t c = 0; c < each; ++c)
            out.samples.push_back(int16_t(state[c].before2));
        for (size_t c = 0; c < each; ++c)
            out.samples.push_back(int16_t(state[c].before));
        const uint8_t *codes = block + kMsHeader * each;
        for (size_t i = 0; i < (frames - 2) * each; ++i)
            out.samples.push_back(state[i % each].decode(i % 2 ? codes[i / 2] & 15 : codes[i / 2] >> 4));
    }
    if (frameLimit && out.samples.size() > frameLimit * each)
        out.samples.resize(frameLimit * each);
    return Error::success();
}

std::vector<uint8_t> encodeMsAdpcm(const int16_t *samples, size_t frames, int channels, size_t blockAlign) {
    std::vector<uint8_t> out;
    const size_t each = size_t(channels);
    const size_t blockFrames = msAdpcmBlockFrames(channels, blockAlign);
    if (!blockFrames)
        return out;
    for (size_t first = 0; first < frames; first += blockFrames) {
        const size_t base = out.size();
        std::vector<MsEncoded> block;
        for (size_t c = 0; c < each; ++c)
            block.push_back(encodeMsChannel(channelOf(samples, frames, each, c, first, blockFrames)));
        for (const MsEncoded &b : block)
            out.push_back(uint8_t(b.predictor));
        for (const MsEncoded &b : block)
            put16(out, b.start.step);
        for (const MsEncoded &b : block)
            put16(out, b.start.before);
        for (const MsEncoded &b : block)
            put16(out, b.start.before2);
        const size_t codes = out.size();
        out.resize(base + blockAlign);
        for (size_t i = 0; i < (blockFrames - 2) * each; ++i)
            out[codes + i / 2] |= uint8_t(block[i % each].codes[i / each] << (i % 2 ? 0 : 4));
    }
    return out;
}

} // namespace reluva::audio
