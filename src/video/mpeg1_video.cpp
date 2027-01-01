// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/mpeg1_video.h"

#include "video/mpeg1.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>

// The tables are H.262's annex B, whose codes MPEG-1's are; what's coded
// another way in MPEG-1 is its annex D.9.

namespace reluva::mpeg1 {

namespace {

// The stream's bits, each byte's top one first; zeros once it's over.
class Bits {
public:
    Bits(const uint8_t *data, size_t size) : _at(data), _end(data + size) {}

    /** The next `n` bits, 1 to 32, left where they are. */
    uint32_t peek(int n) {
        if (_held < n)
            fill();
        return uint32_t(_bits >> (64 - n));
    }
    void skip(int n) {
        if (_held < n)
            fill();
        _bits <<= n;
        _held -= n;
    }
    uint32_t read(int n) {
        const uint32_t value = peek(n);
        skip(n);
        return value;
    }
    bool flag() { return read(1) != 0; }
    /** Whether more was read than there is. */
    bool isOver() const { return _at == _end && _held < _made; }

private:
    void fill() {
        while (_held <= 56) {
            if (_at < _end)
                _bits |= uint64_t(*_at++) << (56 - _held);
            else
                _made += 8;
            _held += 8;
        }
    }

    const uint8_t *_at;
    const uint8_t *_end;
    uint64_t _bits = 0; // those held, from the top
    int _held = 0;
    int _made = 0; // zeros from past the end
};

// A code and its value.
struct Code {
    std::string_view bits;
    int value;
};

// Values by the next bits of the stream, as many as the longest code has.
template<int Longest>
class CodeTable {
public:
    template<size_t Count>
    explicit CodeTable(const Code (&codes)[Count]) {
        for (const Code &each : codes) {
            size_t first = 0;
            for (const char bit : each.bits)
                first = first << 1 | size_t(bit == '1');
            const size_t spare = size_t(Longest) - each.bits.size();
            for (size_t i = 0; i < size_t(1) << spare; ++i)
                _entries[(first << spare) + i] = {int16_t(each.value), uint8_t(each.bits.size())};
        }
    }
    /** Reads a code; false if there's none such. */
    bool read(Bits &bits, int &value) const {
        const Entry &entry = _entries[bits.peek(Longest)];
        value = entry.value;
        bits.skip(entry.length);
        return entry.length > 0;
    }

private:
    struct Entry {
        int16_t value = 0;
        uint8_t length = 0;
    };
    std::array<Entry, size_t(1) << Longest> _entries{};
};

constexpr int kEscape = 34;   // macroblock_escape: 33 more
constexpr int kStuffing = 35; // macroblock_stuffing, which MPEG-1 alone has (D.9.2)

// macroblock_address_increment (B.1).
constexpr Code kAddressCodes[] = {
    {"1", 1},
    {"011", 2},
    {"010", 3},
    {"0011", 4},
    {"0010", 5},
    {"00011", 6},
    {"00010", 7},
    {"0000111", 8},
    {"0000110", 9},
    {"00001011", 10},
    {"00001010", 11},
    {"00001001", 12},
    {"00001000", 13},
    {"00000111", 14},
    {"00000110", 15},
    {"0000010111", 16},
    {"0000010110", 17},
    {"0000010101", 18},
    {"0000010100", 19},
    {"0000010011", 20},
    {"0000010010", 21},
    {"00000100011", 22},
    {"00000100010", 23},
    {"00000100001", 24},
    {"00000100000", 25},
    {"00000011111", 26},
    {"00000011110", 27},
    {"00000011101", 28},
    {"00000011100", 29},
    {"00000011011", 30},
    {"00000011010", 31},
    {"00000011001", 32},
    {"00000011000", 33},
    {"00000001000", kEscape},
    {"00000001111", kStuffing},
};

// What a macroblock's type says it has.
enum MacroblockFlag : uint8_t {
    kHasIntra = 1,
    kHasPattern = 2,
    kHasBackward = 4,
    kHasForward = 8,
    kHasQuant = 16,
};

// macroblock_type in I, P and B pictures (B.2 to B.4).
constexpr Code kIntraTypes[] = {{"1", kHasIntra}, {"01", kHasIntra | kHasQuant}};
constexpr Code kPredictedTypes[] = {
    {"1", kHasForward | kHasPattern},
    {"01", kHasPattern},
    {"001", kHasForward},
    {"00011", kHasIntra},
    {"00010", kHasQuant | kHasForward | kHasPattern},
    {"00001", kHasQuant | kHasPattern},
    {"000001", kHasQuant | kHasIntra},
};
constexpr Code kBidirectionalTypes[] = {
    {"10", kHasForward | kHasBackward},
    {"11", kHasForward | kHasBackward | kHasPattern},
    {"010", kHasBackward},
    {"011", kHasBackward | kHasPattern},
    {"0010", kHasForward},
    {"0011", kHasForward | kHasPattern},
    {"00011", kHasIntra},
    {"00010", kHasQuant | kHasForward | kHasBackward | kHasPattern},
    {"000011", kHasQuant | kHasForward | kHasPattern},
    {"000010", kHasQuant | kHasBackward | kHasPattern},
    {"000001", kHasQuant | kHasIntra},
};

// coded_block_pattern (B.9): a bit for each block, the first's the highest.
constexpr Code kPatternCodes[] = {
    {"111", 60},       {"1101", 4},       {"1100", 8},       {"1011", 16},      {"1010", 32},      {"10011", 12},
    {"10010", 48},     {"10001", 20},     {"10000", 40},     {"01111", 28},     {"01110", 44},     {"01101", 52},
    {"01100", 56},     {"01011", 1},      {"01010", 61},     {"01001", 2},      {"01000", 62},     {"001111", 24},
    {"001110", 36},    {"001101", 3},     {"001100", 63},    {"0010111", 5},    {"0010110", 9},    {"0010101", 17},
    {"0010100", 33},   {"0010011", 6},    {"0010010", 10},   {"0010001", 18},   {"0010000", 34},   {"00011111", 7},
    {"00011110", 11},  {"00011101", 19},  {"00011100", 35},  {"00011011", 13},  {"00011010", 49},  {"00011001", 21},
    {"00011000", 41},  {"00010111", 14},  {"00010110", 50},  {"00010101", 22},  {"00010100", 42},  {"00010011", 15},
    {"00010010", 51},  {"00010001", 23},  {"00010000", 43},  {"00001111", 25},  {"00001110", 37},  {"00001101", 26},
    {"00001100", 38},  {"00001011", 29},  {"00001010", 45},  {"00001001", 53},  {"00001000", 57},  {"00000111", 30},
    {"00000110", 46},  {"00000101", 54},  {"00000100", 58},  {"000000111", 31}, {"000000110", 47}, {"000000101", 55},
    {"000000100", 59}, {"000000011", 27}, {"000000010", 39},
};

// motion_code (B.10) but for its sign, which is the code's last bit: 1 is negative.
constexpr Code kMotionCodes[] = {
    {"1", 0},           {"01", 1},          {"001", 2},         {"0001", 3},        {"000011", 4},
    {"0000101", 5},     {"0000100", 6},     {"0000011", 7},     {"000001011", 8},   {"000001010", 9},
    {"000001001", 10},  {"0000010001", 11}, {"0000010000", 12}, {"0000001111", 13}, {"0000001110", 14},
    {"0000001101", 15}, {"0000001100", 16},
};

// How many bits an intra block's DC difference has: dct_dc_size_luminance and _chrominance (B.12, B.13).
constexpr Code kLumaDcSizes[] = {
    {"100", 0}, {"00", 1}, {"01", 2}, {"101", 3}, {"110", 4}, {"1110", 5}, {"11110", 6}, {"111110", 7}, {"1111110", 8},
};
constexpr Code kChromaDcSizes[] = {
    {"00", 0},    {"01", 1},     {"10", 2},      {"110", 3},      {"1110", 4},
    {"11110", 5}, {"111110", 6}, {"1111110", 7}, {"11111110", 8},
};

struct Tables {
    CodeTable<11> address{kAddressCodes};
    CodeTable<2> intraTypes{kIntraTypes};
    CodeTable<6> predictedTypes{kPredictedTypes};
    CodeTable<6> bidirectionalTypes{kBidirectionalTypes};
    CodeTable<9> pattern{kPatternCodes};
    CodeTable<10> motion{kMotionCodes};
    CodeTable<7> lumaDcSizes{kLumaDcSizes};
    CodeTable<8> chromaDcSizes{kChromaDcSizes};
    const std::vector<AcEntry> &coefficients = acTable();
    const std::array<uint8_t, 64> &scan = zigzag();
};

const Tables &tables() {
    static const Tables kTables;
    return kTables;
}

uint8_t clamped(int value) {
    return uint8_t(std::clamp(value, 0, 255));
}

// The inverse DCT. Each way is the sum of its eight coefficients times
// sqrt(2) cos(k (2x + 1) pi / 16), 1 for the first, which leaves the
// whole eight times too large; so a DC alone comes out exact.
constexpr int kCosineBits = 11;
constexpr int kBetween = 3; // bits of fraction kept between the two ways
constexpr int kC1 = 2841;   // sqrt(2) cos(k pi / 16) in kCosineBits
constexpr int kC2 = 2676;
constexpr int kC3 = 2408;
constexpr int kC5 = 1609;
constexpr int kC6 = 1108;
constexpr int kC7 = 565;

// One way, over `Lines` lines side by side: a line's values are `Step`
// apart. Coefficients are within 12 bits, so nothing passes 32.
template<int Step, int Lines>
void transform(const int32_t *in, int32_t *out, int shift) {
    const int across = Step == 1 ? 8 : 1; // from a line to the next
    const int32_t half = 1 << (shift - 1);
    for (int i = 0; i < Lines; ++i) {
        const int32_t *f = in + std::ptrdiff_t(i) * across;
        int32_t *x = out + std::ptrdiff_t(i) * across;
        const int32_t sum = (f[0] + f[4 * Step]) * (1 << kCosineBits) + half;
        const int32_t difference = (f[0] - f[4 * Step]) * (1 << kCosineBits) + half;
        const int32_t e2 = f[2 * Step] * kC2 + f[6 * Step] * kC6;
        const int32_t e6 = f[2 * Step] * kC6 - f[6 * Step] * kC2;
        const int32_t f1 = f[1 * Step];
        const int32_t f3 = f[3 * Step];
        const int32_t f5 = f[5 * Step];
        const int32_t f7 = f[7 * Step];
        const int32_t o0 = f1 * kC1 + f3 * kC3 + f5 * kC5 + f7 * kC7;
        const int32_t o1 = f1 * kC3 - f3 * kC7 - f5 * kC1 - f7 * kC5;
        const int32_t o2 = f1 * kC5 - f3 * kC1 + f5 * kC7 + f7 * kC3;
        const int32_t o3 = f1 * kC7 - f3 * kC5 + f5 * kC3 - f7 * kC1;
        x[0 * Step] = (sum + e2 + o0) >> shift;
        x[7 * Step] = (sum + e2 - o0) >> shift;
        x[1 * Step] = (difference + e6 + o1) >> shift;
        x[6 * Step] = (difference + e6 - o1) >> shift;
        x[2 * Step] = (difference - e6 + o2) >> shift;
        x[5 * Step] = (difference - e6 - o2) >> shift;
        x[3 * Step] = (sum - e2 + o3) >> shift;
        x[4 * Step] = (sum - e2 - o3) >> shift;
    }
}

// A block's coefficients, in raster order, and the rows that have any.
struct Block {
    alignas(32) std::array<int32_t, 64> values{};
    uint32_t rows = 0;
    bool hasOnlyDc = true;

