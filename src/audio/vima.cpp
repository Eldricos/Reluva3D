// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/vima.h"

#include "audio/ima.h"

#include <algorithm>

namespace reluva::audio {

namespace {

/** Bits from the top of each byte on. */
class Bits {
public:
    explicit Bits(std::span<const uint8_t> data) : _data(data) {}

    uint32_t take(int count) {
        while (_left < count) {
            _held = _held << 8 | (_pos < _data.size() ? _data[_pos] : 0);
            ++_pos;
            _left += 8;
        }
        _left -= count;
        return _held >> _left & ((1u << count) - 1);
    }
    bool overrun() const { return _pos > _data.size(); }

private:
    std::span<const uint8_t> _data;
    size_t _pos = 0;
    uint32_t _held = 0;
    int _left = 0;
};

/** A code's size, by the step index (Smush.dll 0x1001d3d4). */
int codeBits(int index) {
    return index < 45 ? 4 : index < 59 ? 5 : index < 74 ? 6 : 7;
}

/**
 * How a code, but for its sign, changes the step index (Smush.dll
 * 0x1001d230 to 0x1001d2df): down in its lower half, then up by more and
 * more.
 */
int indexStep(int bits, uint32_t code) {
    static constexpr int8_t kFour[4] = {1, 2, 4, 6};
    static constexpr int8_t kFive[8] = {1, 1, 1, 2, 2, 4, 5, 6};
    static constexpr int8_t kSix[16] = {1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 5, 5, 6, 6};
    static constexpr int8_t kSeven[32] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2,
                                          2, 2, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 6, 6, 6, 6};
    static constexpr const int8_t *kUp[4] = {kFour, kFive, kSix, kSeven};
    const uint32_t half = 1u << (bits - 2);
    return code < half ? -1 : kUp[bits - 4][code - half];
}

} // namespace

Error decodeVima(std::span<const uint8_t> data, size_t frames, std::vector<int16_t> &out, int &channels) {
    if (data.size() < 3)
        return Error::fail("VIMA cut short");
    // Each channel's step index and first sample to count from; the
    // first's index is inverted when there's a second.
    struct Channel {
        int index = 0;
        int sample = 0;
    };
    Channel state[2];
    channels = data[0] & 0x80 ? 2 : 1;
    if (data.size() < size_t(channels) * 3)
        return Error::fail("VIMA cut short");
    for (int c = 0; c < channels; ++c) {
        const uint8_t *p = data.data() + size_t(c) * 3;
        state[c].index = c == 0 && channels == 2 ? uint8_t(~p[0]) : p[0];
        state[c].sample = int16_t(p[1] << 8 | p[2]);
        if (state[c].index > 88)
            return Error::fail("VIMA with a step out of range");
    }
    // A sample takes 4 bits at least: a count that can't be right is told before it's made room for.
    if (frames * size_t(channels) > data.size() * 2)
        return Error::fail("VIMA cut short");
    const size_t start = out.size();
    out.resize(start + frames * size_t(channels));
    Bits bits(data.subspan(size_t(channels) * 3));
    // All of one channel's samples, then the other's (0x1000b270).
    for (int c = 0; c < channels; ++c) {
        auto [index, sample] = state[c];
        for (size_t i = 0; i < frames; ++i) {
            const int size = codeBits(index);
            const bool negative = bits.take(1) != 0;
            const uint32_t code = bits.take(size - 1);
            if (code == (1u << (size - 1)) - 1) {
                sample = int16_t(bits.take(16)); // the sample itself
            } else {
                // The step for the code's top bit, half of it for the
                // next and so on; and half its last one's, unless it's 0.
                const int step = kImaSteps[index];
                int change = code ? step >> (size - 1) : 0;
                for (int b = 0; b < size - 1; ++b)
                    if (code >> (size - 2 - b) & 1)
                        change += step >> b;
                sample = std::clamp(negative ? sample - change : sample + change, -32768, 32767);
            }
            out[start + i * size_t(channels) + size_t(c)] = int16_t(sample);
            index = std::clamp(index + indexStep(size, code), 0, 88);
        }
    }
    return bits.overrun() ? Error::fail("VIMA cut short") : Error::success();
}

} // namespace reluva::audio
