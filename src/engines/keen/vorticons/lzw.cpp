// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/lzw.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstddef>
#include <iterator>

namespace reluva::keen::vorticons {

namespace {

constexpr int kFirstBits = 9;
constexpr int kMostBits = 16;
constexpr size_t kHeader = 6;
constexpr size_t kLiterals = 256;
constexpr size_t kFirstEntry = 258;    // after the literals, the end's code and the error's
constexpr size_t kLargest = 0x40'0000; // far more than a card's memory: only damage asks for more

// Codes of a growing length, from the top bit down.
class BitReader {
public:
    explicit BitReader(std::span<const uint8_t> data) : _data(data) {}

    bool read(int bits, size_t &code) {
        code = 0;
        if (_data.size() * 8 - _at < size_t(bits))
            return false;
        for (int i = 0; i < bits; ++i, ++_at)
            code = code << 1 | (_data[_at / 8] >> (7 - _at % 8) & 1);
        return true;
    }

private:
    std::span<const uint8_t> _data;
    size_t _at = 0;
};

// What a code stands for: an earlier code's bytes and one more.
struct Entry {
    size_t before;
    uint8_t last;
};

// A code's bytes, backwards.
void spell(const std::vector<Entry> &entries, size_t code, std::vector<uint8_t> &out) {
    out.clear();
    while (code >= kFirstEntry) {
        const Entry &entry = entries[code - kFirstEntry];
        out.push_back(entry.last);
        code = entry.before;
    }
    out.push_back(uint8_t(code));
}

} // namespace

Error unpackLzw(std::span<const uint8_t> file, std::vector<uint8_t> &out) {
    out.clear();
    if (file.size() < kHeader)
        return Error::fail("it's too short");
    const size_t size = readLE32(file.data());
    const int most = readLE16(&file[4]);
    if (most < kFirstBits || most > kMostBits || size > kLargest)
        return Error::fail("it doesn't start as a packed file does");
    BitReader codes(file.subspan(kHeader));
    std::vector<Entry> entries;
    std::vector<uint8_t> spelt;
    int bits = kFirstBits;
    size_t before = 0;
    bool first = true;
    while (out.size() < size) {
        size_t code = 0;
        if (!codes.read(bits, code))
            return Error::fail("it ends too soon");
        const size_t next = kFirstEntry + entries.size();
        // The code about to be made may be used at once: the last one's
        // bytes and its own first again.
        const bool itself = code == next && !first;
        if ((code >= kLiterals && code < kFirstEntry) || (code >= next && !itself))
            return Error::fail("it's damaged");
        spell(entries, itself ? before : code, spelt);
        const uint8_t start = spelt.back();
        out.insert(out.end(), spelt.rbegin(), spelt.rend());
        if (itself)
            out.push_back(start);
        if (!first && next < size_t(1) << most)
            entries.push_back({before, start});
        // A length is given up with one code of it unused.
        if (kFirstEntry + entries.size() >= (size_t(1) << bits) - 1 && bits < most)
            ++bits;
        before = code;
        first = false;
    }
    out.resize(size);
    return Error::success();
}

} // namespace reluva::keen::vorticons
