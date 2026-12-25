// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Implodes data for tests, as PKZIP 1 did (docs/common/explode.md).

#pragma once

#include "common/explode.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

namespace reluva::test {

/** The bits of imploded data, the first in each byte's lowest. */
class ImplodeWriter {
public:
    void put(int value, int count) {
        for (int i = 0; i < count; ++i) {
            if (_used == 0)
                bytes.push_back(0);
            bytes.back() = uint8_t(bytes.back() | (value >> i & 1) << _used);
            _used = (_used + 1) % 8;
        }
    }

    std::vector<uint8_t> bytes;

private:
    int _used = 0;
};

/** A whole Shannon-Fano tree, by how long each symbol's code is. */
class ImplodeTree {
public:
    explicit ImplodeTree(std::vector<int> lengths) : _lengths(std::move(lengths)), _codes(_lengths.size()) {
        std::vector<size_t> order(_lengths.size());
        std::iota(order.begin(), order.end(), size_t(0));
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return _lengths[a] < _lengths[b]; });
        // From the last of the longest, all zeros, up.
        int code = 0;
        for (size_t i = order.size(); i-- > 0;) {
            _codes[order[i]] = code >> (16 - _lengths[order[i]]);
            code += 1 << (16 - _lengths[order[i]]);
        }
    }

    void write(ImplodeWriter &out) const {
        std::vector<int> runs;
        for (size_t i = 0; i < _lengths.size();) {
            size_t end = i;
            while (end < _lengths.size() && end - i < 16 && _lengths[end] == _lengths[i])
                ++end;
            runs.push_back(int(end - i - 1) << 4 | (_lengths[i] - 1));
            i = end;
        }
        out.put(int(runs.size()) - 1, 8);
        for (const int run : runs)
            out.put(run, 8);
    }

    void put(ImplodeWriter &out, int symbol) const {
        for (int bit = _lengths[size_t(symbol)]; bit-- > 0;)
            out.put(_codes[size_t(symbol)] >> bit & 1, 1);
    }

private:
    std::vector<int> _lengths;
    std::vector<int> _codes;
};

/**
 * `data` imploded, always taking the longest copy there is. Its trees are
 * the same for any data, with codes of several lengths in each.
 */
inline std::vector<uint8_t> implode(const std::vector<uint8_t> &data, const ImplodeKind &kind = {}) {
    std::vector<int> literalLengths(256, 9);
    std::fill_n(literalLengths.begin() + 32, 64, 7);
    std::fill_n(literalLengths.begin() + 96, 64, 8);
    std::fill_n(literalLengths.begin() + 160, 32, 10);
    std::fill_n(literalLengths.begin() + 192, 32, 8);
    std::fill_n(literalLengths.begin() + 224, 32, 10);
    std::vector<int> lengthLengths(64, 7);
    std::fill_n(lengthLengths.begin(), 16, 5);
    std::fill_n(lengthLengths.begin() + 48, 16, 6);
    std::vector<int> distanceLengths(64, 6);
    std::fill_n(distanceLengths.begin(), 32, 7);
    std::fill_n(distanceLengths.begin() + 48, 16, 5);
    const ImplodeTree literals(literalLengths);
    const ImplodeTree lengths(lengthLengths);
    const ImplodeTree distances(distanceLengths);

    ImplodeWriter out;
    if (kind.literalTree)
        literals.write(out);
    lengths.write(out);
    distances.write(out);

    const int lowBits = kind.window8K ? 7 : 6;
    const size_t shortest = kind.literalTree ? 3 : 2;
    const size_t longest = shortest + 63 + 255;
    const size_t window = size_t(64) << lowBits;
    // What came `distance` before `at`: zeros before the start.
    const auto before = [&](size_t at, size_t distance) { return distance <= at ? data[at - distance] : uint8_t(0); };
    for (size_t at = 0; at < data.size();) {
        size_t best = 0;
        size_t from = 0;
        for (size_t distance = 1; distance <= window && best < longest; ++distance) {
            size_t length = 0;
            while (length < longest && at + length < data.size() && data[at + length] == before(at + length, distance))
                ++length;
            if (length > best) {
                best = length;
                from = distance;
            }
        }
        if (best < shortest) {
            out.put(1, 1);
            if (kind.literalTree)
                literals.put(out, data[at]);
            else
                out.put(data[at], 8);
            ++at;
            continue;
        }
        const int back = int(from) - 1;
        const int length = int(best - shortest);
        out.put(0, 1);
        out.put(back & ((1 << lowBits) - 1), lowBits);
        distances.put(out, back >> lowBits);
        lengths.put(out, std::min(length, 63));
        if (length >= 63)
            out.put(length - 63, 8);
        at += best;
    }
    return out.bytes;
}

} // namespace reluva::test
