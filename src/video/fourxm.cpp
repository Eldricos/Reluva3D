// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/fourxm.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <utility>

namespace reluva::fourxm {

namespace {

uint32_t le32(const uint8_t *p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

uint16_t le16(const uint8_t *p) {
    return static_cast<uint16_t>(p[0] | p[1] << 8);
}

constexpr uint32_t tag(const char (&s)[5]) {
    return uint32_t(uint8_t(s[0])) | uint32_t(uint8_t(s[1])) << 8 | uint32_t(uint8_t(s[2])) << 16 |
           uint32_t(uint8_t(s[3])) << 24;
}

// The coefficients' order in the stream (0x48933c).
constexpr std::array<uint8_t, 64> kZigzag = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
    41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
    30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};

// Each coefficient's multiplier, in the block's own order (0x48963c): one
// table for every block, luma and colour.
constexpr std::array<int32_t, 64> kQuant = {
    16, 15, 13, 19, 24, 31, 28, 17, 17, 23, 25, 31, 36, 63, 45, 21, 18, 24, 27, 37, 52, 59,
    49, 20, 16, 28, 34, 40, 60, 80, 51, 20, 18, 31, 48, 66, 68, 86, 56, 21, 19, 38, 56, 59,
    64, 64, 48, 20, 27, 48, 55, 55, 56, 51, 35, 15, 20, 35, 34, 32, 31, 22, 15, 8,
};

// Which of the 4096 moves (sorted, see motionTable()) each motion byte means:
// the game picks every exp(i * 0.0213279) - 1th, skipping repeats, until it
// has 256 (0x461463). Kept as numbers so no platform's exp() can move one.
constexpr std::array<uint16_t, 256> kMotionPicks = {
    0,    1,    2,    3,    4,    5,    6,    7,    8,    9,    10,   11,   12,   13,   14,   15,   16,   17,   18,
    19,   20,   21,   22,   23,   24,   25,   26,   27,   28,   29,   30,   31,   32,   33,   34,   35,   36,   37,
    38,   39,   40,   41,   42,   43,   44,   45,   46,   47,   48,   49,   50,   51,   52,   54,   55,   56,   57,
    59,   60,   61,   63,   64,   65,   67,   68,   70,   71,   73,   74,   76,   78,   79,   81,   83,   85,   87,
    89,   90,   92,   94,   97,   99,   101,  103,  105,  108,  110,  112,  115,  117,  120,  122,  125,  128,  131,
    134,  136,  139,  142,  146,  149,  152,  155,  159,  162,  166,  169,  173,  177,  180,  184,  188,  193,  197,
    201,  205,  210,  214,  219,  224,  229,  234,  239,  244,  249,  255,  260,  266,  271,  277,  283,  289,  296,
    302,  309,  315,  322,  329,  336,  344,  351,  359,  366,  374,  382,  391,  399,  408,  417,  426,  435,  444,
    454,  464,  474,  484,  494,  505,  516,  527,  539,  550,  562,  574,  587,  599,  612,  626,  639,  653,  667,
    681,  696,  711,  727,  742,  758,  775,  791,  808,  826,  844,  862,  881,  900,  919,  939,  959,  980,  1001,
    1023, 1045, 1067, 1090, 1114, 1138, 1162, 1187, 1213, 1239, 1266, 1293, 1321, 1350, 1379, 1409, 1439, 1470, 1502,
    1534, 1567, 1601, 1636, 1671, 1707, 1744, 1782, 1820, 1859, 1899, 1940, 1982, 2025, 2069, 2113, 2159, 2205, 2253,
    2302, 2351, 2402, 2454, 2507, 2561, 2616, 2672, 2730, 2789, 2849, 2911, 2973, 3037, 3103, 3170, 3238, 3308, 3379,
    3452, 3527, 3603, 3681, 3760, 3841, 3924, 4008, 4095,
};

struct Move {
    int dx;
    int dy;
};

// The 256 moves: of every (dx, dy) from -32 to 31, nearest first, then by
// dy, then dx (0x461406), those picked.
std::array<Move, 256> pickMoves() {
    std::vector<Move> moves;
    moves.reserve(4096);
    for (int dy = -32; dy < 32; ++dy)
        for (int dx = -32; dx < 32; ++dx)
            moves.push_back({dx, dy});
    std::stable_sort(moves.begin(), moves.end(), [](const Move &a, const Move &b) {
        return a.dx * a.dx + a.dy * a.dy < b.dx * b.dx + b.dy * b.dy;
    });
    std::array<Move, 256> picked{};
    for (size_t i = 0; i < picked.size(); ++i)
        picked[i] = moves[kMotionPicks[i]];
    return picked;
}

// They as offsets in pixels in a picture `width` wide.
std::array<int32_t, 256> motionTable(int width) {
    static const std::array<Move, 256> kMoves = pickMoves();
    std::array<int32_t, 256> table{};
    for (size_t i = 0; i < table.size(); ++i)
        table[i] = kMoves[i].dy * width + kMoves[i].dx;
    return table;
}

// The intra frame's bytes of run and size symbols, Huffman-coded as the
// pictures' are (0x465930): a table of counts, then the codes, MSB first in
// little-endian 32-bit words, until symbol 256.
bool readSymbols(const uint8_t *data, size_t size, std::vector<uint8_t> &out) {
    std::array<uint32_t, 513> counts{};
    std::array<uint16_t, 513> lighter{};
    std::array<uint16_t, 513> heavier{};
    size_t at = 0;
    auto byte = [&](uint8_t &v) {
        if (at >= size)
            return false;
        v = data[at++];
        return true;
    };
    uint8_t first = 0;
    uint8_t last = 0;
    if (!byte(first) || !byte(last))
        return false;
    for (;;) {
        for (int s = first; s <= last; ++s) {
            uint8_t c = 0;
            if (!byte(c))
                return false;
            counts[size_t(s)] = c;
        }
        if (!byte(first))
            return false;
        if (first == 0)
            break;
        if (!byte(last))
            return false;
    }
    counts[256] = 1;
    at = (at + 3) & ~size_t(3);

    // Joins the two lightest, ties to the lower number, until one is left
    // (0x465590).
    int nodes = 257;
    for (;;) {
        int lightest = -1;
        int next = -1;
        for (int i = 0; i < nodes; ++i) {
            if (!counts[size_t(i)])
                continue;
            if (lightest < 0 || counts[size_t(i)] < counts[size_t(lightest)]) {
                next = lightest;
                lightest = i;
            } else if (next < 0 || counts[size_t(i)] < counts[size_t(next)]) {
                next = i;
            }
        }
        if (next < 0)
            break;
        counts[size_t(nodes)] = counts[size_t(lightest)] + counts[size_t(next)];
        counts[size_t(lightest)] = counts[size_t(next)] = 0;
        lighter[size_t(nodes)] = static_cast<uint16_t>(lightest);
        heavier[size_t(nodes)] = static_cast<uint16_t>(next);
        ++nodes;
    }
    const int root = nodes - 1;

    uint32_t mask = 0x80000000;
    out.clear();
    for (;;) {
        int n = root;
        while (n > 256) {
            if (at + 4 > size)
                return false;
            const bool one = le32(data + at) & mask;
            mask >>= 1;
            if (!mask) {
                mask = 0x80000000;
                at += 4;
            }
            n = one ? heavier[size_t(n)] : lighter[size_t(n)];
        }
        if (n == 256)
            return true;
        out.push_back(static_cast<uint8_t>(n));
    }
}

// The intra frame's coefficient bits: MSB first, in bytes (0x4646a0).
class ByteBits {
public:
    ByteBits(const uint8_t *data, size_t size) : _data(data), _size(size) {}

