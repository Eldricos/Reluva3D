// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/sha1.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace reluva {

void Sha1::block(const uint8_t *data) {
    std::array<uint32_t, 80> words{};
    for (size_t i = 0; i < 16; ++i)
        for (size_t j = 0; j < 4; ++j)
            words[i] = (words[i] << 8) | data[i * 4 + j];
    for (size_t i = 16; i < words.size(); ++i)
        words[i] = std::rotl(words[i - 3] ^ words[i - 8] ^ words[i - 14] ^ words[i - 16], 1);
    auto [a, b, c, d, e] = _state;
    for (size_t i = 0; i < words.size(); ++i) {
        uint32_t f = 0;
        uint32_t k = 0;
        if (i < 20) {
            f = (b & c) | (~b & d);
            k = 0x5a827999;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ed9eba1;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8f1bbcdc;
        } else {
            f = b ^ c ^ d;
            k = 0xca62c1d6;
        }
        const uint32_t t = std::rotl(a, 5) + f + e + k + words[i];
        e = d;
        d = c;
        c = std::rotl(b, 30);
        b = a;
        a = t;
    }
    const std::array<uint32_t, 5> result{a, b, c, d, e};
    for (size_t i = 0; i < _state.size(); ++i)
        _state[i] += result[i];
}

void Sha1::update(const void *data, size_t length) {
    const auto *bytes = static_cast<const uint8_t *>(data);
    while (length != 0) {
        const size_t offset = static_cast<size_t>(_length % _buffer.size());
        const size_t count = std::min(length, _buffer.size() - offset);
        std::memcpy(_buffer.data() + offset, bytes, count);
        _length += count;
        bytes += count;
        length -= count;
        if (_length % _buffer.size() == 0)
            block(_buffer.data());
    }
}

std::array<uint8_t, 20> Sha1::digest() const {
    auto copy = *this;
    const uint64_t bits = _length * 8;
    const uint8_t marker = 0x80;
    copy.update(&marker, 1);
    const uint8_t zero = 0;
    while (copy._length % 64 != 56)
        copy.update(&zero, 1);
    for (int shift = 56; shift >= 0; shift -= 8) {
        const auto byte = static_cast<uint8_t>(bits >> shift);
        copy.update(&byte, 1);
    }
    std::array<uint8_t, 20> out{};
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = static_cast<uint8_t>(copy._state[i / 4] >> (24 - 8 * (i % 4)));
    return out;
}

} // namespace reluva
