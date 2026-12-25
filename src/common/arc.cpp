// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/arc.h"

#include "common/bytes.h"

#include <algorithm>
#include <array>

namespace reluva {

namespace {

// What both methods packed: a byte, 0x90 and a count stand for that many of
// the byte, and 0x90 0 for a 0x90 itself.
class Runs {
public:
    Runs(std::vector<uint8_t> &out, size_t size) : _out(out), _size(size) {}
    bool full() const { return _out.size() >= _size; }
    void put(uint8_t byte) {
        constexpr uint8_t kMark = 0x90;
        if (!_marked && byte == kMark) {
            _marked = true;
            return;
        }
        if (!_marked)
            _last = byte;
        else if (byte == 0)
            _last = kMark;
        // The byte before a mark is out already, and counts as one.
        const size_t count = _marked && byte != 0 ? byte - 1u : 1;
        _marked = false;
        _out.insert(_out.end(), std::min(count, _size - _out.size()), _last);
    }

private:
    std::vector<uint8_t> &_out;
    size_t _size;
    uint8_t _last = 0;
    bool _marked = false;
};

bool unsqueeze(std::span<const uint8_t> packed, Runs &out) {
    constexpr int kEnd = 256;
    constexpr size_t kNode = 4;
    if (packed.size() < 2)
        return false;
    const size_t nodes = readLE16(packed.data());
    const std::span<const uint8_t> tree = packed.subspan(2);
    if (nodes == 0 || nodes > kEnd || tree.size() < nodes * kNode)
        return false;
    size_t node = 0;
    for (const uint8_t byte : tree.subspan(nodes * kNode))
        for (int bit = 0; bit < 8; ++bit) {
            const int next = int16_t(readLE16(&tree[node * kNode + (byte >> bit & 1u) * 2]));
            if (next >= int(nodes) || next < -kEnd - 1)
                return false;
            node = size_t(std::max(next, 0));
            if (next >= 0)
                continue;
            const int value = -next - 1;
            if (value == kEnd || out.full())
                return true;
            out.put(uint8_t(value));
        }
    return true;
}

// LZW codes from the lowest bit up, in groups of eight of one length. When
// the length changes, the rest of the group is left out.
class Codes {
public:
    explicit Codes(std::span<const uint8_t> bytes) : _bytes(bytes) {}
    int length() const { return _length; }
    void setLength(int length) {
        const size_t group = size_t(_length) * 8;
        _group += (_at - _group + group - 1) / group * group;
        _at = _group;
        _length = length;
    }
    // -1 at the end.
    int next() {
        if (_at + size_t(_length) > _bytes.size() * 8)
            return -1;
        uint32_t code = 0;
        for (int bit = 0; bit < _length; ++bit, ++_at)
            code |= (_bytes[_at / 8] >> (_at % 8) & 1u) << bit;
        return int(code);
    }

private:
    std::span<const uint8_t> _bytes;
    size_t _at = 0; // in bits, as the next
    size_t _group = 0;
    int _length = 9;
};

bool uncrunch(std::span<const uint8_t> packed, Runs &out) {
    constexpr int kShortest = 9;
    constexpr int kLongest = 12;
    constexpr size_t kMost = size_t(1) << kLongest;
    constexpr int kClear = 256;
    // The first byte is the longest a code may get, for which ARC used only 12.
    if (packed.empty() || packed[0] != kLongest)
        return false;
    // A code from 257 on stands for another's bytes and one more.
    std::array<uint16_t, kMost> before{};
    std::array<uint8_t, kMost> last{};
    std::array<uint8_t, kMost> reversed{};
    Codes codes(packed.subspan(1));
    size_t free = kClear + 1;
    int previous = -1;
    uint8_t first = 0;
    for (int code = codes.next(); code >= 0 && !out.full(); code = codes.next()) {
        if (code == kClear) {
            codes.setLength(kShortest);
            free = kClear + 1;
            previous = -1;
            continue;
        }
        if (previous < 0) {
            if (code > kClear)
                return false;
        } else if (size_t(code) > free) {
            return false;
        }
        size_t count = 0;
        int part = code;
        // The code about to be made: the one before, and its own first byte.
        if (previous >= 0 && size_t(code) == free) {
            reversed[count++] = first;
            part = previous;
        }
        for (; part > kClear; part = before[size_t(part)])
            reversed[count++] = last[size_t(part)];
        first = uint8_t(part);
        out.put(first);
        while (count > 0)
            out.put(reversed[--count]);
        if (previous >= 0 && free < kMost) {
            before[free] = uint16_t(previous);
            last[free] = first;
            if (++free == size_t(1) << codes.length() && codes.length() < kLongest)
                codes.setLength(codes.length() + 1);
        }
        previous = code;
    }
    return true;
}

} // namespace

Error unpackArc(ArcMethod method, std::span<const uint8_t> packed, size_t size, std::vector<uint8_t> &out) {
    out.clear();
    Runs runs(out, size);
    bool sound = false;
    if (method == ArcMethod::kSqueezed)
        sound = unsqueeze(packed, runs);
    else if (method == ArcMethod::kCrunched)
        sound = uncrunch(packed, runs);
    else
        return Error::fail("packed in a way Reluva doesn't know");
    return sound && out.size() == size ? Error::success() : Error::fail("the packed data is damaged");
}

uint16_t arcCrc(std::span<const uint8_t> bytes) {
    constexpr uint16_t kPolynomial = 0xa001;
    uint16_t crc = 0;
    for (const uint8_t byte : bytes) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = uint16_t(crc & 1 ? crc >> 1 ^ kPolynomial : crc >> 1);
    }
    return crc;
}

} // namespace reluva