    uint32_t read(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i, ++_pos) {
            const size_t byte = _pos >> 3;
            const int bit = byte < _size ? (_data[byte] >> (7 - (_pos & 7))) & 1 : 0;
            v = v << 1 | uint32_t(bit);
        }
        return v;
    }

    bool overran() const { return _pos > _size * 8; }

private:
    const uint8_t *_data;
    size_t _size;
    size_t _pos = 0;
};

// A value of `n` bits, JPEG's way: a clear top bit means negative (0x4647a0).
int32_t extend(uint32_t v, int n) {
    if (n == 0)
        return 0;
    const int32_t x = static_cast<int32_t>(v);
    return v & (1u << (n - 1)) ? x : x + 1 - (1 << n);
}

// x * k as the game's 32-bit multiplies wrap, then >> 16.
int32_t scaled(int32_t x, int32_t k) {
    return static_cast<int32_t>(static_cast<uint32_t>(x) * static_cast<uint32_t>(k)) >> 16;
}

// One pass of the inverse transform over 8 values `step` apart (0x464d70):
// the AAN butterflies in 16.16 fixed point, as the game rounds them.
void idctPass(int32_t *v, int step, int shift) {
    const int32_t s0 = v[0];
    const int32_t s1 = v[step];
    const int32_t s2 = v[2 * step];
    const int32_t s3 = v[3 * step];
    const int32_t s4 = v[4 * step];
    const int32_t s5 = v[5 * step];
    const int32_t s6 = v[6 * step];
    const int32_t s7 = v[7 * step];
    const int32_t even0 = (s2 + s6) + (s0 + s4);
    const int32_t even3 = (s0 + s4) - (s2 + s6);
    const int32_t t = scaled(s2 - s6, 92682) - (s2 + s6);
    const int32_t even1 = (s0 - s4) + t;
    const int32_t even2 = (s0 - s4) - t;
    const int32_t z13 = s3 + s5;
    const int32_t z10 = s5 - s3;
    const int32_t z11 = s1 + s7;
    const int32_t z12 = s1 - s7;
    const int32_t odd7 = z11 + z13;
    const int32_t z5 = scaled(z12 + z10, 121095);
    const int32_t odd6 = scaled(z10, -171254) - odd7 + z5;
    const int32_t odd5 = scaled(z11 - z13, 92682) - odd6;
    const int32_t odd4 = scaled(z12, 70936) - z5 + odd5;
    v[0] = (odd7 + even0) >> shift;
    v[step] = (odd6 + even1) >> shift;
    v[2 * step] = (odd5 + even2) >> shift;
    v[3 * step] = (even3 - odd4) >> shift;
    v[4 * step] = (odd4 + even3) >> shift;
    v[5 * step] = (even2 - odd5) >> shift;
    v[6 * step] = (even1 - odd6) >> shift;
    v[7 * step] = (even0 - odd7) >> shift;
}

} // namespace

