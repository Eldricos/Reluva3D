// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Written from the format's published specification: docs/common/lzma.md.

#include "common/lzma.h"

#include "common/bytes.h"

#include <algorithm>
#include <array>

namespace reluva {

namespace {

constexpr size_t kPropertyBytes = 5;
// The properties' byte holds three numbers, of 9, 5 and 5 values.
constexpr unsigned kPropertyValues = 9 * 5 * 5;
// How likely a bit is to be 0, in 2048ths; each starts as even.
constexpr unsigned kChanceBits = 11;
constexpr uint16_t kEvenChance = 1 << (kChanceBits - 1);
constexpr unsigned kLearningShift = 5;

constexpr unsigned kStates = 12;
constexpr unsigned kFirstStateAfterMatch = 7;
constexpr unsigned kMostPositions = 16; // that the place in the output is told apart by
constexpr size_t kLiteralChances = 0x300;
constexpr uint32_t kShortestMatch = 2;
constexpr uint32_t kEndMark = 0xffffffff;

/** Reads bits, each by the chance it had of being 0, and lets the chances learn. */
class RangeDecoder {
public:
    RangeDecoder(const uint8_t *data, size_t size) : _data(data), _size(size) {
        _valid = nextByte() == 0;
        for (int i = 0; i < 4; ++i)
            _code = _code << 8 | nextByte();
    }

    bool valid() const { return _valid; }
    /** Whether the stream has said all it had to: true only at its end. */
    bool finished() const { return _valid && _code == 0; }

    unsigned bit(uint16_t &chance) {
        const uint32_t bound = (_range >> kChanceBits) * chance;
        const bool one = _code >= bound;
        if (one) {
            _range -= bound;
            _code -= bound;
            chance = uint16_t(chance - (chance >> kLearningShift));
        } else {
            _range = bound;
            chance = uint16_t(chance + (((1u << kChanceBits) - chance) >> kLearningShift));
        }
        refill();
        return one;
    }

    /** `count` bits with an even chance each, the highest first. */
    uint32_t evenBits(unsigned count) {
        uint32_t value = 0;
        for (unsigned i = 0; i < count; ++i) {
            _range >>= 1;
            const bool one = _code >= _range;
            if (one)
                _code -= _range;
            value = value << 1 | uint32_t(one);
            refill();
        }
        return value;
    }

    /** `count` bits, the highest first, each one's chance told by those before it. */
    uint32_t tree(uint16_t *chances, unsigned count) {
        uint32_t node = 1;
        for (unsigned i = 0; i < count; ++i)
            node = node << 1 | bit(chances[node]);
        return node - (1u << count);
    }

    /** The same, the lowest first. */
    uint32_t reverseTree(uint16_t *chances, unsigned count) {
        uint32_t node = 1;
        uint32_t value = 0;
        for (unsigned i = 0; i < count; ++i) {
            const unsigned one = bit(chances[node]);
            node = node << 1 | one;
            value |= one << i;
        }
        return value;
    }

private:
    uint8_t nextByte() {
        if (_at == _size) {
            _valid = false;
            return 0;
        }
        return _data[_at++];
    }

    void refill() {
        if (_range < 1u << 24) {
            _range <<= 8;
            _code = _code << 8 | nextByte();
        }
    }

    const uint8_t *_data;
    size_t _size;
    size_t _at = 0;
    uint32_t _range = 0xffffffff;
    uint32_t _code = 0;
    bool _valid = false;
};

template<size_t N>
std::array<uint16_t, N> evenChances() {
    std::array<uint16_t, N> chances;
    chances.fill(kEvenChance);
    return chances;
}

/** The length of a match, less the shortest one's. */
class LengthDecoder {
public:
    uint32_t read(RangeDecoder &in, unsigned position) {
        if (!in.bit(_over8))
            return in.tree(&_low[position * 8], 3);
        if (!in.bit(_over16))
            return 8 + in.tree(&_middle[position * 8], 3);
        return 16 + in.tree(_high.data(), 8);
    }

private:
    uint16_t _over8 = kEvenChance;
    uint16_t _over16 = kEvenChance;
    std::array<uint16_t, kMostPositions * 8> _low = evenChances<kMostPositions * 8>();
    std::array<uint16_t, kMostPositions * 8> _middle = evenChances<kMostPositions * 8>();
    std::array<uint16_t, 256> _high = evenChances<256>();
};

/** How far back a match is, less 1. */
class DistanceDecoder {
public:
    uint32_t read(RangeDecoder &in, uint32_t length) {
        const uint32_t slot = in.tree(&_slots[std::min(length, kLengths - 1) * 64], 6);
        if (slot < 4)
            return slot;
        // The slot gives the two highest bits, and how many are below them.
        const unsigned below = (slot >> 1) - 1;
        const uint32_t base = (2 | (slot & 1)) << below;
        if (slot < kFirstFarSlot)
            return base + in.reverseTree(&_near[base - slot], below);
        const uint32_t middle = in.evenBits(below - 4) << 4;
        return base + middle + in.reverseTree(_lowest.data(), 4);
    }

private:
    static constexpr uint32_t kLengths = 4; // that a distance's chances are told apart by
    static constexpr uint32_t kFirstFarSlot = 14;
    std::array<uint16_t, size_t(kLengths) * 64> _slots = evenChances<size_t(kLengths) * 64>();
    std::array<uint16_t, 128> _near = evenChances<128>(); // of the distances under 128
    std::array<uint16_t, 16> _lowest = evenChances<16>();
};

/** One stream being unpacked. */
class Decoder {
public:
    Decoder(const uint8_t *data, size_t size, std::vector<uint8_t> &out, size_t maxSize)
        : _in(data + kPropertyBytes, size - kPropertyBytes), _out(out), _maxSize(maxSize), _highBits(data[0] % 9u),
          _literalPositions((1u << (data[0] / 9u % 5u)) - 1), _positions((1u << (data[0] / 45u)) - 1),
          _window(std::max(readLE32(data + 1), 1u << 12)),
          _literals(kLiteralChances << (_highBits + data[0] / 9u % 5u), kEvenChance) {}

