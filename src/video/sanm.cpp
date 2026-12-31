// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/sanm.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <utility>

namespace reluva::sanm {

namespace {

constexpr uint32_t tag(const char (&text)[5]) {
    uint32_t out = 0;
    for (size_t i = 0; i < 4; ++i)
        out = out << 8 | uint8_t(text[i]);
    return out;
}

// Calls `f(tag, contents)` for each chunk: a tag, a size (big-endian) and
// that many bytes, padded to an even length. @return Whether all were whole.
template<typename F>
bool chunks(std::span<const uint8_t> data, F f) {
    while (data.size() >= 8) {
        const size_t size = readBE32(&data[4]);
        if (size > data.size() - 8)
            return false;
        f(readBE32(data.data()), data.subspan(8, size));
        data = data.subspan(std::min(data.size(), 8 + size + (size & 1)));
    }
    return true;
}

// Where a block may be copied from, across and down. Rogue Squadron 3D's
// program has the table at 0x635530; the numbers past it move nothing.
constexpr int kMoves[][2] = {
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
    {2, 33},    {-26, 34}, {23, 36},   {-19, 39},  {16, 40},   {-13, 41},  {9, 42},   {-6, 43},   {1, 43},
};
constexpr size_t kMoveCount = std::size(kMoves);

// The points round a block's edge that its two-colour shapes run between
// (0x635930 and 0x635970 for 4 pixels, 0x6359b0 and 0x6359f0 for 8).
struct Points {
    int side;
    std::array<int, 16> x;
    std::array<int, 16> y;
};
constexpr Points kPoints4 = {
    4, {0, 1, 2, 3, 3, 3, 3, 2, 1, 0, 0, 0, 1, 2, 2, 1}, {0, 0, 0, 0, 1, 2, 3, 3, 3, 3, 2, 1, 1, 1, 2, 2}};
constexpr Points kPoints8 = {
    8, {0, 2, 5, 7, 7, 7, 7, 7, 7, 5, 2, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 1, 3, 4, 6, 7, 7, 7, 7, 6, 4, 3, 1}};

enum class Edge { kTop, kBottom, kLeft, kRight, kInside };

Edge edgeOf(int x, int y, int side) {
    if (y == 0)
        return Edge::kTop;
    if (y == side - 1)
        return Edge::kBottom;
    if (x == 0)
        return Edge::kLeft;
    return x == side - 1 ? Edge::kRight : Edge::kInside;
}

// Which of a block's pixels are in shape `from` * 16 + `to`: a line
// between two of the points, and all to one side of it, the side told by
// the edges they're on (0x52cd87).
std::array<bool, 64> makeShape(const Points &points, size_t from, size_t to) {
    std::array<bool, 64> out{};
    const int side = points.side;
    const Edge a = edgeOf(points.x[from], points.y[from], side);
    const Edge b = edgeOf(points.x[to], points.y[to], side);
    const auto either = [a, b](Edge one, Edge other) { return (a == one && b == other) || (b == one && a == other); };
    const auto oneOnly = [a, b](Edge one, Edge not2) { return (a == one && b != not2) || (b == one && a != not2); };
    int dx = 0;
    int dy = 0;
    if (either(Edge::kLeft, Edge::kRight) || oneOnly(Edge::kTop, Edge::kBottom))
        dy = -1;
    else if (oneOnly(Edge::kBottom, Edge::kTop))
        dy = 1;
    else if (either(Edge::kTop, Edge::kBottom) || oneOnly(Edge::kRight, Edge::kLeft))
        dx = 1;
    else if (oneOnly(Edge::kLeft, Edge::kRight))
        dx = -1;

    const int steps = std::max(std::abs(points.x[from] - points.x[to]), std::abs(points.y[from] - points.y[to]));
    for (int i = 0; i <= steps; ++i) {
        const auto along = [steps, i](int start, int end) {
            return steps == 0 ? start : (start * i + end * (steps - i) + steps / 2) / steps;
        };
        int x = along(points.x[from], points.x[to]);
        int y = along(points.y[from], points.y[to]);
        do {
            out[size_t(y * side + x)] = true;
            x += dx;
            y += dy;
        } while ((dx || dy) && x >= 0 && x < side && y >= 0 && y < side);
    }
    return out;
}

struct Shapes {
    std::array<std::array<bool, 64>, 256> of4;
    std::array<std::array<bool, 64>, 256> of8;

