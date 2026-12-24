// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Files built in the tests, a number at a time.

#pragma once

#include <bit>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <vector>

namespace reluva::xwing::testing {

/** Bytes put one after the other, or over ones there; numbers little-endian but where said. */
class Bytes {
public:
    std::vector<uint8_t> data;

    size_t size() const { return data.size(); }
    Bytes &u8(std::initializer_list<int> values) {
        for (int v : values)
            data.push_back(uint8_t(v));
        return *this;
    }
    Bytes &u16(std::initializer_list<uint32_t> values) { return numbers(values, 2); }
    Bytes &u32(std::initializer_list<uint32_t> values) { return numbers(values, 4); }
    Bytes &floats(std::initializer_list<float> values) {
        for (float v : values)
            u32({std::bit_cast<uint32_t>(v)});
        return *this;
    }
    Bytes &be32(std::initializer_list<uint32_t> values) {
        for (uint32_t v : values)
            u8({int(v >> 24), int(v >> 16 & 255), int(v >> 8 & 255), int(v & 255)});
        return *this;
    }
    Bytes &text(std::string_view s) {
        data.insert(data.end(), s.begin(), s.end());
        return *this;
    }
    /** `s` in a field of `size` bytes, the rest 0. */
    Bytes &field(std::string_view s, size_t size) { return text(s).zeros(size - s.size()); }
    Bytes &zeros(size_t n) {
        data.insert(data.end(), n, 0);
        return *this;
    }
    Bytes &add(const Bytes &other) {
        data.insert(data.end(), other.data.begin(), other.data.end());
        return *this;
    }
    /** `bytes` over what's at `at`. */
    void put(size_t at, const Bytes &bytes) {
        for (size_t i = 0; i < bytes.size(); ++i)
            data[at + i] = bytes.data[i];
    }

private:
    Bytes &numbers(std::initializer_list<uint32_t> values, int size) {
        for (uint32_t v : values)
            for (int i = 0; i < size; ++i)
                data.push_back(uint8_t(v >> (i * 8)));
        return *this;
    }
};

/** The first `n` of `bytes`: a file cut short. */
inline std::vector<uint8_t> cut(const Bytes &bytes, size_t n) {
    return {bytes.data.begin(), bytes.data.begin() + std::ptrdiff_t(n)};
}

} // namespace reluva::xwing::testing