void inverseTransform(int32_t *block) {
    for (size_t k = 0; k < 64; ++k)
        block[k] = static_cast<int32_t>(static_cast<uint32_t>(block[k]) * static_cast<uint32_t>(kQuant[k]));
    for (int x = 0; x < 8; ++x)
        idctPass(block + x, 8, 0);
    for (int y = 0; y < 8; ++y)
        idctPass(block + y * 8, 1, 6);
}

Error decodeIntraFrame(const uint8_t *data, size_t size, int width, int height, uint16_t *out) {
    if (width <= 0 || height <= 0 || width % 16 || height % 16)
        return Error::fail("4xm: an intra frame's size isn't a multiple of 16");
    if (size < 4)
        return Error::fail("4xm: an intra frame is cut short");
    const size_t bitsSize = le32(data);
    if (bitsSize > size - 4 || size - 4 - bitsSize < 8)
        return Error::fail("4xm: an intra frame is cut short");
    std::vector<uint8_t> symbols;
    const size_t symbolsAt = 4 + bitsSize + 8;
    if (!readSymbols(data + symbolsAt, size - symbolsAt, symbols))
        return Error::fail("4xm: an intra frame's symbols are cut short");
    ByteBits bits(data + 4, bitsSize);
    size_t next = 0;

    // One DC prediction runs through every block of the frame, luma and
    // colour alike (0x464900).
    int16_t dc = 0;
    std::array<int32_t, 6 * 64> blocks{};
    for (int my = 0; my < height; my += 16) {
        for (int mx = 0; mx < width; mx += 16) {
            // Four luma blocks (left to right, top to bottom), then the two
            // colour planes at half size.
            for (int b = 0; b < 6; ++b) {
                int32_t *block = blocks.data() + b * 64;
                std::fill(block, block + 64, 0);
                if (next >= symbols.size())
                    return Error::fail("4xm: an intra frame runs out of symbols");
                const int dcBits = symbols[next++] & 15;
                dc = static_cast<int16_t>(dc + extend(bits.read(dcBits), dcBits));
                block[0] = dc;
                for (int i = 1; i < 64;) {
                    if (next >= symbols.size())
                        return Error::fail("4xm: an intra frame runs out of symbols");
                    const uint8_t s = symbols[next++];
                    if (s == 0)
                        break;
                    if (s == 0xf0) {
                        i += 16;
                        continue;
                    }
                    i += s >> 4;
                    if (i >= 64)
                        return Error::fail("4xm: a block runs past its 64 coefficients");
                    const int n = s & 15;
                    block[kZigzag[size_t(i)]] = static_cast<int16_t>(extend(bits.read(n), n));
                    ++i;
                }
                inverseTransform(block);
            }
            // To 5-6-5 with no clamping, as the game does (0x465150): red
            // from Y + V, green from Y - (U + V) / 2, blue from Y + 2U.
            const int32_t *u = blocks.data() + 4 * 64;
            const int32_t *v = blocks.data() + 5 * 64;
            for (int py = 0; py < 16; ++py) {
                uint16_t *row = out + size_t(my + py) * size_t(width) + size_t(mx);
                for (int px = 0; px < 16; ++px) {
                    const int32_t y = blocks[size_t(((py >> 3) * 2 + (px >> 3)) * 64 + (py & 7) * 8 + (px & 7))] + 0x80;
                    const size_t c = size_t((py >> 1) * 8 + (px >> 1));
                    const int32_t red = (y + v[c]) & 0xf8;
                    const int32_t green = (y - ((u[c] + v[c]) >> 1)) & 0x1ffc;
                    const int32_t blue = (y + 2 * u[c]) >> 3;
                    row[px] = static_cast<uint16_t>((red << 8) + (green << 3) + blue);
                }
            }
        }
    }
    if (bits.overran())
        return Error::fail("4xm: an intra frame's bits are cut short");
    return Error::success();
}