    Shapes() {
        for (size_t i = 0; i < 256; ++i) {
            of4[i] = makeShape(kPoints4, i / 16, i % 16);
            of8[i] = makeShape(kPoints8, i / 16, i % 16);
        }
    }
};

const Shapes &shapes() {
    static const Shapes kShapes;
    return kShapes;
}

constexpr size_t kPictureHeader = 560;

} // namespace

// Codec Bl16 (0x52d756): a picture in 8x8 blocks, made from the two
// pictures before it.
struct Decoder::Bl16 {
    int width;
    int height; // to a whole block
    // The picture being made, and the two kept, the one before it and an
    // older one; each picture says how they change places.
    std::vector<uint16_t> current;
    std::vector<uint16_t> last;
    std::vector<uint16_t> older;
    std::vector<uint16_t> shown;
    int sequence = -1;

    // The picture being read.
    std::span<const uint8_t> data;
    size_t at = 0;
    const uint8_t *few = nullptr;  // its four colours
    const uint8_t *many = nullptr; // its 256
    bool bad = false;

    Bl16(int w, int h) : width(w), height((h + 7) & ~7) {
        for (auto *buffer : {&current, &last, &older, &shown})
            buffer->assign(size_t(width) * size_t(height), 0);
    }

    uint8_t byte() {
        if (at >= data.size()) {
            bad = true;
            return 0;
        }
        return data[at++];
    }
    uint16_t word() {
        const uint8_t low = byte();
        return uint16_t(low | byte() << 8);
    }
    uint16_t indexed() { return readLE16(many + size_t(byte()) * 2); }

    // Moves run on from a row's end into the next, as the program's own.
    void copy(const std::vector<uint16_t> &from, int x, int y, int side, int move) {
        for (int row = 0; row < side; ++row)
            for (int col = 0; col < side; ++col) {
                const ptrdiff_t to = ptrdiff_t(y + row) * width + x + col;
                const ptrdiff_t source = to + move;
                current[size_t(to)] = source >= 0 && size_t(source) < from.size() ? from[size_t(source)] : uint16_t(0);
            }
    }
    void fill(int x, int y, int side, uint16_t color) {
        for (int row = 0; row < side; ++row)
            std::fill_n(current.begin() + (ptrdiff_t(y + row) * width + x), side, color);
    }
    void shape(int x, int y, int side, uint8_t number, uint16_t in, uint16_t out) {
        const auto &pixels = side == 8 ? shapes().of8[number] : shapes().of4[number];
        for (int row = 0; row < side; ++row)
            for (int col = 0; col < side; ++col)
                current[size_t(y + row) * size_t(width) + size_t(x + col)] =
                    pixels[size_t(row * side + col)] ? in : out;
    }

    // A block of 8, 4 or 2 pixels a side, by the number it starts with
    // (0x52e40e, 0x52e7a3 and 0x52e967).
    void block(int x, int y, int side) {
        const uint8_t code = byte();
        if (code < 0xf5) {
            const int move = code < kMoveCount ? kMoves[code][1] * width + kMoves[code][0] : 0;
            copy(last, x, y, side, move);
        } else if (code == 0xf5) {
            copy(last, x, y, side, int16_t(word()));
        } else if (code == 0xf6) {
            copy(older, x, y, side, 0);
        } else if (side == 2 && (code == 0xf7 || code == 0xf8 || code == 0xff)) {
            for (int i = 0; i < 4; ++i)
                current[size_t(y + i / 2) * size_t(width) + size_t(x + i % 2)] = code == 0xf7 ? indexed() : word();
        } else if (code == 0xf7 || code == 0xf8) {
            const uint8_t number = byte();
            const uint16_t in = code == 0xf7 ? indexed() : word();
            const uint16_t out = code == 0xf7 ? indexed() : word();
            shape(x, y, side, number, in, out);
        } else if (code < 0xfd) {
            fill(x, y, side, readLE16(few + size_t(code - 0xf9) * 2));
        } else if (code == 0xfd) {
            fill(x, y, side, indexed());
        } else if (code == 0xfe) {
            fill(x, y, side, word());
        } else {
            const int half = side / 2;
            for (int i = 0; i < 4 && !bad; ++i)
                block(x + i % 2 * half, y + i / 2 * half, half);
        }
    }

