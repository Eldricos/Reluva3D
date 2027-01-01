// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/frame_decoder.h"

#include "video/avi.h"
#include "video/cinepak.h"
#include "video/dib_video.h"
#include "video/indeo5.h"
#include "video/msvideo1.h"

#include <algorithm>

namespace reluva::video {

namespace {

constexpr int kLargestSide = 4096; // far over any movie of these codecs' time

// Writers spelled codes in either case.
uint32_t upperCase(uint32_t code) {
    for (int shift = 0; shift < 32; shift += 8)
        if (const uint32_t c = code >> shift & 0xff; c >= 'a' && c <= 'z')
            code -= 0x20u << shift;
    return code;
}

class Indeo5Frames : public FrameDecoder {
public:
    Indeo5Frames(int width, int height) : _picture(Picture(width, height, false).surface()) {}
    bool decode(const uint8_t *data, uint32_t size) override {
        if (!size)
            return true;
        // The picture's size is the stream's own to say: one unlike the film's wouldn't fit.
        if (_decoder.decode(data, size) || _decoder.width() != _picture.w || _decoder.height() != _picture.h)
            return false;
        _decoder.rgba(_picture.pixels.data(), _picture.pitch);
        return true;
    }
    const Surface &surface() const override { return _picture; }

private:
    Indeo5Decoder _decoder;
    Surface _picture;
};

} // namespace

Picture::Picture(int width, int height, bool indexed) : _indexed(indexed) {
    _surface.create(std::max(0, width), std::max(0, height), PixelFormat::kRGBA32);
    for (size_t i = 3; i < _surface.pixels.size(); i += 4)
        _surface.pixels[i] = 255;
    if (indexed)
        _indices.resize(size_t(_surface.w) * size_t(_surface.h));
}

void Picture::setPalette(const MoviePalette &palette) {
    _palette = palette;
    if (!_indexed)
        return;
    const uint8_t *from = _indices.data();
    for (int y = 0; y < _surface.h; ++y) {
        uint8_t *to = _surface.row(y);
        for (int x = 0; x < _surface.w; ++x, to += 4)
            store(to, _palette[*from++]);
    }
}

std::unique_ptr<FrameDecoder> makeWindowsDecoder(uint32_t codec, int width, int height, int bits, bool topDown) {
    using avi::fourcc;
    if (width <= 0 || height <= 0 || width > kLargestSide || height > kLargestSide)
        return nullptr;
    codec = upperCase(codec);
    if (codec == fourcc("CVID"))
        return std::make_unique<cinepak::Decoder>(width, height);
    if (codec == fourcc("CRAM") || codec == fourcc("MSVC"))
        return bits == 8 || bits == 16 ? std::make_unique<msvideo1::Decoder>(width, height, bits) : nullptr;
    if (codec == fourcc("MRLE") && (bits == 4 || bits == 8))
        codec = bits == 4 ? kRle4 : kRle8;
    if ((codec == kRle8 && bits == 8) || (codec == kRle4 && bits == 4))
        return std::make_unique<RleVideoDecoder>(width, height, bits);
    const bool raw =
        codec == kUncompressed || codec == fourcc("DIB ") || codec == fourcc("RGB ") || codec == fourcc("RAW ");
    if (raw && DibVideoDecoder::takes(bits))
        return std::make_unique<DibVideoDecoder>(width, height, bits, topDown);
    return nullptr;
}

std::unique_ptr<FrameDecoder> makeWindowsDecoder(const FrameFormat &f) {
    if (f.width <= 0 || f.height <= 0 || f.width > kLargestSide || f.height > kLargestSide)
        return nullptr;
    if (f.compression == kBitFields)
        return f.bits == 16 || f.bits == 32 ? std::make_unique<MaskedVideoDecoder>(f) : nullptr;
    // The compression says what the data is; some writers named the codec only in the handler.
    const uint32_t first = f.compression == kUncompressed && f.handler ? f.handler : f.compression;
    for (const uint32_t codec : {first, f.compression, f.handler}) {
        if (codec == kUncompressed && f.compression != kUncompressed)
            continue; // no handler given
        if (upperCase(codec) == avi::fourcc("IV50"))
            return std::make_unique<Indeo5Frames>(f.width, f.height);
        if (f.bits == 16 && (upperCase(codec) == avi::fourcc("CRAM") || upperCase(codec) == avi::fourcc("MSVC")))
            return std::make_unique<msvideo1::Decoder>(f.width, f.height, f.bits, true);
        if (auto decoder = makeWindowsDecoder(codec, f.width, f.height, f.bits, f.topDown)) {
            decoder->setPalette(f.palette);
            return decoder;
        }
    }
    return nullptr;
}

std::unique_ptr<FrameDecoder> makeQuickTimeDecoder(uint32_t codec, int width, int height, int bits) {
    if (width <= 0 || height <= 0 || width > kLargestSide || height > kLargestSide)
        return nullptr;
    if (codec == avi::fourcc("cvid"))
        return std::make_unique<cinepak::Decoder>(width, height);
    if (codec == avi::fourcc("raw ") && (bits == 2 || DibVideoDecoder::takes(bits)))
        return std::make_unique<QuickTimeRawDecoder>(width, height, bits);
    return nullptr;
}

MoviePalette macPalette(int bits, bool grey) {
    MoviePalette palette{};
    if (grey || bits != 8) {
        const int last = (1 << std::clamp(bits, 1, 8)) - 1;
        for (int i = 0; i <= last; ++i)
            palette[size_t(i)] = uint32_t(255 - 255 * i / last) * 0x010101;
        return palette;
    }
    // A cube of 6 steps to each colour, but for its black; ten more steps of
    // red, green, blue and grey, those not in the cube; and black.
    size_t at = 0;
    for (uint32_t i = 0; i < 215; ++i)
        palette[at++] = (5 - i / 36) * 0x330000 | (5 - i / 6 % 6) * 0x3300 | (5 - i % 6) * 0x33;
    for (const uint32_t color : {0x010000u, 0x000100u, 0x000001u, 0x010101u})
        for (const uint32_t level : {0xeeu, 0xddu, 0xbbu, 0xaau, 0x88u, 0x77u, 0x55u, 0x44u, 0x22u, 0x11u})
            palette[at++] = color * level;
    return palette;
}

} // namespace reluva::video