namespace {

// A predicted frame's three streams (the code the game builds at load,
// 0x48637c): bits that pick each block's way, MSB first in 32-bit words; a
// byte per move; and 16-bit colours and differences.
class PredictedFrame {
public:
    PredictedFrame(const uint8_t *data, size_t size, int width, int height, const uint16_t *previous, uint16_t *out)
        : _width(width), _pixels(size_t(width) * size_t(height)), _previous(previous), _out(out),
          _moves(motionTable(width)) {
        if (size < 0x14)
            return;
        const size_t bitsSize = le32(data + 8);
        const size_t wordsSize = le32(data + 12);
        if (bitsSize > size - 0x14 || wordsSize > size - 0x14 - bitsSize)
            return;
        _bits = data + 0x14;
        _bitsEnd = _bits + bitsSize;
        _words = _bitsEnd;
        _wordsEnd = _words + wordsSize;
        _bytes = _wordsEnd;
        _bytesEnd = data + size;
        _ok = true;
    }

    bool ok() const { return _ok; }

    void block(size_t at, int w, int h) {
        if (!_ok)
            return;
        // Two-pixel blocks don't split; they have a way of their own instead.
        const bool pair = w * h == 2;
        if (!bit())
            return copy(at, w, h, move(), 0);
        if (h > 1 && !pair && !bit()) {
            block(at, w, h / 2);
            block(at + size_t(h / 2) * size_t(_width), w, h / 2);
            return;
        }
        if (w > 1 && !pair && !bit()) {
            block(at, w / 2, h);
            block(at + size_t(w / 2), w / 2, h);
            return;
        }
        // The block keeps what the frame before last left there.
        if (!bit())
            return;
        if (!bit()) {
            const int32_t m = move();
            return copy(at, w, h, m, word());
        }
        if (pair && bit()) {
            const uint16_t first = word();
            const uint16_t second = word();
            put(at, first);
            put(at + (w == 2 ? 1 : size_t(_width)), second);
            return;
        }
        const uint16_t c = word();
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                put(at + size_t(y) * size_t(_width) + size_t(x), c);
    }

private:
    bool bit() {
        if (_bits + 4 > _bitsEnd) {
            _ok = false;
            return false;
        }
        const bool one = le32(_bits) & _mask;
        _mask >>= 1;
        if (!_mask) {
            _mask = 0x80000000;
            _bits += 4;
        }
        return one;
    }

