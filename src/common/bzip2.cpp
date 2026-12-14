// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/bzip2.h"

#include <algorithm>
#include <array>

namespace reluva {

namespace {

constexpr int kMaxGroups = 6;
constexpr int kMaxCodeLength = 20;
constexpr int kGroupSize = 50;       // symbols coded with one table before the next selector
constexpr int kMaxBlock = 900000;    // level 9's: 100,000 bytes times the level
constexpr int kMaxSelectors = 18002; // as many as a full block's groups, and a little more

class BitReader {
public:
    BitReader(const uint8_t *data, size_t size) : _data(data), _size(size) {}

    // False once past the end of the data.
    bool bits(int count, uint32_t &out) {
        out = 0;
        for (int i = 0; i < count; ++i) {
            if (_at >= _size * 8)
                return false;
            out = out << 1 | ((_data[_at / 8] >> (7 - _at % 8)) & 1);
            ++_at;
        }
        return true;
    }

    size_t bytesUsed() const { return (_at + 7) / 8; }

private:
    const uint8_t *_data;
    size_t _size;
    size_t _at = 0; // in bits, from the first byte's highest
};

// A canonical Huffman code from its lengths: symbols ordered by length,
// then by value, as bzip2 assigns them.
struct HuffmanTable {
    std::array<int, kMaxCodeLength + 2> count{};
    std::array<int, kMaxCodeLength + 2> first{};  // the first code of each length
    std::array<int, kMaxCodeLength + 2> offset{}; // its symbol's place in `symbols`
    std::vector<uint16_t> symbols;

    void build(const std::vector<uint8_t> &lengths) {
        count.fill(0);
        for (const uint8_t length : lengths)
            ++count[length];
        symbols.clear();
        for (int length = 1; length <= kMaxCodeLength; ++length)
            for (size_t symbol = 0; symbol < lengths.size(); ++symbol)
                if (lengths[symbol] == length)
                    symbols.push_back(static_cast<uint16_t>(symbol));
        int code = 0;
        int index = 0;
        for (int length = 1; length <= kMaxCodeLength; ++length) {
            first[length] = code;
            offset[length] = index;
            code = (code + count[length]) << 1;
            index += count[length];
        }
    }