    bool decode(std::span<const uint8_t> picture) {
        if (picture.size() < kPictureHeader)
            return false;
        const uint8_t *head = picture.data();
        const int number = readLE16(head + 16);
        data = picture.subspan(kPictureHeader);
        at = 0;
        bad = false;
        few = head + 24;
        many = head + 40;
        if (number == 0) {
            const uint16_t background = readLE16(head + 32);
            std::fill(last.begin(), last.end(), background);
            std::fill(older.begin(), older.end(), background);
            sequence = -1;
        }
        const bool follows = number == sequence + 1;
        switch (head[18]) {
        case 0: // as it is
            for (size_t i = 0; i < size_t(width) * readLE32(head + 12) && i < current.size(); ++i)
                current[i] = word();
            break;
        case 2:
            if (!follows)
                return false;
            for (int y = 0; y < height && !bad; y += 8)
                for (int x = 0; x < width && !bad; x += 8)
                    block(x, y, 8);
            break;
        case 3:
            current = last;
            break;
        case 4:
            current = older;
            break;
        default:
            return false; // four more the program has, that none of the files use
        }
        if (bad)
            return false;
        shown = current;
        if (follows && head[19] == 1)
            std::swap(current, last);
        else if (follows && head[19] == 2) {
            std::swap(older, last);
            std::swap(last, current);
        }
        sequence = number;
        return true;
    }
};

Decoder::Decoder() = default;
Decoder::~Decoder() = default;
Decoder::Decoder(Decoder &&) noexcept = default;
Decoder &Decoder::operator=(Decoder &&) noexcept = default;

bool Decoder::load(std::vector<uint8_t> data) {
    *this = Decoder();
    _data = std::move(data);
    std::span<const uint8_t> file;
    chunks(_data, [&file](uint32_t name, std::span<const uint8_t> contents) {
        if (name == tag("SANM"))
            file = contents;
    });
    bool pictures = true;
    const bool whole = chunks(file, [&](uint32_t name, std::span<const uint8_t> contents) {
        if (name == tag("SHDR") && contents.size() >= 18) {
            _width = readLE16(&contents[8]);
            _height = readLE16(&contents[10]);
            _frameMicros = readLE32(&contents[14]);
        } else if (name == tag("FRME")) {
            _frames.emplace_back();
            pictures &= chunks(contents, [this](uint32_t kind, std::span<const uint8_t> picture) {
                if (kind == tag("Bl16"))
                    _frames.back().push_back(picture);
            });
        }
    });
    constexpr int kLargest = 4096;
    // The pictures' own sizes are the file's, their widths whole blocks.
    for (const auto &frame : _frames)
        for (const auto &picture : frame)
            pictures &= picture.size() >= kPictureHeader && readLE32(&picture[8]) == uint32_t(_width) &&
                        readLE32(&picture[12]) == uint32_t(_height);
    if (!whole || !pictures || _frames.empty() || _width < 8 || _width % 8 != 0 || _height < 1 || _width > kLargest ||
        _height > kLargest) {
        *this = Decoder();
        return false;
    }
    _surface.create(_width, _height, PixelFormat::kRGBA32);
    _pictures = std::make_unique<Bl16>(_width, _height);
    return true;
}

bool Decoder::decodeNextFrame() {
    if (!_pictures || endOfVideo())
        return false;
    ++_frame;
    for (const auto &picture : _frames[size_t(_frame)])
        if (!_pictures->decode(picture))
            return false;
    for (int y = 0; y < _height; ++y) {
        const uint16_t *from = &_pictures->shown[size_t(y) * size_t(_width)];
        uint8_t *to = _surface.row(y);
        for (int x = 0; x < _width; ++x, to += 4) {
            const unsigned c = from[x];
            const unsigned r = c >> 11;
            const unsigned g = c >> 5 & 63;
            const unsigned b = c & 31;
            to[0] = uint8_t(r << 3 | r >> 2);
            to[1] = uint8_t(g << 2 | g >> 4);
            to[2] = uint8_t(b << 3 | b >> 2);
            to[3] = 255;
        }
    }
    return true;
}

} // namespace reluva::sanm
