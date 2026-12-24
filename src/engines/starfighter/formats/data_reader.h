// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/bytes.h"

#include <cstring>
#include <span>
#include <string>

namespace reluva::starfighter {

/** Reads a binary file's fields in order. Past the end it gives zeros, and ok() is false from then on. */
class DataReader {
public:
    explicit DataReader(std::span<const uint8_t> data) : _data(data) {}

    uint8_t byte() {
        const uint8_t *p = take(1);
        return p ? *p : 0;
    }
    uint16_t word() {
        const uint8_t *p = take(2);
        return p ? readLE16(p) : 0;
    }
    uint32_t dword() {
        const uint8_t *p = take(4);
        return p ? readLE32(p) : 0;
    }
    float number() {
        const uint32_t bits = dword();
        float value;
        std::memcpy(&value, &bits, sizeof value);
        return value;
    }
    /** The text up to `end`, which is skipped. */
    std::string textTo(std::string_view end) {
        const std::string_view rest(reinterpret_cast<const char *>(_data.data()) + _pos, _data.size() - _pos);
        const size_t at = rest.find(end);
        if (at == rest.npos) {
            _ok = false;
            _pos = _data.size();
            return {};
        }
        _pos += at + end.size();
        return std::string(rest.substr(0, at));
    }
    std::string text(size_t size) {
        const uint8_t *p = take(size);
        return p ? std::string(reinterpret_cast<const char *>(p), size) : std::string();
    }
    /** Whether `count` things of `size` bytes are left, to check before making room for them. */
    bool has(size_t count, size_t size) const { return count <= (_data.size() - _pos) / size; }

    bool ok() const { return _ok; }
    /** Whether everything was read, and nothing past it. */
    bool finished() const { return _ok && _pos == _data.size(); }

private:
    const uint8_t *take(size_t size) {
        if (size > _data.size() - _pos) {
            _ok = false;
            _pos = _data.size();
            return nullptr;
        }
        const uint8_t *p = _data.data() + _pos;
        _pos += size;
        return p;
    }

    std::span<const uint8_t> _data;
    size_t _pos = 0;
    bool _ok = true;
};

} // namespace reluva::starfighter