    void clear() {
        values.fill(0);
        rows = 0;
        hasOnlyDc = true;
    }
    void set(int at, int value) {
        values[size_t(at)] = value;
        rows |= 1u << (at >> 3);
        hasOnlyDc = hasOnlyDc && at == 0;
    }
    void toSamples() {
        for (int row = 0; row < 8; ++row)
            if (rows >> row & 1)
                transform<1, 1>(values.data() + 8 * std::ptrdiff_t(row), values.data() + 8 * std::ptrdiff_t(row),
                                kCosineBits - kBetween);
        transform<8, 8>(values.data(), values.data(), kCosineBits + kBetween + 3);
    }
};

// The samples of a block, over what's there or added to it.
void store(Block &block, uint8_t *to, int pitch, bool adds) {
    if (block.hasOnlyDc) {
        const int value = (block.values[0] + 4) >> 3;
        for (int y = 0; y < 8; ++y, to += pitch)
            for (int x = 0; x < 8; ++x)
                to[x] = clamped(adds ? to[x] + value : value);
        return;
    }
    block.toSamples();
    const int32_t *from = block.values.data();
    for (int y = 0; y < 8; ++y, to += pitch, from += 8)
        for (int x = 0; x < 8; ++x)
            to[x] = clamped(adds ? to[x] + from[x] : from[x]);
}

// Square pictures of `Size` taken from a half-sample position, over what's
// there or averaged with it.
template<int Size, bool Averages>
void copySamples(const uint8_t *from, uint8_t *to, int pitch, int right, int below) {
    const auto put = [](uint8_t &at, int value) { at = uint8_t(Averages ? (at + value + 1) >> 1 : value); };
    const int under = below ? pitch : 0;
    for (int y = 0; y < Size; ++y, from += pitch, to += pitch) {
        if (!right && !below)
            for (int x = 0; x < Size; ++x)
                put(to[x], from[x]);
        else if (right && below)
            for (int x = 0; x < Size; ++x)
                put(to[x], (from[x] + from[x + 1] + from[x + under] + from[x + under + 1] + 2) >> 2);
        else
            for (int x = 0; x < Size; ++x)
                put(to[x], (from[x] + from[x + right + under] + 1) >> 1);
    }
}

// One plane's part of a macroblock, moved by a vector in half samples. A
// vector out of the picture, which none may have, is brought back into it.
template<int Size, bool Averages>
void predict(const std::vector<uint8_t> &from, std::vector<uint8_t> &to, int pitch, int height, int left, int top,
             int moveX, int moveY) {
    const int x = std::clamp(2 * left + moveX, 0, 2 * (pitch - Size));
    const int y = std::clamp(2 * top + moveY, 0, 2 * (height - Size));
    copySamples<Size, Averages>(from.data() + std::ptrdiff_t(y >> 1) * pitch + (x >> 1),
                                to.data() + std::ptrdiff_t(top) * pitch + left, pitch, x & 1, y & 1);
}

template<bool Averages>
void predictMacroblock(const Planes &from, Planes &to, int column, int row, int moveX, int moveY) {
    predict<16, Averages>(from.samples[0], to.samples[0], from.width, from.height, 16 * column, 16 * row, moveX, moveY);
    for (size_t plane = 1; plane < 3; ++plane)
        predict<8, Averages>(from.samples[plane], to.samples[plane], from.width / 2, from.height / 2, 8 * column,
                             8 * row, moveX / 2, moveY / 2);
}

// A picture header's forward_f_code or backward_f_code, and its vectors so far.
struct Motion {
    bool isWhole = false; // the vectors are in whole samples
    int extraBits = 0;
    int x = 0; // the last vector
    int y = 0;
};

} // namespace

bool Sequence::read(const uint8_t *data, size_t size) {
    // picture_rate's codes, in thousandths of a picture a second.
    constexpr double kRates[] = {0, 24000 / 1.001, 24000, 25000, 30000 / 1.001, 30000, 50000, 60000 / 1.001, 60000};
    Bits bits(data, size);
    width = int(bits.read(12));
    height = int(bits.read(12));
    bits.skip(4); // the samples' shape
    const uint32_t rate = bits.read(4);
    // The bit rate, a marker, the decoder's buffer and constrained_parameters_flag.
    bits.skip(18 + 1 + 10 + 1);
    const auto matrix = [&bits](std::array<uint8_t, 64> &to, const auto &usual) {
        const bool isGiven = bits.flag();
        for (size_t i = 0; i < 64; ++i)
            to[isGiven ? zigzag()[i] : i] = isGiven ? uint8_t(bits.read(8)) : usual(i);
    };
    matrix(intraMatrix, [](size_t i) { return kIntraMatrix[i]; });
    matrix(otherMatrix, [](size_t) { return uint8_t(16); });
    if (bits.isOver() || width == 0 || height == 0 || rate == 0 || rate >= std::size(kRates))
        return false;
    frameMs = 1e6 / kRates[rate];
    return true;
}

// Decodes a picture's slices. Reading stops at what's damaged, and goes on
// at the next slice.
class VideoDecoder::Slice {
public:
    Slice(const Sequence &sequence, PictureType type, Motion forward, Motion backward, const Planes *before,
          const Planes *after, Planes &to)
        : _sequence(sequence), _type(type), _forward(forward), _backward(backward), _before(before), _after(after),
          _to(to), _columns(to.width / 16), _rows(to.height / 16) {}

