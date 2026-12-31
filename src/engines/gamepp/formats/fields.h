// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/bytes.h"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace reluva::gamepp {

/**
 * A file's fields read in order. What's past the end reads as 0 and sets
 * failed(), which stays set, so a reader can check once after a record.
 */
class Fields {
public:
    /** @param data Outlives this. */
    explicit Fields(std::span<const uint8_t> data) : _data(data) {}

    uint8_t u8() { return take(1) ? _data[_at - 1] : uint8_t(0); }
    uint16_t u16() { return take(2) ? readLE16(&_data[_at - 2]) : uint16_t(0); }
    uint32_t u32() { return take(4) ? readLE32(&_data[_at - 4]) : 0; }
    int32_t i32() { return int32_t(u32()); }
    float f32() { return std::bit_cast<float>(u32()); }
    /** A byte that has to be 0 or 1. */
    bool flag() {
        const uint8_t v = u8();
        _failed = _failed || v > 1;
        return v != 0;
    }
    /** N numbers one after another. */
    template<size_t N>
    std::array<float, N> floats() {
        std::array<float, N> out;
        for (float &f : out)
            f = f32();
        return out;
    }
    /** The next `size` bytes: none if there aren't as many. */
    std::span<const uint8_t> bytes(size_t size) {
        return take(size) ? _data.subspan(_at - size, size) : _data.first(0);
    }
    /** Characters after their count, as the game's own strings are kept. */
    std::string string() {
        const std::span<const uint8_t> b = bytes(u32());
        return {b.begin(), b.end()};
    }
    /** How many records follow, each of `size` bytes or more: 0 and failed() if there isn't room. */
    uint32_t count(size_t size) { return fits(u32(), size); }
    /** The same of a count read before. */
    uint32_t fits(uint32_t n, size_t size) {
        if (n <= left() / size)
            return n;
        _failed = true;
        return 0;
    }

    size_t at() const { return _at; }
    size_t left() const { return _data.size() - _at; }
    bool failed() const { return _failed; }
    /** Whether the file was read to its last byte, and no further. */
    bool whole() const { return !_failed && left() == 0; }

private:
    bool take(size_t size) {
        if (_failed || size > left()) {
            _failed = true;
            return false;
        }
        _at += size;
        return true;
    }

    std::span<const uint8_t> _data;
    size_t _at = 0;
    bool _failed = false;
};

} // namespace reluva::gamepp
