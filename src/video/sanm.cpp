// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/sanm.h"

#include "audio/vima.h"
#include "common/bytes.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace reluva::sanm {

namespace {

constexpr int kBlock = 8;
constexpr size_t kPictureHeader = 0x230;
constexpr int kMaxSize = 4096;
// The most sound a frame can say it holds, for each channel: the games' first
// frames hold a little over three seconds.
constexpr uint32_t kMaxSamples = 1 << 20;

constexpr uint32_t tag(const char (&t)[5]) {
    return uint32_t(uint8_t(t[0])) << 24 | uint32_t(uint8_t(t[1])) << 16 | uint32_t(uint8_t(t[2])) << 8 | uint8_t(t[3]);
}

struct Step {
    int8_t x;
    int8_t y;
};

// Where codes 0 to 0xf4 copy a block from, in pixels (TGSMUSH.DLL 0x1001f308).
constexpr Step kMotion[245] = {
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

// Calls `f(tag, data, size)` for each chunk in [p, end): a tag, a size
// (big-endian, the header left out), and that many bytes padded to an even
// length. False if one runs past the end, or `f` gives false.
template<typename F>
bool chunks(const uint8_t *p, const uint8_t *end, F f) {
    while (end - p >= 8) {
        const uint32_t size = readBE32(p + 4);
        if (size > uint64_t(end - p - 8) || !f(readBE32(p), p + 8, size_t(size)))
            return false;
        p += 8 + std::min<size_t>(size + (size & 1), size_t(end - p - 8));
    }
    return true;
}

// The average of two colours, each part by itself (0x1000c690).
uint16_t average(uint16_t a, uint16_t b) {
    return uint16_t((a & b) + (((a ^ b) & 0xf7de) >> 1));
}

// Runs of bytes: half the code byte, plus one, of the next byte (bit 0 set)
// or of the bytes that follow (0x1000f140).
bool unpackRuns(const uint8_t *p, const uint8_t *end, uint8_t *out, size_t size) {
    size_t at = 0;
    while (at < size) {
        if (p == end)
            return false;
        const uint8_t code = *p++;
        const size_t n = std::min(size_t(code >> 1) + 1, size - at);
        if (size_t(end - p) < (code & 1 ? 1 : n))
            return false;
        if (code & 1) {
            std::memset(out + at, *p++, n);
        } else {
            std::memcpy(out + at, p, n);
            p += n;
        }
        at += n;
    }
    return true;
}

} // namespace

// A glyph is a line between two of 16 points around the block's edge, and
// the side of it that's filled (0x1000bab0).
Decoder::Glyphs Decoder::makeGlyphs(int size) {
    struct Point {
        int x;
        int y;
    };
    static constexpr Point kPoints4[16] = {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {3, 1}, {3, 2}, {3, 3}, {2, 3},
                                           {1, 3}, {0, 3}, {0, 2}, {0, 1}, {1, 1}, {2, 1}, {2, 2}, {1, 2}};
    static constexpr Point kPoints8[16] = {{0, 0}, {2, 0}, {5, 0}, {7, 0}, {7, 1}, {7, 3}, {7, 4}, {7, 6},
                                           {7, 7}, {5, 7}, {2, 7}, {0, 7}, {0, 6}, {0, 4}, {0, 3}, {0, 1}};
    enum class Edge { kTop, kBottom, kLeft, kRight, kNone };
    const Point *points = size == 4 ? kPoints4 : kPoints8;
    const int last = size - 1;
    auto edgeOf = [&](Point p) {
        return p.y == 0      ? Edge::kTop
               : p.y == last ? Edge::kBottom
               : p.x == 0    ? Edge::kLeft
               : p.x == last ? Edge::kRight
                             : Edge::kNone;
    };
    Glyphs glyphs{};
    for (int g = 0; g < 256; ++g) {
        const Point a = points[g / 16];
        const Point b = points[g % 16];
        const Edge ea = edgeOf(a);
        const Edge eb = edgeOf(b);
        auto either = [&](Edge one, Edge other) { return (ea == one && eb == other) || (ea == other && eb == one); };
        auto oneIs = [&](Edge one, Edge butNot) { return (ea == one && eb != butNot) || (eb == one && ea != butNot); };
        uint64_t &bits = glyphs[size_t(g)];
        auto set = [&](int x, int y) { bits |= uint64_t(1) << (y * size + x); };
        const int steps = std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
        for (int i = 0; i <= steps; ++i) {
            const int x = steps ? (i * a.x + (steps - i) * b.x + steps / 2) / steps : a.x;
            const int y = steps ? (i * a.y + (steps - i) * b.y + steps / 2) / steps : a.y;
            set(x, y);
            if (either(Edge::kLeft, Edge::kRight) || oneIs(Edge::kTop, Edge::kBottom)) {
                for (int up = y; up >= 0; --up)
                    set(x, up);
            } else if (oneIs(Edge::kBottom, Edge::kTop)) {
                for (int down = y; down < size; ++down)
                    set(x, down);
            } else if (either(Edge::kTop, Edge::kBottom) || oneIs(Edge::kRight, Edge::kLeft)) {
                for (int right = x; right < size; ++right)
                    set(right, y);
            } else if (oneIs(Edge::kLeft, Edge::kRight)) {
                for (int left = x; left >= 0; --left)
                    set(left, y);
            }
        }
    }
    return glyphs;
}

bool Decoder::open(const std::filesystem::path &path) {
    *this = Decoder();
    _file.open(path, std::ios::binary);
    std::array<uint8_t, 8> head{};
    auto readHead = [&] {
        return bool(_file.read(reinterpret_cast<char *>(head.data()), std::streamsize(head.size())));
    };
    if (!_file || !readHead() || readBE32(head.data()) != tag("SANM"))
        return false;
    const uint64_t end = 8 + uint64_t(readBE32(head.data() + 4));
    uint64_t at = 8;
    while (at + 8 <= end) {
        if (!_file.seekg(std::streamoff(at)) || !readHead())
            return false;
        const uint32_t kind = readBE32(head.data());
        const uint32_t size = readBE32(head.data() + 4);
        at += 8;
        if (size > end - at)
            return false;
        if (kind == tag("FRME")) {
            _frames.push_back({at, size});
        } else if (kind == tag("SHDR") || kind == tag("FLHD")) {
            if (size > 1 << 20)
                return false;
            std::vector<uint8_t> data(size);
            if (!_file.read(reinterpret_cast<char *>(data.data()), std::streamsize(size)))
                return false;
            if (kind == tag("SHDR")) {
                if (size < 18)
                    return false;
                _width = readLE16(data.data() + 8);
                _height = readLE16(data.data() + 10);
                _frameMicros = readLE32(data.data() + 14);
            } else {
                chunks(data.data(), data.data() + size, [&](uint32_t part, const uint8_t *p, size_t n) {
                    if (part == tag("Wave") && n >= 8) {
                        _audioRate = int(readLE32(p));
                        _audioChannels = int(readLE32(p + 4));
                    }
                    return true;
                });
            }
        }
        at += uint64_t(size) + (size & 1);
    }
    // A last frame cut off with the file is only found by looking for its end.
    _file.seekg(0, std::ios::end);
    if (uint64_t(_file.tellg()) < end)
        return false;
    if (_width <= 0 || _height <= 0 || _width > kMaxSize || _height > kMaxSize || _frameMicros == 0 || _frames.empty())
        return false;
    if (_audioRate < 0 || _audioRate > 192000 || _audioChannels < 0 || _audioChannels > 2)
        return false;
    _surface.create(_width, _height, PixelFormat::kRGBA32);
    return true;
}

bool Decoder::decodeNextFrame() {
    if (endOfVideo())
        return false;
    const Chunk &frame = _frames[size_t(++_frame)];
    _chunk.resize(frame.size);
    _file.clear();
    if (!_file.seekg(std::streamoff(frame.at)) ||
        !_file.read(reinterpret_cast<char *>(_chunk.data()), std::streamsize(frame.size)))
        return false;
    return chunks(_chunk.data(), _chunk.data() + _chunk.size(), [this](uint32_t kind, const uint8_t *p, size_t n) {
        if (kind == tag("Bl16"))
            return picture(p, n);
        if (kind == tag("Wave"))
            return sound(p, n);
        return true;
    });
}

std::vector<int16_t> Decoder::takeAudio() {
    return std::exchange(_audio, {});
}

// A count of samples, then the VIMA block. A negative count is a mark that
// two more numbers follow, the second the real count (0x1000af20).
bool Decoder::sound(const uint8_t *data, size_t size) {
    if (size < 4)
        return false;
    const uint8_t *p = data + 4;
    uint32_t frames = readBE32(data);
    if (frames & 0x80000000) {
        if (size < 12)
            return false;
        frames = readBE32(data + 8);
        p = data + 12;
    }
    if (frames > kMaxSamples)
        return false;
    const size_t left = size - size_t(p - data);
    return audio::vimaChannels(p, left) == _audioChannels && audio::decodeVima(p, left, frames, _audio) != 0;
}

// The nine kinds of picture, by the header's byte at 0x12 (0x1000bf90).
bool Decoder::picture(const uint8_t *data, size_t size) {
    if (size < kPictureHeader)
        return false;
    const int w = int(readLE32(data + 8));
    const int h = int(readLE32(data + 12));
    const int sequence = readLE16(data + 0x10);
    const int kind = data[0x12];
    const int turn = data[0x13];
    if (w <= 0 || h <= 0 || w > _width || h > _height)
        return false;
    if (w != _pictureWidth || h != _pictureHeight) {
        _pictureWidth = w;
        _pictureHeight = h;
        _pitch = (w + kBlock - 1) / kBlock * kBlock;
        _rows = (h + kBlock - 1) / kBlock * kBlock;
        for (auto *b : {&_current, &_last, &_older})
            b->assign(size_t(_pitch) * size_t(_rows), 0);
        _sequence = -1;
    }
    if (sequence == 0) {
        const uint16_t background = readLE16(data + 0x20);
        std::fill(_last.begin(), _last.end(), background);
        std::fill(_older.begin(), _older.end(), background);
        _sequence = -1;
    }
    const uint8_t *p = data + kPictureHeader;
    const uint8_t *end = data + size;
    const uint8_t *palette = data + 0x28;
    const size_t left = size_t(end - p);
    const size_t pixels = size_t(w) * size_t(h);
    auto at = [&](int x, int y) -> uint16_t & { return _current[size_t(y) * size_t(_pitch) + size_t(x)]; };
    // Every other pixel of every other row, the ones between their
    // neighbours' averages (0x1000c5a0; by the palette, 0x1000c6f0).
    auto half = [&](auto colour) {
        const int columns = (w + 1) / 2;
        const int lines = (h + 1) / 2;
        for (int y = 0; y < lines; ++y) {
            // The first row is the second's double, and each row between two
            // others is made once they're there.
            const int row = std::min(y * 2 + 1, _rows - 1);
            for (int x = 0; x < columns; ++x) {
                const uint16_t c = colour(size_t(y) * size_t(columns) + size_t(x));
                at(x * 2, row) = x == 0 ? c : average(at(x * 2 - 1, row), c);
                if (x * 2 + 1 < _pitch)
                    at(x * 2 + 1, row) = c;
            }
        }
        for (int x = 0; x < w; ++x)
            at(x, 0) = at(x, std::min(1, _rows - 1));
        for (int y = 2; y + 1 < _rows; y += 2)
            for (int x = 0; x < w; ++x)
                at(x, y) = average(at(x, y - 1), at(x, y + 1));
    };
    const size_t halfPixels = size_t((w + 1) / 2) * size_t((h + 1) / 2);
    auto whole = [&](auto colour) {
        for (size_t i = 0; i < pixels; ++i)
            at(int(i % size_t(w)), int(i / size_t(w))) = colour(i);
    };
    auto fromPalette = [&](uint8_t i) { return readLE16(palette + size_t(i) * 2); };
    bool good = true;
    switch (kind) {
    case 0:
        good = left >= pixels * 2;
        if (good)
            whole([&](size_t i) { return readLE16(p + i * 2); });
        break;
    case 1:
        good = left >= halfPixels * 2;
        if (good)
            half([&](size_t i) { return readLE16(p + i * 2); });
        break;
    case 2:
        // Made from the frames before, so with one missing the last picture stays.
        if (sequence != _sequence + 1) {
            _sequence = sequence;
            return true;
        }
        good = blocks(data, p, end);
        break;
    case 3:
        _current = _last;
        break;
    case 4:
        _current = _older;
        break;
    case 5: {
        std::vector<uint8_t> bytes(pixels * 2);
        good = unpackRuns(p, end, bytes.data(), bytes.size());
        if (good)
            whole([&](size_t i) { return readLE16(&bytes[i * 2]); });
        break;
    }
    case 6:
        good = left >= pixels;
        if (good)
            whole([&](size_t i) { return fromPalette(p[i]); });
        break;
    case 7:
        good = left >= halfPixels;
        if (good)
            half([&](size_t i) { return fromPalette(p[i]); });
        break;
    case 8: {
        std::vector<uint8_t> bytes(pixels);
        good = unpackRuns(p, end, bytes.data(), bytes.size());
        if (good)
            whole([&](size_t i) { return fromPalette(bytes[i]); });
        break;
    }
    default:
        good = false;
        break;
    }
    if (!good)
        return false;
    show();
    if (sequence == _sequence + 1 && turn == 1) {
        std::swap(_current, _last);
    } else if (sequence == _sequence + 1 && turn == 2) {
        std::swap(_older, _last);
        std::swap(_last, _current);
    }
    _sequence = sequence;
    return true;
}

// Each 8x8 block by its first byte, or its quarters, and theirs, each by
// its own (0x1000c92c, 0x1000ccc4, 0x1000ce8c).
bool Decoder::blocks(const uint8_t *header, const uint8_t *p, const uint8_t *end) {
    const uint8_t *few = header + 0x18;
    const uint8_t *palette = header + 0x28;
    const int total = _pitch * _rows;
    auto has = [&](int n) { return end - p >= n; };
    auto copy = [&](const std::vector<uint16_t> &from, int to, int offset, int size) {
        for (int y = 0; y < size; ++y) {
            const int row = to + y * _pitch;
            const int source = row + offset;
            if (source >= 0 && source + size <= total) {
                std::copy_n(from.begin() + source, size, _current.begin() + row);
                continue;
            }
            // Movies do reach past the last row, by a few pixels from its
            // right end, where the original reads what's next in memory.
            for (int x = 0; x < size; ++x)
                _current[size_t(row + x)] =
                    source + x >= 0 && source + x < total ? from[size_t(source + x)] : uint16_t(0);
        }
        return true;
    };
    auto fill = [&](int to, int size, uint16_t colour) {
        for (int y = 0; y < size; ++y)
            std::fill_n(_current.begin() + to + std::ptrdiff_t(y) * _pitch, size, colour);
        return true;
    };
    auto block = [&](auto &self, int to, int size) -> bool {
        if (!has(1))
            return false;
        const uint8_t code = *p++;
        if (code < 0xf5)
            return copy(_last, to, kMotion[code].x + kMotion[code].y * _pictureWidth, size);
        switch (code) {
        case 0xf5: {
            if (!has(2))
                return false;
            const int offset = int16_t(readLE16(p));
            p += 2;
            return copy(_last, to, offset, size);
        }
        case 0xf6:
            return copy(_older, to, 0, size);
        case 0xf7:
        case 0xf8: {
            const bool direct = code == 0xf8;
            if (size == 2) {
                if (!has(direct ? 8 : 4))
                    return false;
                for (int i = 0; i < 4; ++i)
                    _current[size_t(to + i / 2 * _pitch + i % 2)] =
                        direct ? readLE16(p + size_t(i) * 2) : readLE16(palette + size_t(p[i]) * 2);
                p += direct ? 8 : 4;
                return true;
            }
            if (!has(direct ? 5 : 3))
                return false;
            const uint64_t glyph = (size == 8 ? _glyphs8 : _glyphs4)[p[0]];
            const uint16_t first = direct ? readLE16(p + 1) : readLE16(palette + size_t(p[1]) * 2);
            const uint16_t second = direct ? readLE16(p + 3) : readLE16(palette + size_t(p[2]) * 2);
            p += direct ? 5 : 3;
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x)
                    _current[size_t(to + y * _pitch + x)] = glyph >> (y * size + x) & 1 ? first : second;
            return true;
        }
        case 0xfd:
            if (!has(1))
                return false;
            return fill(to, size, readLE16(palette + size_t(*p++) * 2));
        case 0xfe:
            if (!has(2))
                return false;
            p += 2;
            return fill(to, size, readLE16(p - 2));
        case 0xff: {
            if (size == 2) {
                if (!has(8))
                    return false;
                for (int i = 0; i < 4; ++i)
                    _current[size_t(to + i / 2 * _pitch + i % 2)] = readLE16(p + size_t(i) * 2);
                p += 8;
                return true;
            }
            const int part = size / 2;
            return self(self, to, part) && self(self, to + part, part) && self(self, to + part * _pitch, part) &&
                   self(self, to + part * _pitch + part, part);
        }
        default: // 0xf9 to 0xfc
            return fill(to, size, readLE16(few + size_t(code - 0xf9) * 2));
        }
    };
    for (int y = 0; y < _rows; y += kBlock)
        for (int x = 0; x < _pitch; x += kBlock)
            if (!block(block, y * _pitch + x, kBlock))
                return false;
    return true;
}

void Decoder::show() {
    std::fill(_surface.pixels.begin(), _surface.pixels.end(), uint8_t(0));
    const int left = (_width - _pictureWidth) / 2;
    const int top = (_height - _pictureHeight) / 2;
    for (int y = 0; y < _height; ++y) {
        uint8_t *to = _surface.row(y);
        for (int x = 0; x < _width; ++x, to += 4) {
            const int px = x - left;
            const int py = y - top;
            to[3] = 255;
            if (px < 0 || py < 0 || px >= _pictureWidth || py >= _pictureHeight)
                continue;
            const unsigned c = _current[size_t(py) * size_t(_pitch) + size_t(px)];
            const unsigned r = c >> 11;
            const unsigned g = c >> 5 & 63;
            const unsigned b = c & 31;
            to[0] = uint8_t(r << 3 | r >> 2);
            to[1] = uint8_t(g << 2 | g >> 4);
            to[2] = uint8_t(b << 3 | b >> 2);
        }
    }
}

} // namespace reluva::sanm
