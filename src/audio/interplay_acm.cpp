// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Interplay's ACM sounds: see docs/common/audio/interplay-acm.md. The
// addresses are Star Trek: Starfleet Academy's sfa.exe 1.00.

#include "audio/interplay_acm.h"

#include "common/bytes.h"

#include <algorithm>
#include <vector>

namespace reluva::audio {

namespace {

constexpr uint32_t kMagic = 0x01032897; // the signature's 3 bytes and the version, 1
constexpr size_t kHeaderSize = 14;
constexpr uint32_t kMaxSamples = 1u << 28;

// Bits, each byte's lowest first; zeros after the end.
class BitReader {
public:
    BitReader(const uint8_t *data, size_t size) : _data(data), _size(size) {}

    int bits(int count) {
        while (_held < count) {
            const uint32_t next = _at < _size ? _data[_at] : 0;
            ++_at;
            _bits |= next << _held;
            _held += 8;
        }
        const int value = int(_bits & ((1u << count) - 1));
        _bits >>= count;
        _held -= count;
        return value;
    }

private:
    const uint8_t *_data;
    size_t _size;
    size_t _at = 0;
    uint32_t _bits = 0;
    int _held = 0;
};

class Decoder {
public:
    Decoder(const uint8_t *data, size_t size, int levels, int rows)
        : _in(data, size), _levels(levels), _columns(1 << levels), _rows(rows), _block(size_t(_columns) * size_t(rows)),
          _firstHistory(size_t(_columns)), _history(size_t(_columns) * 2), _amplitudes(0x10000) {}

    size_t blockSize() const { return _block.size(); }

    // The next block's samples, each shifted left by the levels; null for a
    // block that isn't one.
    const std::vector<int32_t> *decodeBlock() {
        if (!readBlock())
            return nullptr;
        if (_levels > 0)
            transform();
        return &_block;
    }

private:
    // The value a code stands for: a multiple of the block's step, kept to 16
    // bits as the original's table is (0x55935e).
    int amplitude(int multiple) const { return _amplitudes[size_t(multiple + 0x8000)]; }

    bool readBlock() {
        const int power = _in.bits(4);
        const auto step = int16_t(_in.bits(16));
        for (int i = 0; i < 1 << power; ++i) {
            _amplitudes[size_t(0x8000 + i)] = int16_t(uint32_t(i) * uint32_t(int32_t(step)));
            _amplitudes[size_t(0x8000 - 1 - i)] = int16_t(0u - uint32_t(i + 1) * uint32_t(int32_t(step)));
        }
        for (int column = 0; column < _columns; ++column) {
            _column = column;
            _row = 0;
            if (!readColumn(_in.bits(5)))
                return false;
        }
        return true;
    }

    bool full() const { return _row >= _rows; }
    void put(int value) {
        if (!full())
            _block[size_t(_row++) * size_t(_columns) + size_t(_column)] = value;
    }

    // One column, in the coding its 5-bit number says (the table at 0x5b57c8).
    bool readColumn(int coding) {
        if (coding >= 3 && coding <= 16) { // that many bits a value
            while (!full())
                put(amplitude(_in.bits(coding) - (1 << (coding - 1))));
            return true;
        }
        switch (coding) {
        case 0:
            while (!full())
                put(0);
            return true;
        case 17: // largest 1, a bit for two zeros
            return readShort(true, 0, 1);
        case 18:
            return readShort(false, 0, 1);
        case 19: // three of -1 to 1 in 5 bits
            return readPacked(5, 3, 3);
        case 20: // largest 2
            return readShort(true, 0, 2);
        case 21:
            return readShort(false, 0, 2);
        case 22: // three of -2 to 2 in 7 bits
            return readPacked(7, 5, 3);
        case 23: // largest 3, a shorter code for 1
            return readShort(true, 1, 3);
        case 24:
            return readShort(false, 1, 3);
        case 26: // largest 4
            return readShort(true, 0, 4);
        case 27:
            return readShort(false, 0, 4);
        case 29: // two of -5 to 5 in 7 bits
            return readPacked(7, 11, 2);
        default:
            return false;
        }
    }

    // Values from -largest to largest, 0 having a code of its own. With
    // `pairs` a 0 bit is two zeros and 1, 0 a single one; else a 0 bit is
    // one zero. Values up to `small` have a shorter code than the rest.
    bool readShort(bool pairs, int small, int largest) {
        while (!full()) {
            if (!_in.bits(1)) {
                put(0);
                if (pairs)
                    put(0);
                continue;
            }
            if (pairs && !_in.bits(1)) {
                put(0);
                continue;
            }
            if (small && !_in.bits(1)) {
                put(amplitude(_in.bits(1) ? 1 : -1));
                continue;
            }
            const int each = largest - small; // values of either sign
            const int code = _in.bits(each == 1 ? 1 : each == 2 ? 2 : 3);
            put(amplitude(code < each ? code - largest : code - each + small + 1));
        }
        return true;
    }