    void decode(const uint8_t *data, size_t size, int row) {
        Bits bits(data, size);
        _quantiser = int(bits.read(5));
        while (bits.flag()) // extra_information_slice
            bits.skip(8);
        forgetVectors();
        forgetDc();
        _lastFlags = 0;
        int address = row * _columns - 1;
        for (bool isFirst = true; !bits.isOver() && bits.peek(23) != 0; isFirst = false) {
            int step = 0;
            if (!readStep(bits, step) || step >= _columns * _rows - address)
                return;
            // Those before a slice's first are others' slices.
            if (!isFirst && !skip(address + 1, step - 1))
                return;
            address += step;
            if (!macroblock(bits, address))
                return;
        }
    }

private:
    static bool readStep(Bits &bits, int &step) {
        int code = 0;
        do {
            if (!tables().address.read(bits, code))
                return false;
            step += code == kEscape ? 33 : code == kStuffing ? 0 : code;
        } while (code == kEscape || code == kStuffing);
        return true;
    }

    void forgetVectors() { _forward.x = _forward.y = _backward.x = _backward.y = 0; }
    void forgetDc() { _dc.fill(128); }

    // Macroblocks left out: a P picture's are as they were, a B's are made as the one before them.
    bool skip(int address, int count) {
        if (count == 0)
            return true;
        if (_type == kIntra)
            return false;
        forgetDc();
        if (_type == kPredicted) {
            forgetVectors();
            _lastFlags = kHasForward;
        }
        for (int i = 0; i < count; ++i)
            predictFrom(_lastFlags, address + i);
        return true;
    }

