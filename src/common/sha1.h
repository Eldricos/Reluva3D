// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace reluva {

/**
 * Incremental SHA-1 (FIPS 180-4), for checking data that other programs
 * hashed with it, such as Inno Setup's files before 6.4; never for
 * anything Reluva itself must trust.
 */
class Sha1 {
public:
    /** Append bytes; the total input must be shorter than 2^64 bits. */
    void update(const void *data, size_t length);
    /** The 20-byte digest, without consuming the state. */
    std::array<uint8_t, 20> digest() const;

private:
    void block(const uint8_t *data);
    std::array<uint32_t, 5> _state{0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
    std::array<uint8_t, 64> _buffer{};
    uint64_t _length = 0;
};

} // namespace reluva