    bool decode(BitReader &in, int &symbol) const {
        int code = 0;
        for (int length = 1; length <= kMaxCodeLength; ++length) {
            uint32_t bit = 0;
            if (!in.bits(1, bit))
                return false;
            code = code << 1 | static_cast<int>(bit);
            if (code >= first[length] && code - first[length] < count[length]) {
                symbol = symbols[static_cast<size_t>(offset[length] + code - first[length])];
                return true;
            }
        }
        return false;
    }
};

Error damaged() {
    return Error::fail("Damaged bzip2 data");
}

// One block, after its start: its bytes, the transform undone, appended to `block`.
Error readBlock(BitReader &in, std::vector<uint8_t> &block) {
    uint32_t origin = 0;
    if (!in.bits(24, origin))
        return damaged();

    // The bytes the block uses: 16 bits for which runs of 16 have any, then 16 for each that has.
    uint32_t ranges = 0;
    if (!in.bits(16, ranges))
        return damaged();
    std::vector<uint8_t> used;
    for (int range = 0; range < 16; ++range) {
        if (!(ranges & (0x8000u >> range)))
            continue;
        uint32_t each = 0;
        if (!in.bits(16, each))
            return damaged();
        for (int i = 0; i < 16; ++i)
            if (each & (0x8000u >> i))
                used.push_back(static_cast<uint8_t>(range * 16 + i));
    }
    if (used.empty())
        return damaged();
    const int alphabet = static_cast<int>(used.size()) + 2; // the bytes' places, RUNA and RUNB, and end of block

    uint32_t groups = 0;
    uint32_t selectorCount = 0;
    if (!in.bits(3, groups) || groups > kMaxGroups || !in.bits(15, selectorCount) || selectorCount < 1 ||
        selectorCount > kMaxSelectors)
        return damaged();
    // Each selector is a run of ones (a place in a move-to-front list of the tables) ended by a zero.
    std::array<uint8_t, kMaxGroups> order{};
    for (uint8_t i = 0; i < groups; ++i)
        order[i] = i;
    std::vector<uint8_t> selectors(selectorCount);
    for (auto &selector : selectors) {
        uint32_t place = 0;
        for (uint32_t bit = 1;;) {
            if (!in.bits(1, bit))
                return damaged();
            if (!bit)
                break;
            if (++place >= groups)
                return damaged();
        }
        const uint8_t table = order[place];
        std::copy_backward(order.begin(), order.begin() + place, order.begin() + place + 1);
        order[0] = table;
        selector = table;
    }

    // Each table's lengths: a 5-bit start, then for each symbol a change of +1 (10) or -1 (11) until a 0.
    std::array<HuffmanTable, kMaxGroups> tables;
    for (uint32_t t = 0; t < groups; ++t) {
        uint32_t length = 0;
        if (!in.bits(5, length))
            return damaged();
        std::vector<uint8_t> lengths(static_cast<size_t>(alphabet));
        for (auto &each : lengths) {
            for (;;) {
                if (length < 1 || length > kMaxCodeLength)
                    return damaged();
                uint32_t bit = 0;
                if (!in.bits(1, bit))
                    return damaged();
                if (!bit)
                    break;
                if (!in.bits(1, bit))
                    return damaged();
                length = bit ? length - 1 : length + 1;
            }
            each = static_cast<uint8_t>(length);
        }
        tables[t].build(lengths);
    }

    // The move-to-front values, with runs of the front one as RUNA and RUNB digits in base 2.
    std::array<uint8_t, 256> front{};
    for (size_t i = 0; i < used.size(); ++i)
        front[i] = static_cast<uint8_t>(i);
    std::vector<uint8_t> bytes;
    std::array<uint32_t, 256> counts{};
    uint32_t run = 0;
    uint32_t runWeight = 1;
    const auto flush = [&]() {
        if (!run)
            return true;
        if (bytes.size() + run > kMaxBlock)
            return false;
        const uint8_t value = used[front[0]];
        bytes.insert(bytes.end(), run, value);
        counts[value] += run;
        run = 0;
        runWeight = 1;
        return true;
    };
    for (size_t symbolCount = 0;; ++symbolCount) {
        const size_t group = symbolCount / kGroupSize;
        if (group >= selectors.size())
            return damaged();
        int symbol = 0;
        if (!tables[selectors[group]].decode(in, symbol))
            return damaged();
        if (symbol <= 1) {
            run += runWeight << symbol;
            runWeight <<= 1;
            if (run > kMaxBlock)
                return damaged();
            continue;
        }
        if (!flush())
            return damaged();
        if (symbol == alphabet - 1)
            break;
        const int place = symbol - 1;
        const uint8_t index = front[static_cast<size_t>(place)];
        std::copy_backward(front.begin(), front.begin() + place, front.begin() + place + 1);
        front[0] = index;
        if (bytes.size() >= kMaxBlock)
            return damaged();
        bytes.push_back(used[index]);
        ++counts[used[index]];
    }
    if (origin >= bytes.size())
        return damaged();

    // The transform undone: each byte's successor found through the sorted order.
    std::array<uint32_t, 256> starts{};
    for (int i = 0, sum = 0; i < 256; ++i) {
        starts[static_cast<size_t>(i)] = static_cast<uint32_t>(sum);
        sum += static_cast<int>(counts[static_cast<size_t>(i)]);
    }
    std::vector<uint32_t> next(bytes.size());
    for (uint32_t i = 0; i < bytes.size(); ++i)
        next[starts[bytes[i]]++] = i;
    // Then the first stage's runs: four of a byte are followed by how many more there are.
    uint32_t at = next[origin];
    int same = 0;
    int last = -1;
    for (size_t i = 0; i < bytes.size(); ++i) {
        const uint8_t value = bytes[at];
        at = next[at];
        if (same == 4) {
            block.insert(block.end(), value, static_cast<uint8_t>(last));
            same = 0;
            last = -1;
            continue;
        }
        block.push_back(value);
        same = value == last ? same + 1 : 1;
        last = value;
    }
    return Error::success();
}

// bzip2's CRC-32: the polynomial 0x04C11DB7, highest bit first.
uint32_t blockCrc(const std::vector<uint8_t> &bytes, size_t from) {
    uint32_t crc = 0xffffffff;
    for (size_t i = from; i < bytes.size(); ++i) {
        crc ^= static_cast<uint32_t>(bytes[i]) << 24;
        for (int bit = 0; bit < 8; ++bit)
            crc = crc & 0x80000000 ? crc << 1 ^ 0x04c11db7 : crc << 1;
    }
    return ~crc;
}

} // namespace

Error decodeBzip2(const uint8_t *data, size_t size, std::vector<uint8_t> &out, size_t maxSize) {
    if (size < 4 || data[0] != 'B' || data[1] != 'Z' || data[2] != 'h' || data[3] < '1' || data[3] > '9')
        return damaged();
    BitReader in(data + 4, size - 4);
    std::vector<uint8_t> result;
    uint32_t streamCrc = 0;
    for (;;) {
        uint32_t high = 0;
        uint32_t low = 0;
        uint32_t crc = 0;
        if (!in.bits(24, high) || !in.bits(24, low) || !in.bits(32, crc))
            return damaged();
        if (high == 0x177245 && low == 0x385090) {
            if (crc != streamCrc)
                return damaged();
            break;
        }
        uint32_t randomised = 0;
        if (high != 0x314159 || low != 0x265359 || !in.bits(1, randomised) || randomised)
            return damaged();
        const size_t from = result.size();
        if (Error e = readBlock(in, result))
            return e;
        if (blockCrc(result, from) != crc)
            return damaged();
        streamCrc = (streamCrc << 1 | streamCrc >> 31) ^ crc;
        if (result.size() > maxSize)
            return Error::fail("bzip2 data comes to more than " + std::to_string(maxSize) + " bytes");
    }
    out = std::move(result);
    return Error::success();
}

Error decodeNsisBzip2(const uint8_t *data, size_t size, std::vector<uint8_t> &out, size_t &consumed, size_t maxSize) {
    BitReader in(data, size);
    std::vector<uint8_t> result;
    for (;;) {
        uint32_t marker = 0;
        if (!in.bits(8, marker))
            return damaged();
        if (marker == 0x17)
            break;
        if (marker != 0x31)
            return damaged();
        if (Error e = readBlock(in, result))
            return e;
        if (result.size() > maxSize)
            return Error::fail("bzip2 data comes to more than " + std::to_string(maxSize) + " bytes");
    }
    consumed = in.bytesUsed();
    out = std::move(result);
    return Error::success();
}

} // namespace reluva