    int32_t move() {
        if (_bytes >= _bytesEnd) {
            _ok = false;
            return 0;
        }
        return _moves[*_bytes++];
    }

    uint16_t word() {
        if (_words + 2 > _wordsEnd) {
            _ok = false;
            return 0;
        }
        const uint16_t v = le16(_words);
        _words += 2;
        return v;
    }

    void put(size_t at, uint16_t v) {
        if (at < _pixels)
            _out[at] = v;
    }

    // From the frame before, moved, plus `add` on every pixel. The game adds
    // to two pixels at once as one 32-bit word, so the left one's carry runs
    // into the right one's; a block one pixel wide adds 16 bits alone.
    void copy(size_t at, int w, int h, int32_t m, uint16_t add) {
        if (!_ok)
            return;
        const int64_t from = int64_t(at) + m;
        const int64_t last = from + int64_t(h - 1) * _width + (w - 1);
        if (from < 0 || last >= int64_t(_pixels)) {
            _ok = false;
            return;
        }
        for (int y = 0; y < h; ++y) {
            const uint16_t *src = _previous + from + int64_t(y) * _width;
            uint16_t *dst = _out + at + size_t(y) * size_t(_width);
            if (w == 1) {
                dst[0] = static_cast<uint16_t>(src[0] + add);
                continue;
            }
            for (int x = 0; x < w; x += 2) {
                const uint32_t pair = (uint32_t(src[x]) | uint32_t(src[x + 1]) << 16) + (uint32_t(add) * 0x10001u);
                dst[x] = static_cast<uint16_t>(pair);
                dst[x + 1] = static_cast<uint16_t>(pair >> 16);
            }
        }
    }

    int _width;
    size_t _pixels;
    const uint16_t *_previous;
    uint16_t *_out;
    std::array<int32_t, 256> _moves;
    bool _ok = false;
    const uint8_t *_bits = nullptr;
    const uint8_t *_bitsEnd = nullptr;
    uint32_t _mask = 0x80000000;
    const uint8_t *_words = nullptr;
    const uint8_t *_wordsEnd = nullptr;
    const uint8_t *_bytes = nullptr;
    const uint8_t *_bytesEnd = nullptr;
};

} // namespace

Error decodePredictedFrame(const uint8_t *data, size_t size, int width, int height, const uint16_t *previous,
                           uint16_t *out) {
    if (width <= 0 || height <= 0 || width % 8 || height % 8)
        return Error::fail("4xm: a predicted frame's size isn't a multiple of 8");
    PredictedFrame frame(data, size, width, height, previous, out);
    for (int y = 0; y < height && frame.ok(); y += 8)
        for (int x = 0; x < width && frame.ok(); x += 8)
            frame.block(size_t(y) * size_t(width) + size_t(x), 8, 8);
    if (!frame.ok())
        return Error::fail("4xm: a predicted frame is cut short or moves outside the picture");
    return Error::success();
}

namespace {

constexpr std::array<int32_t, 89> kSteps = {
    7,    8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,    28,
    31,   34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
    130,  143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,   494,
    544,  598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
    2272, 2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22358, 24633, 27086, 29794, 32767,
};

constexpr std::array<int32_t, 8> kIndexMoves = {-1, -1, -1, -1, 2, 4, 6, 8};

// The bytes `count` nibbles take, in whole 32-bit words.
size_t adpcmBytes(int count) {
    return (size_t(count) + 7) / 8 * 4;
}

// One channel's `count` nibbles, low nibble first in little-endian 32-bit
// words (0x462fb0). The difference is (step / 2 + n * step) / 8, from a
// table the game builds (0x463040); the sample wraps at 16 bits.
bool decodeChannel(const uint8_t *data, size_t size, int count, uint16_t sample, int index, int16_t *out, int stride) {
    if (index < 0 || index > 88 || adpcmBytes(count) > size)
        return false;
    for (int i = 0; i < count; ++i) {
        const int nibble = int(le32(data + size_t(i >> 3) * 4) >> ((i & 7) * 4)) & 15;
        const int32_t step = kSteps[size_t(index)];
        const int32_t diff = (step / 2 + (nibble & 7) * step) / 8;
        sample = static_cast<uint16_t>(sample + (nibble & 8 ? -diff : diff));
        index += kIndexMoves[size_t(nibble & 7)];
        index = index < 0 ? 0 : index > 88 ? 88 : index;
        out[size_t(i) * size_t(stride)] = static_cast<int16_t>(sample);
    }
    return true;
}

} // namespace

