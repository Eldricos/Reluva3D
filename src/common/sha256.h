// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace reluva {

/** Incremental SHA-256 (FIPS 180-4), independent of native game checksums. */
class Sha256 {
public:
    /** Append bytes; the total input must be shorter than 2^64 bits. */
    void update(const void *data, size_t length);
    /** Return lowercase hexadecimal digest without consuming the state. */
    std::string hexDigest() const;

private:
    void block(const uint8_t *data);
    std::array<uint32_t, 8> _state{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                   0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<uint8_t, 64> _buffer{};
    uint64_t _length = 0;
};

} // namespace reluva
