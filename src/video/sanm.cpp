// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The addresses are Star Wars: Force Commander's Smush.dll's
// (docs/common/video/sanm.md).

#include "video/sanm.h"

#include "audio/vima.h"

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <utility>

namespace reluva::sanm {

namespace {

/** Where a block is copied from, right and down, by its code (0x1001f308). */
constexpr int8_t kMoves[0xf5][2] = {
    {0, 0},     {-1, -43}, {6, -43},   {-9, -42},  {13, -41},  {-16, -40}, {19, -39}, {-23, -36}, {26, -34},
    {-2, -33},  {4, -33},  {-29, -32}, {-9, -32},  {11, -31},  {-16, -29}, {32, -29}, {18, -28},  {-34, -26},
    {-22, -25}, {-1, -25}, {3, -25},   {-7, -24},  {8, -24},   {24, -23},  {36, -23}, {-12, -22}, {13, -21},
    {-38, -20}, {0, -20},  {-27, -19}, {-4, -19},  {4, -19},   {-17, -18}, {-8, -17}, {8, -17},   {18, -17},
    {28, -17},  {39, -17}, {-12, -15}, {12, -15},  {-21, -14}, {-1, -14},  {1, -14},  {-41, -13}, {-5, -13},
    {5, -13},   {21, -13}, {-31, -12}, {-15, -11}, {-8, -11},  {8, -11},   {15, -11}, {-2, -10},  {1, -10},
    {31, -10},  {-23, -9}, {-11, -9},  {-5, -9},   {4, -9},    {11, -9},   {42, -9},  {6, -8},    {24, -8},
    {-18, -7},  {-7, -7},  {-3, -7},   {-1, -7},   {2, -7},    {18, -7},   {-43, -6}, {-13, -6},  {-4, -6},
    {4, -6},    {8, -6},   {-33, -5},  {-9, -5},   {-2, -5},   {0, -5},    {2, -5},   {5, -5},    {13, -5},
    {-25, -4},  {-6, -4},  {-3, -4},   {3, -4},    {9, -4},    {-19, -3},  {-7, -3},  {-4, -3},   {-2, -3},
    {-1, -3},   {0, -3},   {1, -3},    {2, -3},    {4, -3},    {6, -3},    {33, -3},  {-14, -2},  {-10, -2},
    {-5, -2},   {-3, -2},  {-2, -2},   {-1, -2},   {0, -2},    {1, -2},    {2, -2},   {3, -2},    {5, -2},
    {7, -2},    {14, -2},  {19, -2},   {25, -2},   {43, -2},   {-7, -1},   {-3, -1},  {-2, -1},   {-1, -1},
    {0, -1},    {1, -1},   {2, -1},    {3, -1},    {10, -1},   {-5, 0},    {-3, 0},   {-2, 0},    {-1, 0},
    {1, 0},     {2, 0},    {3, 0},     {5, 0},     {7, 0},     {-10, 1},   {-7, 1},   {-3, 1},    {-2, 1},
    {-1, 1},    {0, 1},    {1, 1},     {2, 1},     {3, 1},     {-43, 2},   {-25, 2},  {-19, 2},   {-14, 2},
    {-5, 2},    {-3, 2},   {-2, 2},    {-1, 2},    {0, 2},     {1, 2},     {2, 2},    {3, 2},     {5, 2},
    {7, 2},     {10, 2},   {14, 2},    {-33, 3},   {-6, 3},    {-4, 3},    {-2, 3},   {-1, 3},    {0, 3},
    {1, 3},     {2, 3},    {4, 3},     {19, 3},    {-9, 4},    {-3, 4},    {3, 4},    {7, 4},     {25, 4},
    {-13, 5},   {-5, 5},   {-2, 5},    {0, 5},     {2, 5},     {5, 5},     {9, 5},    {33, 5},    {-8, 6},
    {-4, 6},    {4, 6},    {13, 6},    {43, 6},    {-18, 7},   {-2, 7},    {0, 7},    {2, 7},     {7, 7},
    {18, 7},    {-24, 8},  {-6, 8},    {-42, 9},   {-11, 9},   {-4, 9},    {5, 9},    {11, 9},    {23, 9},
    {-31, 10},  {-1, 10},  {2, 10},    {-15, 11},  {-8, 11},   {8, 11},    {15, 11},  {31, 12},   {-21, 13},
    {-5, 13},   {5, 13},   {41, 13},   {-1, 14},   {1, 14},    {21, 14},   {-12, 15}, {12, 15},   {-39, 17},
    {-28, 17},  {-18, 17}, {-8, 17},   {8, 17},    {17, 18},   {-4, 19},   {0, 19},   {4, 19},    {27, 19},
    {38, 20},   {-13, 21}, {12, 22},   {-36, 23},  {-24, 23},  {-8, 24},   {7, 24},   {-3, 25},   {1, 25},
    {22, 25},   {34, 26},  {-18, 28},  {-32, 29},  {16, 29},   {-11, 31},  {9, 32},   {29, 32},   {-4, 33},
    {2, 33},    {-26, 34}};

uint32_t le16(const uint8_t *p) {
    return p[0] | uint32_t(p[1]) << 8;
}
uint32_t le32(const uint8_t *p) {
    return le16(p) | le16(p + 2) << 16;
}
uint32_t be32(const uint8_t *p) {
    return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}
constexpr uint32_t tag(const char (&t)[5]) {
    return uint32_t(uint8_t(t[0])) << 24 | uint32_t(uint8_t(t[1])) << 16 | uint32_t(uint8_t(t[2])) << 8 | uint8_t(t[3]);
}

constexpr size_t kPictureHeader = 0x230;
constexpr int kLargestSide = 4096; // far over any movie of its time
constexpr size_t kLargestChunk = 64u << 20;

/**
 * The shapes a block of two colours can take (0x1000bac0): the line
 * between two of 16 points around its edge, and all of it on one side.
 * A bit a pixel, the first the block's top left.
 */
class Shapes {
public:
    explicit Shapes(int size) {
        static constexpr uint8_t kPoints[2][2][16] = {
            {{0, 1, 2, 3, 3, 3, 3, 2, 1, 0, 0, 0, 1, 2, 2, 1}, {0, 0, 0, 0, 1, 2, 3, 3, 3, 3, 2, 1, 1, 1, 2, 2}},
            {{0, 2, 5, 7, 7, 7, 7, 7, 7, 5, 2, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 1, 3, 4, 6, 7, 7, 7, 7, 6, 4, 3, 1}}};
        const auto &points = kPoints[size == 8];
        for (size_t i = 0; i < 16; ++i)
            for (size_t j = 0; j < 16; ++j)
                _shapes[i * 16 + j] = shape(size, {points[0][i], points[1][i]}, {points[0][j], points[1][j]});
    }
    uint64_t operator[](uint8_t index) const { return _shapes[index]; }

private:
    struct Point {
        int x;
        int y;
    };
    enum Edge { kTop, kBottom, kLeft, kRight, kInside };