Error decodeAdpcm(const uint8_t *data, size_t size, int count, bool stereo, std::vector<int16_t> &out) {
    const size_t start = out.size();
    if (count <= 0)
        return Error::success();
    if (!stereo) {
        if (size < 4 || adpcmBytes(count) > size - 4)
            return Error::fail("4xm: a sound chunk is cut short");
        out.resize(start + size_t(count));
        if (!decodeChannel(data + 4, size - 4, count, le16(data), int16_t(le16(data + 2)), out.data() + start, 1))
            return Error::fail("4xm: a sound chunk is cut short");
        return Error::success();
    }
    // Both channels' first samples, then both indices, then all the left
    // channel's nibbles, then the right's from the next whole word (0x464114).
    if (size < 8)
        return Error::fail("4xm: a sound chunk is cut short");
    const size_t rightAt = 8 + ((size_t(count) + 7) >> 1 & ~size_t(3));
    if (rightAt > size)
        return Error::fail("4xm: a sound chunk is cut short");
    out.resize(start + size_t(count) * 2);
    int16_t *samples = out.data() + start;
    if (!decodeChannel(data + 8, rightAt - 8, count, le16(data), int16_t(le16(data + 4)), samples, 2) ||
        !decodeChannel(data + rightAt, size - rightAt, count, le16(data + 2), int16_t(le16(data + 6)), samples + 1, 2))
        return Error::fail("4xm: a sound chunk is cut short");
    return Error::success();
}

Error Decoder::open(std::vector<uint8_t> file, int soundTrack) {
    _file = std::move(file);
    _frames.clear();
    _pieces.clear();
    _audio.clear();
    _next = 0;
    _width = _height = 0;
    _audioType = -1;
    _audioTrack = 0;
    int sounds = 0;
    if (_file.size() < 12 || le32(_file.data()) != tag("RIFF") || le32(_file.data() + 8) != tag("4XMV"))
        return Error::fail("4xm: not a 4X movie");

    // Walks the lists; a chunk's data is padded to an even size.
    bool bad = false;
    constexpr int kMostDepth = 8; // of lists in lists
    auto walk = [&](auto &self, size_t at, size_t end, bool inFrame, int depth) -> void {
        while (at + 8 <= end) {
            const uint32_t id = le32(_file.data() + at);
            const size_t size = le32(_file.data() + at + 4);
            const size_t body = at + 8;
            if (size > end - body) {
                bad = true;
                return;
            }
            if (id == tag("LIST") && size >= 4) {
                if (depth == kMostDepth) {
                    bad = true;
                    return;
                }
                const uint32_t kind = le32(_file.data() + body);
                if (kind == tag("FRAM"))
                    _frames.emplace_back();
                self(self, body + 4, body + size, kind == tag("FRAM"), depth + 1);
            } else if (inFrame) {
                _frames.back().push_back({id, body, size});
            } else if (id == tag("std_") && size >= 8) {
                float rate = 0;
                std::memcpy(&rate, _file.data() + body + 4, 4);
                if (rate > 0 && rate < 1000)
                    _frameRate = rate;
            } else if (id == tag("vtrk") && size >= 36 && !_width) {
                _width = static_cast<int>(le32(_file.data() + body + 28));
                _height = static_cast<int>(le32(_file.data() + body + 32));
            } else if (id == tag("strk") && size >= 40 && sounds++ == soundTrack) {
                // Its number first, which its chunks give (the game's player, 0x461d00).
                _audioTrack = le32(_file.data() + body);
                _audioType = static_cast<int>(le32(_file.data() + body + 4));
                _audioChannels = static_cast<int>(le32(_file.data() + body + 28));
                _audioRate = static_cast<int>(le32(_file.data() + body + 32));
                _audioBits = static_cast<int>(le32(_file.data() + body + 36));
            }
            at = body + size + (size & 1);
        }
    };
    walk(walk, 12, _file.size(), false, 0);
    if (bad && _frames.empty())
        return Error::fail("4xm: a chunk runs past the end");
    if (_width <= 0 || _height <= 0 || _width % 16 || _height % 16 || _width > 4096 || _height > 4096)
        return Error::fail("4xm: no video track of a size it can show");
    if (_audioType != 0 && _audioType != 1)
        _audioType = -1;
    if (_audioType >= 0 && (_audioBits != 16 || (_audioChannels != 1 && _audioChannels != 2)))
        _audioType = -1;
    _shown.assign(size_t(_width) * size_t(_height), 0);
    _other = _shown;
    return Error::success();
}

