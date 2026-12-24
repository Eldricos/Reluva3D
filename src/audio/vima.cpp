// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/vima.h"

#include "audio/ima.h"

#include <algorithm>
#include <array>

namespace reluva::audio {

namespace {

constexpr int kLastStep = 88;

// How long a code is at each step index (TGSMUSH.DLL 0x1001d3d4).
int codeBits(int index) {
    return index < 45 ? 4 : index < 59 ? 5 : index < 74 ? 6 : 7;
}

// How a code changes the step index, by its size without the sign: down by
// one in the lower half, and by these in the upper (0x1001d230, 0x1001d240,
// 0x1001d260 and 0x1001d2a0, for codes of 4 to 7 bits).
int indexChange(int bits, unsigned size) {
    static constexpr std::array<int8_t, 4> kUp4 = {1, 2, 4, 6};
    static constexpr std::array<int8_t, 8> kUp5 = {1, 1, 1, 2, 2, 4, 5, 6};
    static constexpr std::array<int8_t, 16> kUp6 = {1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 5, 5, 6, 6};
    static constexpr std::array<int8_t, 32> kUp7 = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2,
                                                    2, 2, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 6, 6, 6, 6};
    const unsigned half = 1U << (bits - 2);
    if (size < half)
        return -1;
    const size_t i = size - half;
    return bits == 4 ? kUp4[i] : bits == 5 ? kUp5[i] : bits == 6 ? kUp6[i] : kUp7[i];
}

// Bits from the top of each byte down. Past the end they're 0, and
// `overrun` says so.
class Bits {
public:
    Bits(const uint8_t *p, const uint8_t *end) : _p(p), _end(end) {}

    unsigned take(int count) {
        while (_have < count) {
            _overrun |= _p == _end;
            _held = _held << 8 | (_p == _end ? 0U : *_p++);
            _have += 8;
        }
        _have -= count;
        return _held >> _have & ((1U << count) - 1);
    }
    bool overrun() const { return _overrun; }

private:
    const uint8_t *_p;
    const uint8_t *_end;
    uint32_t _held = 0;
    int _have = 0;
    bool _overrun = false;
};

} // namespace

int vimaChannels(const uint8_t *data, size_t size) {
    return size == 0 ? 0 : data[0] & 0x80 ? 2 : 1;
}

int decodeVima(const uint8_t *data, size_t size, size_t frames, std::vector<int16_t> &out) {
    const int channels = vimaChannels(data, size);
    const size_t header = size_t(channels) * 3;
    if (channels == 0 || size < header)
        return 0;
    const size_t start = out.size();
    out.resize(start + frames * size_t(channels));
    // One run of bits holds the channels whole, one after the other.
    Bits bits(data + header, data + size);
    for (int c = 0; c < channels; ++c) {
        const uint8_t *h = data + size_t(c) * 3;
        // The first channel's step is stored inverted to say there's a second.
        const int stored = c == 0 && channels == 2 ? uint8_t(~h[0]) : h[0];
        int index = std::min(stored, kLastStep);
        int sample = int16_t(h[1] << 8 | h[2]);
        for (size_t i = 0; i < frames; ++i) {
            const int n = codeBits(index);
            const unsigned code = bits.take(n);
            const unsigned sign = 1U << (n - 1);
            const unsigned amount = code & (sign - 1);
            if (amount == sign - 1) {
                // The largest code of either sign: the sample itself follows.
                sample = int16_t(bits.take(16));
            } else {
                const int step = kImaSteps[index];
                int change = amount ? step >> (n - 1) : 0;
                for (int b = 0; b < n - 1; ++b)
                    if (amount & sign >> (b + 1))
                        change += step >> b;
                sample = std::clamp(code & sign ? sample - change : sample + change, -32768, 32767);
            }
            out[start + i * size_t(channels) + size_t(c)] = int16_t(sample);
            index = std::clamp(index + indexChange(n, amount), 0, kLastStep);
        }
    }
    if (bits.overrun()) {
        out.resize(start);
        return 0;
    }
    return channels;
}

} // namespace reluva::audio
