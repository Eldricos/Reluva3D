// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/pict.h"

#include "common/bytes.h"
#include "video/quicktime.h"

#include <algorithm>
#include <array>
#include <string>

namespace reluva::pict {

namespace {

constexpr size_t kProgramHeader = 512;

enum Op : uint16_t {
    kNop = 0x0000,
    kClip = 0x0001,
    kForeground = 0x001a,
    kBackground = 0x001b,
    kHiliteColor = 0x001d,
    kDefaultHilite = 0x001e,
    kOpColor = 0x001f,
    kPackBitsRect = 0x0098,
    kDirectBitsRect = 0x009a,
    kShortComment = 0x00a0,
    kLongComment = 0x00a1,
    kEnd = 0x00ff,
    kHeader = 0x0c00,
    kQuickTime = 0x8200,
};

struct Rect {
    int top = 0;
    int left = 0;
    int bottom = 0;
    int right = 0;
    int width() const { return right - left; }
    int height() const { return bottom - top; }
};

/** The picture's bytes in order; those past the end are 0, and ended() says so. */
class Reader {
public:
    Reader(const std::vector<uint8_t> &data, size_t at) : _data(data), _at(at) {}

    uint8_t u8() { return _at < _data.size() ? _data[_at++] : (_ended = true, uint8_t(0)); }
    uint16_t u16() {
        const int high = u8();
        return uint16_t(high << 8 | u8());
    }
    uint32_t u32() {
        const uint32_t high = u16();
        return high << 16 | u16();
    }
    Rect rect() {
        Rect r;
        r.top = int16_t(u16());
        r.left = int16_t(u16());
        r.bottom = int16_t(u16());
        r.right = int16_t(u16());
        return r;
    }
    void skip(size_t n) {
        if (n > left())
            _ended = true;
        _at += std::min(n, left());
    }
    size_t at() const { return _at; }
    size_t left() const { return _data.size() - _at; }
    const uint8_t *here() const { return _data.data() + _at; }
    bool ended() const { return _ended; }

private:
    const std::vector<uint8_t> &_data;
    size_t _at;
    bool _ended = false;
};

/** Apple's PackBits, in units of 1 or 2 bytes, until `out` is full or the row's bytes are used. */
void unpackBits(const uint8_t *p, const uint8_t *end, size_t unit, std::vector<uint8_t> &out) {
    size_t at = 0;
    while (p < end && at < out.size()) {
        const int code = int8_t(*p++);
        if (code == -128)
            continue;
        const size_t count = size_t(code < 0 ? 1 - code : code + 1) * unit;
        const size_t stored = code < 0 ? unit : count;
        if (size_t(end - p) < stored || out.size() - at < count)
            return;
        for (size_t i = 0; i < count; ++i)
            out[at++] = p[i % stored];
        p += stored;
    }
}

/** Reads one picture's orders, drawing its bitmaps. */
class Drawing {
public:
    Drawing(const std::vector<uint8_t> &data, image::Image &out, Alpha alpha)
        : _in(data, kProgramHeader + 2), _out(out), _alpha(alpha) {}

    Error run() {
        _frame = _in.rect();
        constexpr int kMostSide = 8192;
        if (_frame.width() <= 0 || _frame.height() <= 0 || _frame.width() > kMostSide || _frame.height() > kMostSide)
            return Error::fail("The picture has no size");
        _out.w = _frame.width();
        _out.h = _frame.height();
        // Paper is white.
        _out.rgba.assign(size_t(_out.w) * size_t(_out.h) * 4, 255);
        _in.skip(4); // the version
        while (!_in.ended()) {
            // Each order starts on a whole 16-bit word.
            if (_in.at() & 1)
                _in.skip(1);
            const uint16_t op = _in.u16();
            Error failed;
            switch (op) {
            case kNop:
            case kDefaultHilite:
                break;
            case kClip:
                _in.skip(size_t(std::max<int>(_in.u16(), 2)) - 2);
                break;
            case kHeader:
                _in.skip(24);
                break;
            case kForeground:
            case kBackground:
            case kHiliteColor:
            case kOpColor:
                _in.skip(6);
                break;
            case kShortComment:
                _in.skip(2);
                break;
            case kLongComment:
                _in.skip(2);
                _in.skip(_in.u16());
                break;
            case kPackBitsRect:
            case kDirectBitsRect:
                failed = bitmap(op == kDirectBitsRect);
                break;
            case kQuickTime:
                failed = compressed();
                break;
            default:
                return _drawn ? Error::success()
                              : Error::fail("The picture's order " + std::to_string(op) + " isn't read");
            }
            if (!failed.ok)
                return failed;
        }
        return _drawn ? Error::success() : Error::fail("The picture has no bitmap");
    }

private:
    void put(int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
        if (x < 0 || y < 0 || x >= _out.w || y >= _out.h)
            return;
        uint8_t *p = _out.pixel(x, y);
        p[0] = r;
        p[1] = g;
        p[2] = b;
        p[3] = a;
    }

