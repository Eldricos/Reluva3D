// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/lip.h"

#include "common/bytes.h"

#include <cstring>
#include <utility>

namespace reluva::odyssey {

namespace {

float f32(const uint8_t *p) {
    const uint32_t bits = readLE32(p);
    float f = 0;
    std::memcpy(&f, &bits, 4);
    return f;
}

} // namespace

Error LipSync::read(const uint8_t *data, size_t size) {
    _length = 0;
    _keys.clear();
    if (size < 16 || std::memcmp(data, "LIP V1.0", 8) != 0)
        return Error::fail("not a LIP V1.0 file");
    const size_t count = readLE32(data + 12);
    if (count > (size - 16) / 5)
        return Error::fail("its keys run past its end");
    std::vector<LipKey> keys;
    keys.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *k = data + 16 + 5 * i;
        if (k[4] > 15)
            return Error::fail("a key's shape is past 15");
        keys.push_back({f32(k), k[4]});
    }
    _length = f32(data + 8);
    _keys = std::move(keys);
    return Error::success();
}

// From each key's shape to the next's in a straight line (guessed: how
// the program blends isn't traced). Of two keys at one time, the later
// is taken (guessed).
LipSync::Mouth LipSync::at(float seconds) const {
    if (_keys.empty() || seconds < _keys.front().time || seconds >= _keys.back().time)
        return {};
    size_t i = 0;
    while (i + 2 < _keys.size() && _keys[i + 1].time <= seconds)
        ++i;
    const LipKey &a = _keys[i];
    const LipKey &b = _keys[i + 1];
    const float span = b.time - a.time;
    return {a.shape, b.shape, span > 0 ? (seconds - a.time) / span : 1};
}

} // namespace reluva::odyssey
