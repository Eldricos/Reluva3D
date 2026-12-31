// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/bytes.h"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::lithtech {

/** A point or direction in a model or world: x, y (up), z. */
using Vec3 = std::array<float, 3>;

/**
 * Takes one value after another from a file in memory, which must outlive
 * it. All are little-endian. Past the end every value is 0 and ok() turns
 * false for good.
 */
class Reader {
public:
    /** Reads `data` from `at`. */
    explicit Reader(const std::vector<uint8_t> &data, size_t at = 0) : _data(data), _at(at), _ok(at <= data.size()) {}

    /** False once a value ran past the end. */
    bool ok() const { return _ok; }
    /** Where the next value starts, and how many bytes there are from there. */
    ///@{
    size_t at() const { return _at; }
    size_t left() const { return _ok ? _data.size() - _at : 0; }
    ///@}
    /** Turns ok() false: what was read makes no sense. */
    void fail() { _ok = false; }

    /** The next value. */
    ///@{
    uint8_t u8() {
        const uint8_t *p = take(1);
        return p ? *p : uint8_t(0);
    }
    uint16_t u16() {
        const uint8_t *p = take(2);
        return p ? readLE16(p) : uint16_t(0);
    }
    uint32_t u32() {
        const uint8_t *p = take(4);
        return p ? readLE32(p) : 0;
    }
    int32_t i32() { return int32_t(u32()); }
    float f32() { return std::bit_cast<float>(u32()); }
    Vec3 vec3() {
        Vec3 v;
        for (float &x : v)
            x = f32();
        return v;
    }
    ///@}
    /** A text: its length in 16 bits, then its letters. */
    std::string text() {
        const size_t size = u16();
        const uint8_t *p = take(size);
        return p ? std::string(p, p + size) : std::string();
    }
    /** The next `size` bytes, moving past them; nullptr if there aren't as many. */
    const uint8_t *take(size_t size) {
        if (size > left()) {
            _ok = false;
            return nullptr;
        }
        const uint8_t *p = _data.data() + _at;
        _at += size;
        return p;
    }
    /**
     * How many of something follow, in 32 bits: 0, with ok() false, if that
     * many of at least `each` bytes can't be in what's left.
     */
    size_t count(size_t each) {
        const size_t n = u32();
        if (n > left() / each)
            _ok = false;
        return _ok ? n : 0;
    }

private:
    const std::vector<uint8_t> &_data;
    size_t _at;
    bool _ok;
};

} // namespace reluva::lithtech
