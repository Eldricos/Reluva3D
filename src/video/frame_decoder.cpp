// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/frame_decoder.h"

#include "video/avi.h"
#include "video/cinepak.h"
#include "video/indeo5.h"
#include "video/msvideo1.h"

#include <algorithm>

namespace reluva::video {

namespace {

using avi::fourcc;

constexpr uint32_t kRgb = 0;
constexpr uint32_t kRle8 = 1;
constexpr uint32_t kBitFields = 3;
constexpr int kLargest = 8192; // pixels a side: more is a damaged header

// Letters in upper case, as writers spelled the codes in either.
uint32_t upper(uint32_t code) {
    for (int shift = 0; shift < 32; shift += 8)
        if (const uint32_t ch = code >> shift & 0xff; ch >= 'a' && ch <= 'z')
            code -= 0x20u << shift;
    return code;
}

void put(Surface &picture, int x, int y, uint32_t rgb) {
    uint8_t *p = picture.row(y) + 4 * x;
    p[0] = uint8_t(rgb >> 16);
    p[1] = uint8_t(rgb >> 8);
    p[2] = uint8_t(rgb);
    p[3] = 0xff;
}

Surface black(int width, int height) {
    Surface s;
    s.create(width, height, PixelFormat::kRGBA32);
    for (size_t i = 3; i < s.pixels.size(); i += 4)
        s.pixels[i] = 0xff;
    return s;
}

class Cinepak : public FrameDecoder {
public:
    explicit Cinepak(const FrameFormat &f) : _decoder(f.width, f.height) {}
    bool decode(const uint8_t *data, size_t size) override { return _decoder.decode(data, uint32_t(size)); }
    const Surface &picture() const override { return _decoder.surface(); }

private:
    cinepak::Decoder _decoder;
};

class MsVideo1 : public FrameDecoder {
public:
    explicit MsVideo1(const FrameFormat &f) : _decoder(f.width, f.height, f.bits) { _decoder.setPalette(f.palette); }
    bool decode(const uint8_t *data, size_t size) override { return _decoder.decode(data, uint32_t(size)); }
    const Surface &picture() const override { return _decoder.surface(); }

private:
    msvideo1::Decoder _decoder;
};

class Indeo5 : public FrameDecoder {
public:
    explicit Indeo5(const FrameFormat &f) : _picture(black(f.width, f.height)) {}
    bool decode(const uint8_t *data, size_t size) override {
        if (!size)
            return true;
        // The picture's size is the stream's own to say: one unlike the film's wouldn't fit.
        if (_decoder.decode(data, size) || _decoder.width() != _picture.w || _decoder.height() != _picture.h)
            return false;
        _decoder.rgba(_picture.pixels.data(), _picture.pitch);
        return true;
    }
    const Surface &picture() const override { return _picture; }

private:
    Indeo5Decoder _decoder;
    Surface _picture;
};

class Uncompressed : public FrameDecoder {
public:
    explicit Uncompressed(const FrameFormat &f) : _format(f), _picture(black(f.width, f.height)) {
        if (f.compression != kBitFields && f.bits == 32)
            _format.masks = {0xff0000, 0xff00, 0xff};
        else if (f.compression != kBitFields)
            _format.masks = FrameFormat().masks;
    }
    bool decode(const uint8_t *data, size_t size) override {
        if (!size)
            return true;
        const size_t bytes = size_t(_format.bits / 8);
        const size_t stride = (size_t(_format.width) * bytes + 3) / 4 * 4;
        for (int i = 0; i < _format.height; ++i) {
            const size_t start = size_t(i) * stride;
            if (start + size_t(_format.width) * bytes > size)
                return false;
            const int y = _format.topDown ? i : _format.height - 1 - i;
            for (int x = 0; x < _format.width; ++x) {
                const uint8_t *p = data + start + size_t(x) * bytes;
                uint32_t value = 0;
                for (size_t b = 0; b < bytes; ++b)
                    value |= uint32_t(p[b]) << (8 * b);
                put(_picture, x, y, colour(value));
            }
        }
        return true;
    }
    const Surface &picture() const override { return _picture; }

private:
    uint32_t colour(uint32_t value) const {
        if (_format.bits == 8)
            return _format.palette[value];
        if (_format.bits == 24)
            return value;
        uint32_t rgb = 0;
        for (const uint32_t mask : _format.masks) {
            const uint32_t low = mask & (~mask + 1);
            rgb = rgb << 8 | (mask ? uint32_t(uint64_t((value & mask) / low) * 255 / (mask / low)) : 0);
        }
        return rgb;
    }

    FrameFormat _format;
    Surface _picture;
};

// Microsoft RLE, bitmaps' own BI_RLE8: runs of a palette's colours from the
// bottom row up, what a frame passes over staying as it was.
class Rle8 : public FrameDecoder {
public:
    explicit Rle8(const FrameFormat &f) : _palette(f.palette), _picture(black(f.width, f.height)) {}
    bool decode(const uint8_t *data, size_t size) override {
        int x = 0;
        int row = 0; // from the bottom
        for (size_t at = 0; at + 2 <= size;) {
            const int count = data[at];
            const int code = data[at + 1];
            at += 2;
            if (count) {
                for (int i = 0; i < count; ++i)
                    pixel(x++, row, uint8_t(code));
            } else if (code == 0) { // the row's end
                x = 0;
                ++row;
            } else if (code == 1) { // the picture's
                return true;
            } else if (code == 2) { // on by so many pixels and rows
                if (at + 2 > size)
                    return false;
                x += data[at];
                row += data[at + 1];
                at += 2;
            } else { // so many pixels as they are, made up to an even count
                if (at + size_t(code) > size)
                    return false;
                for (int i = 0; i < code; ++i)
                    pixel(x++, row, data[at + size_t(i)]);
                at += size_t(code + (code & 1));
            }
        }
        return true;
    }
    const Surface &picture() const override { return _picture; }

private:
    void pixel(int x, int row, uint8_t value) {
        if (x < _picture.w && row < _picture.h)
            put(_picture, x, _picture.h - 1 - row, _palette[value]);
    }

    std::array<uint32_t, 256> _palette;
    Surface _picture;
};

} // namespace

std::unique_ptr<FrameDecoder> FrameDecoder::make(const FrameFormat &f) {
    if (f.width <= 0 || f.height <= 0 || f.width > kLargest || f.height > kLargest)
        return nullptr;
    // The compression says what the data is; some writers named the codec only in the handler.
    for (const uint32_t code : {upper(f.compression), upper(f.handler)}) {
        if (code == fourcc("CVID"))
            return std::make_unique<Cinepak>(f);
        if ((code == fourcc("CRAM") || code == fourcc("MSVC")) && (f.bits == 8 || f.bits == 16))
            return std::make_unique<MsVideo1>(f);
        if (code == fourcc("IV50"))
            return std::make_unique<Indeo5>(f);
        if ((code == kRle8 || code == fourcc("MRLE")) && f.bits == 8)
            return std::make_unique<Rle8>(f);
    }
    if ((f.compression == kRgb && (f.bits == 8 || f.bits == 16 || f.bits == 24 || f.bits == 32)) ||
        (f.compression == kBitFields && (f.bits == 16 || f.bits == 32)))
        return std::make_unique<Uncompressed>(f);
    return nullptr;
}

} // namespace reluva::video
