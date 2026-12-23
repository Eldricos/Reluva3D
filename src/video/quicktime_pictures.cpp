// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// QuickTime's codecs behind the one interface a movie or a PICT uses.

#include "video/quicktime.h"

#include "common/bytes.h"
#include "image/image.h"
#include "video/cinepak.h"
#include "video/qtrle.h"
#include "video/rpza.h"
#include "video/smc.h"
#include "video/svq1.h"

#include <utility>

namespace reluva::quicktime {

namespace {

/** A codec with decode() and an RGBA32 surface() of its own. */
template<class Codec>
class Direct : public PictureDecoder {
public:
    template<class... Args>
    explicit Direct(Args... args) : _codec(args...) {}

    bool decode(const uint8_t *data, uint32_t size) override { return _codec.decode(data, size); }
    const Surface &surface() const override { return _codec.surface(); }

private:
    Codec _codec;
};

/** Apple Graphics, its indices shown in the movie's palette. */
class Indexed : public PictureDecoder {
public:
    explicit Indexed(const ImageDescription &image) : _codec(image.width, image.height), _palette(image.palette) {
        _picture.create(image.width, image.height, PixelFormat::kRGBA32);
    }

    bool decode(const uint8_t *data, uint32_t size) override {
        const bool whole = _codec.decode(data, size);
        const Surface &from = _codec.surface();
        for (size_t i = 0; i < from.pixels.size(); ++i) {
            const Color &c = _palette[from.pixels[i]];
            uint8_t *out = &_picture.pixels[i * 4];
            out[0] = c.r;
            out[1] = c.g;
            out[2] = c.b;
            out[3] = 255;
        }
        return whole;
    }
    const Surface &surface() const override { return _picture; }
    const Surface *indices() const override { return &_codec.surface(); }

private:
    smc::Decoder _codec;
    std::array<Color, 256> _palette;
    Surface _picture;
};

/** Pictures each whole by itself. */
class Still : public PictureDecoder {
public:
    explicit Still(const ImageDescription &image) : _image(image) {
        _picture.create(image.width, image.height, PixelFormat::kRGBA32);
    }

    bool decode(const uint8_t *data, uint32_t size) override {
        if (size == 0)
            return true;
        return _image.codec == tagBE('r', 'a', 'w', ' ') ? raw(data, size) : jpeg(data, size);
    }
    const Surface &surface() const override { return _picture; }

private:
    bool raw(const uint8_t *data, uint32_t size) {
        // Rows of whole 16-bit words.
        const size_t row = (size_t(_picture.w) * 3 + 1) & ~size_t(1);
        if (size < row * size_t(_picture.h))
            return false;
        for (int y = 0; y < _picture.h; ++y) {
            const uint8_t *from = data + size_t(y) * row;
            uint8_t *out = _picture.row(y);
            for (int x = 0; x < _picture.w; ++x, from += 3, out += 4) {
                out[0] = from[0];
                out[1] = from[1];
                out[2] = from[2];
                out[3] = 255;
            }
        }
        return true;
    }
    bool jpeg(const uint8_t *data, uint32_t size) {
        image::Image decoded;
        if (image::decode(std::vector<uint8_t>(data, data + size), decoded))
            return false;
        _picture.w = decoded.w;
        _picture.h = decoded.h;
        _picture.pitch = decoded.w * 4;
        _picture.pixels = std::move(decoded.rgba);
        return true;
    }

    ImageDescription _image;
    Surface _picture;
};

} // namespace

std::unique_ptr<PictureDecoder> PictureDecoder::create(const ImageDescription &image) {
    // Past this a size is damage, not a picture.
    constexpr int kMostSide = 16384;
    const int w = image.width;
    const int h = image.height;
    if (w <= 0 || h <= 0 || w > kMostSide || h > kMostSide)
        return nullptr;
    switch (image.codec) {
    case tagBE('c', 'v', 'i', 'd'):
        return std::make_unique<Direct<cinepak::Decoder>>(w, h);
    case tagBE('S', 'V', 'Q', '1'):
        return std::make_unique<Direct<svq1::Decoder>>(w, h);
    case tagBE('r', 'p', 'z', 'a'):
        return std::make_unique<Direct<rpza::Decoder>>(w, h);
    case tagBE('r', 'l', 'e', ' '):
        return image.depth == 24 || image.depth == 32 ? std::make_unique<Direct<qtrle::Decoder>>(w, h, image.depth)
                                                      : nullptr;
    case tagBE('s', 'm', 'c', ' '):
        return image.hasPalette ? std::make_unique<Indexed>(image) : nullptr;
    case tagBE('r', 'a', 'w', ' '):
        return image.depth == 24 ? std::make_unique<Still>(image) : nullptr;
    case tagBE('j', 'p', 'e', 'g'):
        return std::make_unique<Still>(image);
    default:
        return nullptr;
    }
}

} // namespace reluva::quicktime
