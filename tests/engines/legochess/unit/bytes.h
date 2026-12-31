// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

// Files built for the readers' tests.

namespace legochess_test {

/** A file being written, little-endian. */
struct Bytes {
    std::vector<uint8_t> data;

    Bytes &u8(std::initializer_list<int> values) {
        for (const int v : values)
            data.push_back(uint8_t(v));
        return *this;
    }
    Bytes &u16(std::initializer_list<int> values) {
        for (const int v : values)
            u8({v & 0xff, v >> 8 & 0xff});
        return *this;
    }
    Bytes &u32(std::initializer_list<uint32_t> values) {
        for (const uint32_t v : values)
            for (int shift = 0; shift < 32; shift += 8)
                data.push_back(uint8_t(v >> shift));
        return *this;
    }
    Bytes &f32(std::initializer_list<float> values) {
        for (const float v : values) {
            uint32_t bits = 0;
            std::memcpy(&bits, &v, 4);
            u32({bits});
        }
        return *this;
    }
    /** Text in a field of `length` bytes. */
    Bytes &text(const std::string &s, size_t length) {
        for (size_t i = 0; i < length; i++)
            data.push_back(i < s.size() ? uint8_t(s[i]) : uint8_t(0));
        return *this;
    }
};

} // namespace legochess_test