Error Decoder::decodeNextFrame() {
    if (endOfVideo())
        return Error::fail("4xm: no more frames");
    const int index = _next++;
    for (const Chunk &chunk : _frames[size_t(index)]) {
        const uint8_t *data = _file.data() + chunk.at;
        // Every chunk starts with its track's number; there is one video track.
        if (chunk.size < 4)
            continue;
        const uint32_t track = le32(data);
        data += 4;
        const size_t size = chunk.size - 4;
        if (chunk.tag == tag("ifrm")) {
            if (Error e = decodeIntraFrame(data, size, _width, _height, _other.data()))
                return e;
            std::swap(_shown, _other);
        } else if (chunk.tag == tag("pfrm")) {
            if (Error e = decodePredictedFrame(data, size, _width, _height, _shown.data(), _other.data()))
                return e;
            std::swap(_shown, _other);
        } else if (chunk.tag == tag("cfrm") && size >= 8) {
            // A predicted frame in pieces, sent ahead in earlier frames; it
            // is decoded when a piece comes in the frame it is for
            // (0x461f20).
            const uint32_t frame = le32(data);
            std::vector<uint8_t> &whole = _pieces[frame];
            whole.insert(whole.end(), data + 8, data + size);
            if (frame != uint32_t(index))
                continue;
            std::vector<uint8_t> done = std::move(whole);
            _pieces.erase(frame);
            if (Error e = decodePredictedFrame(done.data(), done.size(), _width, _height, _shown.data(), _other.data()))
                return e;
            std::swap(_shown, _other);
        } else if (chunk.tag == tag("snd_") && size >= 4 && track == _audioTrack) {
            if (Error e = decodeSound(data, size))
                return e;
        }
    }
    return Error::success();
}

Error Decoder::decodeSound(const uint8_t *data, size_t size) {
    if (_audioType < 0)
        return Error::success();
    // The sound's size once decoded, in bytes, then the data.
    const size_t bytes = le32(data);
    data += 4;
    size -= 4;
    if (_audioType == 0) {
        const size_t n = std::min(bytes, size) / 2;
        for (size_t i = 0; i < n; ++i)
            _audio.push_back(static_cast<int16_t>(le16(data + i * 2)));
        return Error::success();
    }
    const int count = static_cast<int>(bytes / 2 / size_t(_audioChannels));
    return decodeAdpcm(data, size, count, _audioChannels == 2, _audio);
}

std::vector<int16_t> Decoder::takeAudio() {
    std::vector<int16_t> out;
    out.swap(_audio);
    return out;
}

void Decoder::toSurface(Surface &out) const {
    out.create(_width, _height, PixelFormat::kRGBA32);
    for (int y = 0; y < _height; ++y) {
        uint8_t *row = out.row(y);
        const uint16_t *src = _shown.data() + size_t(y) * size_t(_width);
        for (int x = 0; x < _width; ++x) {
            const uint16_t p = src[x];
            const int r = p >> 11;
            const int g = p >> 5 & 63;
            const int b = p & 31;
            row[x * 4] = static_cast<uint8_t>(r << 3 | r >> 2);
            row[x * 4 + 1] = static_cast<uint8_t>(g << 2 | g >> 4);
            row[x * 4 + 2] = static_cast<uint8_t>(b << 3 | b >> 2);
            row[x * 4 + 3] = 255;
        }
    }
}

} // namespace reluva::fourxm
