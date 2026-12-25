// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Written from PKWARE's published APPNOTE.TXT, section 5.3 (Imploding).

#include "common/explode.h"

#include <array>

namespace reluva {

namespace {

constexpr int kMaxCodeBits = 16;
constexpr size_t kLiterals = 256;
constexpr size_t kLengths = 64;
constexpr size_t kDistances = 64;
constexpr int kLongLength = 63; // a length with a byte more to add

class Input {
public:
    Input(const uint8_t *data, size_t size) : _data(data), _size(size) {}

    // Least significant bit first; -1 once there aren't enough.
    int bits(int count) {
        int value = 0;
        for (int i = 0; i < count; ++i) {
            if (_left == 0) {
                if (_at == _size)
                    return -1;
                _byte = _data[_at++];
                _left = 8;
            }
            value |= (_byte & 1) << i;
            _byte >>= 1;
            --_left;
        }
        return value;
    }

private:
    const uint8_t *_data;
    size_t _size;
    size_t _at = 0;
    int _byte = 0;
    int _left = 0; // bits of _byte not read yet
};

// A Shannon-Fano tree: its symbols by the length of their codes.
class Tree {
public:
    // Its lengths come run-length coded: a byte with how many bytes follow,
    // less one, then in each how many symbols and how long, both less one.
    // False if they don't make a whole tree of `symbols`.
    bool read(Input &in, size_t symbols) {
        std::array<uint8_t, kLiterals> lengths{};
        size_t known = 0;
        const int runs = in.bits(8);
        if (runs < 0)
            return false;
        for (int run = 0; run <= runs; ++run) {
            const int length = in.bits(4);
            const int more = in.bits(4);
            if (length < 0 || more < 0 || known + size_t(more) + 1 > symbols)
                return false;
            for (int i = 0; i <= more; ++i)
                lengths[known++] = uint8_t(length + 1);
            _count[size_t(length) + 1] += more + 1;
        }
        if (known != symbols)
            return false;

        std::array<int, kMaxCodeBits + 2> start{};
        int space = 0;
        for (size_t length = 1; length <= kMaxCodeBits; ++length) {
            start[length + 1] = start[length] + _count[length];
            space += _count[length] << (kMaxCodeBits - int(length));
        }
        if (space != 1 << kMaxCodeBits)
            return false;
        for (size_t symbol = 0; symbol < symbols; ++symbol)
            _symbols[size_t(start[lengths[symbol]]++)] = uint8_t(symbol);
        return true;
    }

    // The next symbol, or -1. APPNOTE counts codes up from the longest, all
    // zeros; in a whole tree each is the inverse of one counted from the
    // shortest, which is read here a bit at a time.
    int next(Input &in) const {
        int code = 0;
        int first = 0; // of the codes this long, the lowest
        int index = 0; // and its symbol's place
        for (const int count : _count) {
            if (code - first < count)
                return _symbols[size_t(index + code - first)];
            index += count;
            first = (first + count) << 1;
            const int bit = in.bits(1);
            if (bit < 0)
                return -1;
            code = code << 1 | (bit ^ 1);
        }
        return -1;
    }

private:
    std::array<int, kMaxCodeBits + 1> _count{};
    std::array<uint8_t, kLiterals> _symbols{};
};

} // namespace

Error explode(const uint8_t *data, size_t dataSize, size_t size, const ImplodeKind &kind, std::vector<uint8_t> &out) {
    out.clear();
    const Error damaged = Error::fail("Damaged imploded data");
    Input in(data, dataSize);
    Tree literals;
    Tree lengths;
    Tree distances;
    if ((kind.literalTree && !literals.read(in, kLiterals)) || !lengths.read(in, kLengths) ||
        !distances.read(in, kDistances))
        return damaged;

    const int lowBits = kind.window8K ? 7 : 6;
    const int shortest = kind.literalTree ? 3 : 2;
    while (out.size() < size) {
        const int literal = in.bits(1);
        if (literal < 0)
            return damaged;
        if (literal) {
            const int value = kind.literalTree ? literals.next(in) : in.bits(8);
            if (value < 0)
                return damaged;
            out.push_back(uint8_t(value));
            continue;
        }
        const int low = in.bits(lowBits);
        const int high = distances.next(in);
        const int length = lengths.next(in);
        const int more = length == kLongLength ? in.bits(8) : 0;
        if (low < 0 || high < 0 || length < 0 || more < 0)
            return damaged;
        const size_t distance = size_t(high << lowBits | low) + 1;
        const size_t count = size_t(length + more + shortest);
        if (count > size - out.size())
            return damaged;
        // Before the start, the window holds zeros.
        for (size_t i = 0; i < count; ++i)
            out.push_back(distance <= out.size() ? out[out.size() - distance] : uint8_t(0));
    }
    return Error::success();
}

} // namespace reluva