    static Edge edge(Point p, int size) {
        return p.y == 0 ? kTop : p.y == size - 1 ? kBottom : p.x == 0 ? kLeft : p.x == size - 1 ? kRight : kInside;
    }

    static uint64_t shape(int size, Point from, Point to) {
        // Which way it's filled from the line, by the edges its ends are on.
        const Edge a = edge(from, size);
        const Edge b = edge(to, size);
        const auto either = [&](Edge e) { return a == e || b == e; };
        const auto both = [&](Edge e, Edge f) { return (a == e && b == f) || (a == f && b == e); };
        Point step{0, 0};
        if (both(kLeft, kRight) || (either(kTop) && !either(kBottom)))
            step = {0, -1};
        else if (both(kTop, kBottom))
            step = {1, 0};
        else if (either(kBottom))
            step = {0, 1};
        else if (either(kRight))
            step = {1, 0};
        else if (either(kLeft))
            step = {-1, 0};

        uint64_t bits = 0;
        const int length = std::max(std::abs(from.x - to.x), std::abs(from.y - to.y));
        for (int k = 0; k <= length; ++k) {
            Point p = from;
            if (length)
                p = {(k * from.x + (length - k) * to.x + length / 2) / length,
                     (k * from.y + (length - k) * to.y + length / 2) / length};
            do {
                bits |= uint64_t(1) << (p.y * size + p.x);
                p.x += step.x;
                p.y += step.y;
            } while ((step.x || step.y) && p.x >= 0 && p.x < size && p.y >= 0 && p.y < size);
        }
        return bits;
    }

