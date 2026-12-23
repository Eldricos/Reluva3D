// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/frame_decoder.h"

#include "video/avi.h"
#include "video/cinepak.h"
#include "video/dib_video.h"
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

} // namespace reluva::video
