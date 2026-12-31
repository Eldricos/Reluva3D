// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/bytes.h"
#include "graphics/gfx3d.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace reluva::legochess {

/**
 * A file's bytes, read by offset: a read past the end gives 0 and is
 * remembered, so a reader can take every field and ask once at the end.
 */
class Fields {
public:
    /** `data` must outlive it. */
    explicit Fields(const std::vector<uint8_t> &data) : _data(data) {}

    /** Whether a read ran past the end. */
    bool failed() const { return _failed; }
    /** The file's size in bytes. */
    size_t size() const { return _data.size(); }
    /** Whether `count` records of `each` bytes lie in the file at `offset`. */
    bool holds(uint64_t offset, uint64_t count, uint64_t each) const {
        return offset <= _data.size() && count <= (_data.size() - offset) / each;
    }

    /** The value at `offset`. */
    ///@{
    uint8_t u8(size_t offset) { return fits(offset, 1) ? _data[offset] : uint8_t(0); }
    uint16_t u16(size_t offset) { return fits(offset, 2) ? readLE16(&_data[offset]) : uint16_t(0); }
    uint32_t u32(size_t offset) { return fits(offset, 4) ? readLE32(&_data[offset]) : 0; }
    float f32(size_t offset) {
        const uint32_t bits = u32(offset);
        float value = 0;
        std::memcpy(&value, &bits, 4);
        return value;
    }
    gfx::Vec3 vec3(size_t offset) { return {f32(offset), f32(offset + 4), f32(offset + 8)}; }
    ///@}
    /** The text in a field of `length` bytes, up to its first NUL. */
    std::string text(size_t offset, size_t length) {
        if (!fits(offset, length))
            return {};
        const char *start = reinterpret_cast<const char *>(_data.data() + offset);
        size_t used = 0;
        while (used < length && start[used])
            used++;
        return {start, used};
    }

private:
    bool fits(size_t offset, size_t length) {
        if (offset <= _data.size() && length <= _data.size() - offset)
            return true;
        _failed = true;
        return false;
    }

    const std::vector<uint8_t> &_data;
    bool _failed = false;
};

} // namespace reluva::legochess