    Error run() {
        const Error damaged = Error::fail("The LZMA data is damaged");
        while (_in.valid()) {
            const auto position = unsigned(_out.size()) & _positions;
            const size_t place = size_t(_state) * kMostPositions + position;
            if (!_in.bit(_isMatch[place])) {
                if (_out.size() >= _maxSize)
                    return tooLarge();
                _out.push_back(literal());
                _state = _state < 4 ? 0 : _state < 10 ? _state - 3 : _state - 6;
                continue;
            }
            const bool afterLiteral = _state < kFirstStateAfterMatch;
            uint32_t length = 1;
            if (!_in.bit(_isRepeat[_state])) {
                const uint32_t longer = _lengths.read(_in, position);
                _recent = {_distances.read(_in, longer), _recent[0], _recent[1], _recent[2]};
                if (_recent[0] == kEndMark)
                    return _in.finished() ? Error::success() : damaged;
                length = kShortestMatch + longer;
                _state = afterLiteral ? 7 : 10;
            } else if (repeatsOneByte(place)) {
                _state = afterLiteral ? 9 : 11;
            } else {
                length = kShortestMatch + _repeatLengths.read(_in, position);
                _state = afterLiteral ? 8 : 11;
            }
            if (!_in.valid() || _recent[0] >= _out.size() || _recent[0] >= _window)
                return damaged;
            if (length > _maxSize - _out.size())
                return tooLarge();
            // One by one: a match may reach into the bytes it makes.
            for (size_t from = _out.size() - _recent[0] - 1; length > 0; --length)
                _out.push_back(_out[from++]);
        }
        return damaged;
    }

private:
    static Error tooLarge() { return Error::fail("The LZMA data unpacks to more than it should"); }

    uint8_t literal() {
        const unsigned before = _out.empty() ? 0 : _out.back();
        const size_t kind = ((_out.size() & _literalPositions) << _highBits) + (before >> (8 - _highBits));
        uint16_t *chances = &_literals[kLiteralChances * kind];
        unsigned node = 1;
        // Just after a match, the byte that would have gone on with it is a
        // guide, as far as the bits agree.
        if (_state >= kFirstStateAfterMatch) {
            unsigned guide = _out[_out.size() - _recent[0] - 1];
            while (node < 0x100) {
                const unsigned expected = guide >> 7 & 1;
                guide <<= 1;
                const unsigned one = _in.bit(chances[((1 + expected) << 8) + node]);
                node = node << 1 | one;
                if (one != expected)
                    break;
            }
        }
        while (node < 0x100)
            node = node << 1 | _in.bit(chances[node]);
        return uint8_t(node);
    }

    /**
     * Brings the distance used again to the front of the last four.
     * @return Whether it's for a single byte, whose length isn't given.
     */
    bool repeatsOneByte(size_t place) {
        if (!_in.bit(_isLatest[_state]))
            return !_in.bit(_isLatestLong[place]);
        const size_t which = !_in.bit(_isSecond[_state]) ? 1 : !_in.bit(_isThird[_state]) ? 2 : 3;
        std::rotate(_recent.begin(), _recent.begin() + ptrdiff_t(which), _recent.begin() + ptrdiff_t(which) + 1);
        return false;
    }

    RangeDecoder _in;
    std::vector<uint8_t> &_out;
    size_t _maxSize;
    unsigned _highBits;       // of the byte before, that a literal's chances are told apart by
    size_t _literalPositions; // masks of the place in the output, for literals and for matches
    unsigned _positions;
    uint32_t _window; // how far back a match may go
    std::vector<uint16_t> _literals;

    unsigned _state = 0;                  // what the last few steps were: under 7, the last was a literal
    std::array<uint32_t, 4> _recent = {}; // the last four distances, less 1, the latest first
    std::array<uint16_t, size_t(kStates) * kMostPositions> _isMatch = evenChances<size_t(kStates) * kMostPositions>();
    std::array<uint16_t, size_t(kStates) * kMostPositions> _isLatestLong =
        evenChances<size_t(kStates) * kMostPositions>();
    std::array<uint16_t, kStates> _isRepeat = evenChances<kStates>();
    std::array<uint16_t, kStates> _isLatest = evenChances<kStates>();
    std::array<uint16_t, kStates> _isSecond = evenChances<kStates>();
    std::array<uint16_t, kStates> _isThird = evenChances<kStates>();
    LengthDecoder _lengths;
    LengthDecoder _repeatLengths;
    DistanceDecoder _distances;
};

} // namespace

Error decompressLZMA(const uint8_t *data, size_t size, std::vector<uint8_t> &out, size_t maxSize) {
    out.clear();
    if (size < kPropertyBytes || data[0] >= kPropertyValues)
        return Error::fail("Not LZMA data");
    return Decoder(data, size, out, maxSize).run();
}

} // namespace reluva
