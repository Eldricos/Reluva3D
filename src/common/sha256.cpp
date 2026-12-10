// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/sha256.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace reluva {

namespace {

constexpr std::array<uint32_t, 64> kRound{
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

} // namespace

void Sha256::block(const uint8_t *data) {
    std::array<uint32_t, 64> words{};
    for (size_t i = 0; i < 16; ++i)
        for (size_t j = 0; j < 4; ++j)
            words[i] = (words[i] << 8) | data[i * 4 + j];
    for (size_t i = 16; i < words.size(); ++i) {
        const auto x = words[i - 15];
        const auto y = words[i - 2];
        words[i] = words[i - 16] + (std::rotr(x, 7) ^ std::rotr(x, 18) ^ (x >> 3)) + words[i - 7] +
                   (std::rotr(y, 17) ^ std::rotr(y, 19) ^ (y >> 10));
    }
    auto [a, b, c, d, e, f, g, h] = _state;
    for (size_t i = 0; i < words.size(); ++i) {
        const uint32_t t1 =
            h + (std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25)) + ((e & f) ^ (~e & g)) + kRound[i] + words[i];
        const uint32_t t2 = (std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    const std::array<uint32_t, 8> result{a, b, c, d, e, f, g, h};
    for (size_t i = 0; i < _state.size(); ++i)
        _state[i] += result[i];
}

void Sha256::update(const void *data, size_t length) {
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

std::string Sha256::hexDigest() const {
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
    constexpr char kHex[] = "0123456789abcdef";
    std::string result;
    for (auto word : copy._state)
        for (int shift = 28; shift >= 0; shift -= 4)
            result += kHex[(word >> shift) & 15];
    return result;
}

} // namespace reluva
