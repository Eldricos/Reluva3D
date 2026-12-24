// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::test {

/** Big-endian bytes, written in order. */
struct BigEndianWriter {
    std::vector<uint8_t> data;

    BigEndianWriter &u8(int v) {
        data.push_back(uint8_t(v));
        return *this;
    }
    BigEndianWriter &u16(int v) { return u8(v >> 8).u8(v); }
    BigEndianWriter &u32(uint32_t v) { return u16(int(v >> 16)).u16(int(v & 0xffff)); }
    BigEndianWriter &tag(const char *name) { return add(std::vector<uint8_t>(name, name + 4)); }
    BigEndianWriter &zeros(size_t n) { return add(std::vector<uint8_t>(n)); }
    BigEndianWriter &add(const std::vector<uint8_t> &b) {
        data.insert(data.end(), b.begin(), b.end());
        return *this;
    }
};

} // namespace reluva::test