    std::array<uint64_t, 256> _shapes{};
};

/** Two colours' middle, each channel by itself (0x1000c6a0). */
uint16_t between(uint32_t a, uint32_t b) {
    const auto channel = [&](uint32_t mask) { return ((a & mask) + (b & mask)) / 2 & mask; };
    return uint16_t(channel(0xf800) | channel(0x7e0) | channel(0x1f));
}

/** `count` bytes of runs: a count with its lowest bit set for one byte repeated, clear for bytes as they are (0x1000f0e0). */
bool unpackRuns(std::span<const uint8_t> data, size_t count, std::vector<uint8_t> &out) {
    out.clear();
    out.reserve(count);
    for (size_t at = 0; out.size() < count;) {
        if (at >= data.size())
            return false;
        const uint8_t code = data[at++];
        const size_t n = std::min(size_t(code >> 1) + 1, count - out.size());
        const size_t taken = code & 1 ? 1 : n;
        if (taken > data.size() - at)
            return false;
        if (code & 1)
            out.insert(out.end(), n, data[at]);
        else
            out.insert(out.end(), data.begin() + std::ptrdiff_t(at), data.begin() + std::ptrdiff_t(at + n));
        at += taken;
    }
    return true;
}

} // namespace

/** Reads a picture made of blocks, 8x8 ones that split into quarters (0x1000c93c). */
struct Bl16::Blocks {
    const uint8_t *header;
    std::span<const uint8_t> data;
    std::vector<uint16_t> &out;
    const std::vector<uint16_t> &last;
    const std::vector<uint16_t> &before;
    int width;
    size_t pos = 0;
    bool damaged = false;

    uint8_t byte() {
        if (pos >= data.size()) {
            damaged = true;
            return 0;
        }
        return data[pos++];
    }
    uint16_t word() {
        const uint8_t low = byte();
        return uint16_t(low | byte() << 8);
    }
    uint16_t bookColour() { return uint16_t(le16(header + 0x28 + size_t(byte()) * 2)); }

    void fill(size_t at, int size, uint16_t colour) {
        for (int y = 0; y < size; ++y)
            std::fill_n(out.begin() + std::ptrdiff_t(at + size_t(y) * size_t(width)), size, colour);
    }
    void copy(size_t at, int size, const std::vector<uint16_t> &from, int move) {
        const int64_t first = int64_t(at) + move;
        if (first < 0 || first + int64_t(size - 1) * width + size > int64_t(from.size())) {
            damaged = true;
            return;
        }
        for (int y = 0; y < size; ++y)
            std::copy_n(from.begin() + std::ptrdiff_t(first + int64_t(y) * width), size,
                        out.begin() + std::ptrdiff_t(at + size_t(y) * size_t(width)));
    }
    void shape(size_t at, int size, uint64_t bits, uint16_t inside, uint16_t outside) {
        for (int i = 0; i < size * size; ++i)
            out[at + size_t(i / size) * size_t(width) + size_t(i % size)] = bits >> i & 1 ? inside : outside;
        // A shape that's the whole block still has its first pixel drawn in
        // the other colour: the program's list of the rest is never empty.
        if (bits == ~uint64_t(0) >> (64 - size * size))
            out[at] = outside;
    }