    void predictFrom(int flags, int address) {
        const int column = address % _columns;
        const int row = address / _columns;
        const auto scaled = [](const Motion &m, int v) { return m.isWhole ? 2 * v : v; };
        const auto from = [&](const Planes &planes, const Motion &m, bool averages) {
            (averages ? predictMacroblock<true> : predictMacroblock<false>)(planes, _to, column, row, scaled(m, m.x),
                                                                            scaled(m, m.y));
        };
        if (flags & kHasForward)
            from(*_before, _forward, false);
        if (flags & kHasBackward)
            from(*_after, _backward, (flags & kHasForward) != 0);
    }

    static bool readMove(Bits &bits, int extraBits, int &at) {
        int code = 0;
        if (!tables().motion.read(bits, code))
            return false;
        if (code == 0)
            return true;
        const bool isNegative = bits.flag();
        const int distance = ((code - 1) << extraBits) + (extraBits ? int(bits.read(extraBits)) : 0) + 1;
        const int range = 16 << extraBits;
        at += isNegative ? -distance : distance;
        if (at < -range)
            at += 2 * range;
        else if (at >= range)
            at -= 2 * range;
        return true;
    }

    static bool readVector(Bits &bits, Motion &motion) {
        return readMove(bits, motion.extraBits, motion.x) && readMove(bits, motion.extraBits, motion.y);
    }