    // `count` values in one code, each a digit in base `base`, the first lowest.
    bool readPacked(int bits, int base, int count) {
        while (!full()) {
            int code = _in.bits(bits);
            if (code >=
                (base == 11 ? 121 : base * base * base)) // more than the digits make: the original's table has 0
                code = 0;
            for (int i = 0; i < count; ++i) {
                put(amplitude(code % base - base / 2));
                code /= base;
            }
        }
        return true;
    }

    // Joins the columns, each a band of the sound, two at a time until one is
    // left (0x5594e0). The rows are taken some at a time, so many that the
    // last values of each column carry over between them.
    void transform() {
        const int atOnce = std::max(1, 0x800 / _columns - 2);
        for (int row = 0; row < _rows; row += atOnce) {
            int32_t *part = _block.data() + size_t(row) * size_t(_columns);
            int count = std::min(atOnce, _rows - row) * 2;
            int width = _columns / 2;
            joinBands(_firstHistory.data(), part, width, count);
            // Half a step, against the shift that drops the levels.
            for (int i = 0; i < count; ++i)
                ++part[size_t(i) * size_t(width)];
            int32_t *history = _history.data();
            while (width > 1) {
                width /= 2;
                count *= 2;
                joinBands(history, part, width, count);
                history += size_t(width) * 2;
            }
        }
    }

    template<typename Kept>
    static void joinBands(Kept *history, int32_t *part, int width, int count) {
        for (int column = 0; column < width; ++column) {
            int32_t *at = part + column;
            int32_t before = history[size_t(column) * 2];
            int32_t last = history[size_t(column) * 2 + 1];
            for (int i = 0; i < count; i += 2) {
                const int32_t low = at[0];
                const int32_t high = at[width];
                at[0] = before + 2 * last + low;
                at[width] = 2 * low - last - high;
                before = low;
                last = high;
                at += size_t(width) * 2;
            }
            history[size_t(column) * 2] = Kept(before);
            history[size_t(column) * 2 + 1] = Kept(last);
        }
    }

    BitReader _in;
    int _levels;
    int _columns;
    int _rows;
    std::vector<int32_t> _block; // row by row
    int _column = 0;
    int _row = 0;
    // The last two values of each band: the first joining's in 16 bits, as the original keeps them.
    std::vector<int16_t> _firstHistory;
    std::vector<int32_t> _history;
    std::vector<int16_t> _amplitudes;
};

} // namespace

bool isInterplayAcm(const uint8_t *data, size_t size) {
    return size >= kHeaderSize && readLE32(data) == kMagic;
}

Error decodeInterplayAcm(const uint8_t *data, size_t size, Sound &out) {
    out = {};
    if (!isInterplayAcm(data, size))
        return Error::fail("not an Interplay ACM sound");
    const uint32_t samples = readLE32(data + 4); // every channel's together
    out.channels = readLE16(data + 8);
    out.rate = readLE16(data + 10);
    out.format = kFormatInterplayAcm;
    const uint16_t packing = readLE16(data + 12);
    const int levels = packing & 15;
    const int rows = packing >> 4;
    if (out.channels < 1 || out.channels > 2 || !out.rate || !rows || samples > kMaxSamples)
        return Error::fail("an Interplay ACM sound of a kind that isn't read");
    Decoder decoder(data + kHeaderSize, size - kHeaderSize, levels, rows);
    // No more than its bytes could hold, whatever its header says: a column takes 5 bits at least.
    const uint64_t most = (uint64_t(size) * 8 / (20 + 5 * (uint64_t(1) << levels)) + 2) * decoder.blockSize();
    if (samples > most)
        return Error::fail("an Interplay ACM sound shorter than its header says");
    out.samples.reserve(samples);
    while (out.samples.size() < samples) {
        const std::vector<int32_t> *block = decoder.decodeBlock();
        if (!block)
            return Error::fail("an Interplay ACM sound with a block that can't be read");
        const size_t wanted = std::min(block->size(), samples - out.samples.size());
        for (size_t i = 0; i < wanted; ++i)
            out.samples.push_back(int16_t((*block)[i] >> levels));
    }
    return Error::success();
}

} // namespace reluva::audio