    /** A pixel map, its rows packed: `direct` when its pixels are colours, else they name a colour table's. */
    Error bitmap(bool direct) {
        if (direct)
            _in.skip(4); // an address
        const uint16_t rowWord = _in.u16();
        const size_t rowBytes = rowWord & 0x3fff;
        const Rect bounds = _in.rect();
        if (!(rowWord & 0x8000))
            return Error::fail("The picture's black and white bitmaps aren't read");
        _in.skip(2);
        const int packing = _in.u16();
        _in.skip(4 + 4 + 4 + 2);
        const int bits = _in.u16();
        const int parts = _in.u16();
        _in.skip(2 + 4 + 4 + 4);
        std::array<Color, 256> table{};
        if (!direct) {
            _in.skip(4);
            const bool inOrder = _in.u16() & 0x8000;
            const int count = _in.u16() + 1;
            for (int i = 0; i < count && !_in.ended(); ++i) {
                const int index = _in.u16();
                const Color color{uint8_t(_in.u16() >> 8), uint8_t(_in.u16() >> 8), uint8_t(_in.u16() >> 8)};
                table[size_t(inOrder ? i : index) & 255] = color;
            }
        }
        const Rect from = _in.rect();
        const Rect to = _in.rect();
        _in.skip(2); // the transfer mode
        const int width = bounds.width();
        const int height = bounds.height();
        const bool known = direct ? (bits == 16 || bits == 32) : bits == 8;
        if (!known || width <= 0 || height <= 0 || from.width() != to.width() || from.height() != to.height())
            return Error::fail("The picture's bitmap isn't of a kind read");

        // Packed by bytes or words, by the parts of a colour, or not at all.
        const bool planes = bits == 32 && packing != 1;
        const bool packed = rowBytes >= 8 && packing != 1;
        std::vector<uint8_t> row(planes ? size_t(width) * size_t(parts) : rowBytes);
        if (row.size() < size_t(width) * size_t(planes ? parts : bits / 8) || (planes && (parts < 3 || parts > 4)))
            return Error::fail("The picture's bitmap is damaged");
        for (int y = 0; y < height; ++y) {
            const size_t stored = !packed ? rowBytes : rowBytes > 250 ? _in.u16() : _in.u8();
            if (_in.ended() || stored > _in.left())
                return Error::fail("The picture's bitmap is cut short");
            if (packed)
                unpackBits(_in.here(), _in.here() + stored, bits == 16 ? 2 : 1, row);
            else
                std::copy_n(_in.here(), std::min(stored, row.size()), row.begin());
            _in.skip(stored);
            const int toY = bounds.top + y - from.top + to.top - _frame.top;
            for (int x = 0; x < width; ++x) {
                const int toX = bounds.left + x - from.left + to.left - _frame.left;
                const size_t n = size_t(x);
                const size_t across = size_t(width);
                if (planes) {
                    const size_t first = parts == 4 ? across : 0;
                    put(toX, toY, row[first + n], row[first + across + n], row[first + 2 * across + n],
                        first && _alpha == Alpha::kKeep ? row[n] : uint8_t(255));
                } else if (bits == 32) {
                    put(toX, toY, row[n * 4 + 1], row[n * 4 + 2], row[n * 4 + 3]);
                } else if (bits == 16) {
                    const int v = readBE16(&row[n * 2]);
                    const auto part = [](int five) { return uint8_t(five << 3 | five >> 2); };
                    put(toX, toY, part((v >> 10) & 31), part((v >> 5) & 31), part(v & 31));
                } else {
                    const Color &c = table[row[n]];
                    put(toX, toY, c.r, c.g, c.b);
                }
            }
        }
        _drawn = true;
        return Error::success();
    }

    /** A picture of one of QuickTime's codecs. */
    Error compressed() {
        const size_t size = _in.u32();
        if (size > _in.left())
            return Error::fail("The picture is cut short");
        const uint8_t *p = _in.here();
        // Version, matrix, matte size and place, mode, source, accuracy, mask size.
        constexpr size_t kFixed = 2 + 36 + 4 + 8 + 2 + 8 + 4 + 4;
        if (size < kFixed)
            return Error::fail("The picture is damaged");
        const auto whole = [&](size_t at) { return int(int32_t(readBE32(p + at)) >> 16); };
        const int left = whole(2 + 24) - _frame.left;
        const int top = whole(2 + 28) - _frame.top;
        const uint32_t matte = readBE32(p + 38);
        const uint32_t mask = readBE32(p + 64);
        if (matte)
            return Error::fail("The picture's matte isn't read");
        quicktime::ImageDescription image;
        if (mask > size - kFixed || !image.parse(p + kFixed + mask, size - kFixed - mask))
            return Error::fail("The picture is damaged");
        const size_t data = kFixed + mask + readBE32(p + kFixed + mask);
        if (data > size)
            return Error::fail("The picture is damaged");
        const auto decoder = quicktime::PictureDecoder::create(image);
        if (!decoder || !decoder->decode(p + data, uint32_t(size - data)))
            return Error::fail("The picture's codec isn't read, or it's damaged");
        const Surface &s = decoder->surface();
        for (int y = 0; y < std::min(s.h, image.height); ++y)
            for (int x = 0; x < std::min(s.w, image.width); ++x) {
                const uint8_t *from = s.row(y) + x * 4;
                put(left + x, top + y, from[0], from[1], from[2]);
            }
        _in.skip(size);
        _drawn = true;
        return Error::success();
    }

    Reader _in;
    image::Image &_out;
    Rect _frame;
    Alpha _alpha;
    bool _drawn = false;
};

} // namespace

bool isPict(const std::vector<uint8_t> &data) {
    return data.size() > kProgramHeader + 14 && readBE32(&data[kProgramHeader + 10]) == 0x001102ff;
}

Error decode(const std::vector<uint8_t> &data, image::Image &out, Alpha alpha) {
    if (!isPict(data))
        return Error::fail("Not a Macintosh picture");
    return Drawing(data, out, alpha).run();
}

} // namespace reluva::pict