    bool macroblock(Bits &bits, int address) {
        const Tables &t = tables();
        int flags = 0;
        const bool known = _type == kIntra       ? t.intraTypes.read(bits, flags)
                           : _type == kPredicted ? t.predictedTypes.read(bits, flags)
                                                 : t.bidirectionalTypes.read(bits, flags);
        if (!known)
            return false;
        if (flags & kHasQuant)
            _quantiser = int(bits.read(5));
        if (flags & kHasForward && !readVector(bits, _forward))
            return false;
        if (flags & kHasBackward && !readVector(bits, _backward))
            return false;
        int pattern = 0;
        if (flags & kHasPattern && !t.pattern.read(bits, pattern))
            return false;
        if (flags & kHasIntra) {
            forgetVectors();
            pattern = 0x3f;
        } else {
            forgetDc();
            if (_type == kPredicted && !(flags & kHasForward)) {
                forgetVectors();
                flags |= kHasForward;
            }
            predictFrom(flags, address);
        }
        _lastFlags = flags;
        for (int i = 0; i < 6; ++i)
            if (pattern >> (5 - i) & 1 && !block(bits, address, i, (flags & kHasIntra) != 0))
                return false;
        return true;
    }

    // Four of luma, then Cb's and Cr's.
    bool block(Bits &bits, int address, int number, bool isIntra) {
        const size_t plane = number < 4 ? 0 : size_t(number) - 3;
        const int pitch = plane ? _to.width / 2 : _to.width;
        const int column = address % _columns;
        const int row = address / _columns;
        const int left = plane ? 8 * column : 16 * column + 8 * (number & 1);
        const int top = plane ? 8 * row : 16 * row + 8 * (number >> 1);
        _block.clear();
        if (!(isIntra ? readDc(bits, plane) && readCoefficients(bits, true) : readCoefficients(bits, false)))
            return false;
        store(_block, _to.samples[plane].data() + std::ptrdiff_t(top) * pitch + left, pitch, !isIntra);
        return true;
    }