    // A block, its top left pixel at `at`.
    void block(size_t at, int size) {
        static const Shapes kLarge(8);
        static const Shapes kSmall(4);
        const uint8_t code = byte();
        if (damaged)
            return;
        if (code < 0xf5) {
            copy(at, size, last, kMoves[code][1] * width + kMoves[code][0]);
            return;
        }
        switch (code) {
        case 0xf5:
            copy(at, size, last, int16_t(word()));
            return;
        case 0xf6:
            copy(at, size, before, 0);
            return;
        case 0xf9:
        case 0xfa:
        case 0xfb:
        case 0xfc:
            fill(at, size, uint16_t(le16(header + 0x18 + size_t(code - 0xf9) * 2)));
            return;
        case 0xfd:
            fill(at, size, bookColour());
            return;
        case 0xfe:
            fill(at, size, word());
            return;
        default: // 0xf7, 0xf8 and 0xff
            break;
        }
        const auto colour = [&] { return code == 0xf7 ? bookColour() : word(); };
        if (size == 2) {
            for (const size_t to : {at, at + 1, at + size_t(width), at + size_t(width) + 1})
                out[to] = colour();
        } else if (code == 0xff) {
            const size_t half = size_t(size) / 2;
            for (const size_t to : {at, at + half, at + half * size_t(width), at + half * size_t(width) + half})
                block(to, size / 2);
        } else {
            const uint64_t bits = (size == 8 ? kLarge : kSmall)[byte()];
            const uint16_t inside = colour();
            const uint16_t outside = colour();
            shape(at, size, bits, inside, outside);
        }
    }
};

void Bl16::create(int width, int height) {
    _width = width;
    _height = height;
    const size_t size = size_t(width) * size_t((height + 7) & ~7);
    for (std::vector<uint16_t> *buffer : {&_current, &_last, &_before, &_shown})
        buffer->assign(size, 0);
    _sequence = -1;
}

Error Bl16::decode(std::span<const uint8_t> data) {
    if (data.size() < kPictureHeader)
        return Error::fail("a picture is cut short");
    const uint8_t *header = data.data();
    if (int(le16(header + 8)) != _width || int(le16(header + 12)) != _height)
        return Error::fail("a picture is of another size");
    const std::span<const uint8_t> body = data.subspan(kPictureHeader);
    const int sequence = int16_t(le16(header + 0x10));
    if (sequence == 0) {
        std::ranges::fill(_last, uint16_t(le16(header + 0x20)));
        _before = _last;
        _sequence = -1;
    }
    const bool follows = sequence == _sequence + 1;
    _sequence = sequence;

    const size_t size = size_t(_width) * size_t(_height);
    const size_t half = size / 4; // of a picture half as wide and high
    const uint8_t codec = header[0x12];
    // The bytes the codec's pictures are drawn from, unpacked.
    std::vector<uint8_t> runs;
    std::span<const uint8_t> bytes = body;
    if (codec == 5 || codec == 8) {
        if (!unpackRuns(body, codec == 5 ? std::min(size_t(le32(header + 0x24)), size * 2) : size, runs))
            return Error::fail("a picture is cut short");
        bytes = runs;
    }
    const auto direct = [&](size_t i) { return uint16_t(le16(bytes.data() + i * 2)); };
    const auto booked = [&](size_t i) { return uint16_t(le16(header + 0x28 + size_t(bytes[i]) * 2)); };
    // Half as wide and high, what's between made up (0x1000c5b0): its
    // pixels go to the odd rows and columns, each of the others is the
    // middle of its neighbours, and the first row and column are as the next.
    const auto enlarge = [&](const auto &pixel) {
        const size_t w = size_t(_width);
        const size_t h = size_t(_height) & ~size_t(1);
        for (size_t y = 1; y < h; y += 2) {
            uint16_t *row = _current.data() + y * w;
            for (size_t x = 0; x < w; x += 2) {
                row[x + 1] = pixel(y / 2 * (w / 2) + x / 2);
                row[x] = x ? between(row[x - 1], row[x + 1]) : row[1];
            }
        }
        std::copy_n(_current.begin() + std::ptrdiff_t(w), w, _current.begin());
        for (size_t y = 2; y < h; y += 2)
            for (size_t x = 0; x < w; ++x)
                _current[y * w + x] = between(_current[(y - 1) * w + x], _current[(y + 1) * w + x]);
    };
    const size_t needed = codec == 0 ? size * 2 : codec == 1 ? half * 2 : codec == 6 ? size : codec == 7 ? half : 0;
    if (bytes.size() < needed)
        return Error::fail("a picture is cut short");

    bool damaged = false;
    switch (codec) {
    case 0:
    case 5:
        for (size_t i = 0; i < bytes.size() / 2 && i < size; ++i)
            _current[i] = direct(i);
        break;
    case 1:
        enlarge(direct);
        break;
    case 2: {
        if (!follows)
            return Error::success(); // made from a picture that isn't there: the one shown stays
        Blocks blocks{header, body, _current, _last, _before, _width};
        for (size_t y = 0; y < size_t(_height); y += 8)
            for (size_t x = 0; x < size_t(_width); x += 8)
                blocks.block(y * size_t(_width) + x, 8);
        damaged = blocks.damaged;
        break;
    }
    case 3:
        _current = _last;
        break;
    case 4:
        _current = _before;
        break;
    case 6:
    case 8:
        for (size_t i = 0; i < size; ++i)
            _current[i] = booked(i);
        break;
    case 7:
        enlarge(booked);
        break;
    default:
        return Error::fail("a picture is in a codec that isn't read");
    }
    _shown = _current;
    // What the next is made from: this one as the last, and the last as
    // the one before it, or not.
    if (follows) {
        if (header[0x13] == 2)
            std::swap(_before, _last);
        if (header[0x13] == 1 || header[0x13] == 2)
            std::swap(_last, _current);
    }
    return damaged ? Error::fail("a picture's blocks are damaged") : Error::success();
}

Error Decoder::read(size_t count, std::vector<uint8_t> &out) {
    if (_packed)
        return _gzip.read(count, out);
    const size_t n = std::min(count, _data.size() - _pos);
    out.assign(_data.begin() + std::ptrdiff_t(_pos), _data.begin() + std::ptrdiff_t(_pos + n));
    _pos += n;
    return n == count ? Error::success() : Error::fail("ends early");
}

Error Decoder::readChunk(uint32_t &tag, std::vector<uint8_t> &data) {
    std::vector<uint8_t> head;
    if (Error err = read(8, head))
        return err;
    tag = be32(head.data());
    const size_t size = be32(head.data() + 4);
    if (size > kLargestChunk)
        return Error::fail("a chunk is too large");
    if (Error err = read(size, data))
        return err;
    return size & 1 ? read(1, head) : Error::success();
}

Error Decoder::load(std::vector<uint8_t> data) {
    *this = Decoder();
    _packed = data.size() >= 2 && data[0] == 0x1f && data[1] == 0x8b;
    if (_packed) {
        if (Error err = _gzip.open(std::move(data)))
            return err;
    } else {
        _data = std::move(data);
    }
    std::vector<uint8_t> chunk;
    if (read(8, chunk) || be32(chunk.data()) != tag("SANM"))
        return Error::fail("not a SANM video");
    uint32_t kind = 0;
    while (true) {
        if (Error err = readChunk(kind, chunk))
            return err;
        if (kind == tag("FRME"))
            break;
        if (kind == tag("SHDR")) {
            if (Error err = readHeader(chunk))
                return err;
        } else if (kind == tag("FLHD")) {
            // The rate of its sound, if it has any, and its channels.
            for (size_t at = 0; at + 8 <= chunk.size();) {
                const size_t size = be32(&chunk[at + 4]);
                if (size > chunk.size() - at - 8)
                    return Error::fail("its header is damaged");
                if (be32(&chunk[at]) == tag("Wave") && size >= 8) {
                    const uint32_t rate = le32(&chunk[at + 8]);
                    const uint32_t channels = le32(&chunk[at + 12]);
                    if (rate == 0 || rate > 192000 || channels < 1 || channels > 2)
                        return Error::fail("its sound is of a kind that isn't read");
                    _audioRate = int(rate);
                    _audioStereo = channels == 2;
                }
                at += 8 + size + (size & 1);
            }
        } else if (kind == tag("ANNO")) {
            _annotation.assign(chunk.begin(), std::find(chunk.begin(), chunk.end(), 0));
        }
    }
    if (_width == 0)
        return Error::fail("has no header");
    _next = std::move(chunk);
    return Error::success();
}

Error Decoder::readHeader(const std::vector<uint8_t> &data) {
    if (data.size() < 18)
        return Error::fail("its header is cut short");
    const uint32_t frames = le32(&data[2]);
    _width = int(le16(&data[8]));
    _height = int(le16(&data[10]));
    _frameMicros = le32(&data[14]);
    if (_width == 0 || _height == 0 || _width % 8 || _width > kLargestSide || _height > kLargestSide ||
        frames > 1u << 20 || _frameMicros == 0)
        return Error::fail("its size or its rate isn't read");
    _frameCount = int(frames);
    _pictures.create(_width, _height);
    _surface.create(_width, _height, PixelFormat::kRGBA32);
    for (size_t i = 3; i < _surface.pixels.size(); i += 4)
        _surface.pixels[i] = 255;
    return Error::success();
}

Error Decoder::decodeAudio(std::span<const uint8_t> data) {
    // A block's samples; in one that says -1, another number comes first.
    size_t at = 4;
    if (data.size() >= 12 && be32(data.data()) == 0xffffffff)
        at = 12;
    if (data.size() < at)
        return Error::fail("its sound is cut short");
    int channels = 0;
    if (Error err = audio::decodeVima(data.subspan(at), be32(data.data() + at - 4), _audio, channels))
        return err;
    return channels == (_audioStereo ? 2 : 1) ? Error::success() : Error::fail("its sound's channels change");
}

Error Decoder::decodeNextFrame() {
    if (endOfVideo())
        return Error::fail("has no more frames");
    ++_frame;
    std::vector<uint8_t> frame = std::move(_next);
    _next.clear();
    for (uint32_t kind = tag("FRME"); _frame > 0;) {
        if (Error err = readChunk(kind, frame)) {
            _frame = _frameCount - 1; // nothing more can be read
            return err;
        }
        if (kind == tag("FRME"))
            break;
    }
    Error result = Error::success();
    for (size_t at = 0; at + 8 <= frame.size();) {
        const uint32_t kind = be32(&frame[at]);
        const size_t size = be32(&frame[at + 4]);
        if (size > frame.size() - at - 8)
            return Error::fail("a frame is damaged");
        const std::span<const uint8_t> data(frame.data() + at + 8, size);
        Error err = Error::success();
        if (kind == tag("Wave") && _audioRate) {
            err = decodeAudio(data);
        } else if (kind == tag("Bl16")) {
            err = _pictures.decode(data);
            // Each channel widened by repeating its top bits.
            uint8_t *to = _surface.pixels.data();
            for (const uint32_t c : _pictures.pixels()) {
                to[0] = uint8_t((c >> 8 & 0xf8) | c >> 13);
                to[1] = uint8_t((c >> 3 & 0xfc) | (c >> 9 & 3));
                to[2] = uint8_t((c << 3 & 0xf8) | (c >> 2 & 7));
                to += 4;
            }
        }
        if (err && !result)
            result = std::move(err);
        at += 8 + size + (size & 1);
    }
    return result;
}

std::vector<int16_t> Decoder::takeAudio() {
    return std::exchange(_audio, {});
}

} // namespace reluva::sanm
