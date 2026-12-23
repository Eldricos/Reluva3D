// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/formats/region.h"

#include <algorithm>
#include <cstddef>

namespace reluva::ishell {

namespace {

constexpr int16_t kEnd = 0x7fff; // ends a row's list of points, and the list of rows

} // namespace

bool Region::parse(const std::vector<uint32_t> &data) {
    // The marker is in the first number's lower half when they were written on Windows, each half's place swapped.
    constexpr uint32_t kMarker = 0xffff;
    const bool swapped = !data.empty() && (data[0] & 0xffff) == kMarker && data[0] >> 16 != kMarker;
    std::vector<int16_t> words;
    for (const uint32_t v : data) {
        words.push_back(int16_t(swapped ? v & 0xffff : v >> 16));
        words.push_back(int16_t(swapped ? v >> 16 : v & 0xffff));
    }
    // A marker and the size in bytes, then the bounds: top, left, bottom, right.
    if (words.size() < 6)
        return false;
    _top = words[2];
    _left = words[3];
    _height = words[4] - _top;
    _width = words[5] - _left;
    _mask.clear();
    if (_height < 0 || _width < 0)
        return false;
    if (uint16_t(words[1]) <= 10)
        return true;

    // Each row lists the points where being within or without changes from the row above it.
    _mask.assign(size_t(_width) * size_t(_height), 0);
    std::vector<uint8_t> row(size_t(_width), 0);
    int y = _top;
    size_t at = 6;
    while (at < words.size() && words[at] != kEnd) {
        const int next = words[at++];
        if (next < y || next > _top + _height)
            return false;
        for (; y < next; y++)
            std::copy(row.begin(), row.end(), _mask.begin() + ptrdiff_t(y - _top) * _width);
        while (at + 1 < words.size() && words[at] != kEnd) {
            const int from = std::clamp(words[at] - _left, 0, _width);
            const int to = std::clamp(words[at + 1] - _left, 0, _width);
            for (int x = from; x < to; x++)
                row[size_t(x)] ^= 1;
            at += 2;
        }
        if (at >= words.size() || words[at] != kEnd)
            return false;
        at++;
    }
    return at < words.size();
}

bool Region::contains(int x, int y) const {
    x -= _left;
    y -= _top;
    if (x < 0 || y < 0 || x >= _width || y >= _height)
        return false;
    return _mask.empty() || _mask[size_t(y) * size_t(_width) + size_t(x)] != 0;
}

} // namespace reluva::ishell