    bool readDc(Bits &bits, size_t plane) {
        int size = 0;
        if (!(plane ? tables().chromaDcSizes.read(bits, size) : tables().lumaDcSizes.read(bits, size)))
            return false;
        if (size) {
            const int value = int(bits.read(size));
            const int half = 1 << (size - 1);
            _dc[plane] += value >= half ? value : value + 1 - 2 * half;
        }
        _block.set(0, std::clamp(_dc[plane], 0, 255) * 8);
        return true;
    }

    bool readCoefficients(Bits &bits, bool isIntra) {
        const Tables &t = tables();
        const std::array<uint8_t, 64> &matrix = isIntra ? _sequence.intraMatrix : _sequence.otherMatrix;
        int at = isIntra ? 1 : 0;
        // A block that isn't intra can't be empty, so a run of 0 and a
        // level of 1 is a bit shorter at its start (B.14, note 2).
        if (!isIntra && bits.peek(1)) {
            bits.skip(1);
            put(0, bits.flag() ? -1 : 1, matrix, isIntra);
            at = 1;
        }
        while (true) {
            const AcEntry entry = t.coefficients[bits.peek(16)];
            if (entry.length == 0)
                return false;
            bits.skip(entry.length);
            if (entry.run == 0xff)
                return true;
            int run = entry.run;
            int level = entry.level;
            if (level == 0) {
                // The escape: a run in 6 bits, then a level in 8 or, for
                // those past 127 either way, 16 (D.9.3).
                run = int(bits.read(6));
                level = int(bits.read(8));
                if (level == 0)
                    level = int(bits.read(8));
                else if (level == 128)
                    level = int(bits.read(8)) - 256;
                else if (level > 128)
                    level -= 256;
            } else if (bits.flag()) {
                level = -level;
            }
            at += run;
            if (at > 63)
                return false;
            put(t.scan[size_t(at)], level, matrix, isIntra);
            ++at;
        }
    }

    // Puts a coefficient in its place, as it was before it was quantised;
    // made odd, towards 0, as decoders' inverse DCTs agree best on those (D.9.1).
    void put(int at, int level, const std::array<uint8_t, 64> &matrix, bool isIntra) {
        const int doubled = 2 * std::abs(level) + (isIntra || level == 0 ? 0 : 1);
        int value = doubled * _quantiser * matrix[size_t(at)] / 16;
        if (value && !(value & 1))
            --value;
        _block.set(at, std::clamp(level < 0 ? -value : value, -2048, 2047));
    }

    const Sequence &_sequence;
    PictureType _type;
    Motion _forward;
    Motion _backward;
    const Planes *_before;
    const Planes *_after;
    Planes &_to;
    int _columns;
    int _rows;
    int _quantiser = 0;
    int _lastFlags = 0;
    std::array<int, 3> _dc{}; // the last of each plane
    Block _block;
};

void VideoDecoder::setSequence(const Sequence &sequence) {
    _sequence = sequence;
    const int width = (sequence.width + 15) / 16 * 16;
    const int height = (sequence.height + 15) / 16 * 16;
    if (_frames[0].width == width && _frames[0].height == height)
        return;
    forget();
    for (Planes &each : _frames) {
        each.width = width;
        each.height = height;
        const size_t luma = uint32_t(width) * uint32_t(height);
        each.samples[0].assign(luma, 16); // black
        each.samples[1].assign(luma / 4, 128);
        each.samples[2].assign(luma / 4, 128);
    }
}

bool VideoDecoder::decode(const uint8_t *data, size_t size) {
    constexpr uint8_t kLastSlice = 0xaf;
    Bits bits(data, size);
    bits.skip(10); // where it's shown among its group
    const auto type = PictureType(bits.read(3));
    bits.skip(16); // how full the decoder's buffer is
    const auto motion = [&bits] {
        Motion m;
        m.isWhole = bits.flag();
        m.extraBits = int(bits.read(3)) - 1;
        return m;
    };
    Motion forward;
    Motion backward;
    if (type == kPredicted || type == kBidirectional)
        forward = motion();
    if (type == kBidirectional)
        backward = motion();
    if (type < kIntra || type > kBidirectional || _frames[0].width == 0 || forward.extraBits < 0 ||
        backward.extraBits < 0 || (type != kIntra && _references == 0))
        return false;

    const int target = 3 - _older - _newer; // neither of the two
    Planes &to = _frames[size_t(target)];
    // A B picture between its group's first two may be made from the later alone.
    const int before = type == kBidirectional && _references == 2 ? _older : _newer;
    if (_references)
        to.samples = _frames[size_t(before)].samples;
    Slice slice(_sequence, type, forward, backward, &_frames[size_t(before)], &_frames[size_t(_newer)], to);
    // Each slice goes from its start code, which is its row from 1, to the next.
    const uint8_t *end = data + size;
    const auto next = [end](const uint8_t *from) {
        constexpr uint8_t kPrefix[] = {0, 0, 1};
        return std::search(from, end, std::begin(kPrefix), std::end(kPrefix));
    };
    for (const uint8_t *at = next(data); end - at > 4;) {
        const uint8_t code = at[3];
        const uint8_t *after = next(at + 4);
        if (code >= 1 && code <= kLastSlice && code <= to.height / 16)
            slice.decode(at + 4, size_t(after - at - 4), code - 1);
        at = after;
    }
    _current = target;
    if (type != kBidirectional) {
        _older = _newer;
        _newer = target;
        _references = std::min(_references + 1, 2);
    }
    return true;
}

void toSurface(const Planes &planes, int width, int height, Surface &out) {
    constexpr int kBits = 16;
    constexpr int kHalf = 1 << (kBits - 1);
    // BT.601's: luma from 16 to 235, chroma 112 either side of 128.
    constexpr int kLuma = 76309; // 255 / 219
    constexpr int kRedCr = 104597;
    constexpr int kGreenCb = 25675;
    constexpr int kGreenCr = 53279;
    constexpr int kBlueCb = 132201;
    width = std::min(width, planes.width);
    height = std::min(height, planes.height);
    if (out.w != width || out.h != height || out.format != PixelFormat::kRGBA32)
        out.create(width, height, PixelFormat::kRGBA32);
    for (int y = 0; y < height; ++y) {
        const uint8_t *luma = planes.samples[0].data() + std::ptrdiff_t(y) * planes.width;
        const std::ptrdiff_t chroma = std::ptrdiff_t(y / 2) * (planes.width / 2);
        const uint8_t *cb = planes.samples[1].data() + chroma;
        const uint8_t *cr = planes.samples[2].data() + chroma;
        uint8_t *to = out.row(y);
        for (int x = 0; x < width; ++x, to += 4) {
            const int light = (luma[x] - 16) * kLuma + kHalf;
            const int u = cb[x / 2] - 128;
            const int v = cr[x / 2] - 128;
            to[0] = clamped((light + v * kRedCr) >> kBits);
            to[1] = clamped((light - u * kGreenCb - v * kGreenCr) >> kBits);
            to[2] = clamped((light + u * kBlueCb) >> kBits);
            to[3] = 255;
        }
    }
}

} // namespace reluva::mpeg1
