// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/picture.h"

#include "common/bytes.h"
#include "engines/factor5/formats/read.h"

#include <algorithm>
#include <utility>

namespace reluva::factor5 {

namespace {

// No side of any of the game's pictures is longer than this.
constexpr int kMaxSide = 8192;

size_t halfBytes(size_t pixels) {
    return (pixels + 1) / 2;
}

uint8_t nibble(std::span<const uint8_t> bytes, size_t i) {
    return i % 2 == 0 ? bytes[i / 2] >> 4 : bytes[i / 2] & 15;
}

bool knownSize(const PixelLayout &layout) {
    return layout.w > 0 && layout.h > 0 && layout.w <= kMaxSide && layout.h <= kMaxSide &&
           layout.code <= PixelCode::kIntensity8;
}

size_t colorPlane(const PixelLayout &layout) {
    const size_t pixels = size_t(layout.w) * size_t(layout.h);
    switch (layout.code) {
    case PixelCode::kIndexed4:
    case PixelCode::kIntensity4:
        return halfBytes(pixels);
    case PixelCode::kIndexed8:
    case PixelCode::kIntensity8:
        return pixels;
    case PixelCode::kColor16:
        return pixels * 2;
    case PixelCode::kColor24:
        return pixels * (layout.flags & kPixelAlpha ? 4 : 3);
    }
    return 0;
}

// The bits of each pixel's alpha in a plane of its own, after the colours.
int alphaPlaneBits(const PixelLayout &layout) {
    if (layout.code == PixelCode::kColor16)
        return layout.flags & kPixelAlphaPlane8 ? 8 : layout.flags & kPixelAlphaPlane4 ? 4 : 0;
    if (layout.flags & kPixelAlpha)
        return layout.code == PixelCode::kIntensity4 ? 4 : layout.code == PixelCode::kIntensity8 ? 8 : 0;
    return 0;
}

} // namespace

size_t pixelBytes(const PixelLayout &layout) {
    const size_t pixels = size_t(layout.w) * size_t(layout.h);
    const int bits = alphaPlaneBits(layout);
    return colorPlane(layout) + (bits == 8 ? pixels : bits == 4 ? halfBytes(pixels) : 0);
}

size_t paletteColorBytes(const PixelLayout &layout) {
    return layout.flags & kPixelAlpha ? 4 : 3;
}

size_t paletteBytes(const PixelLayout &layout) {
    const size_t colors = layout.code == PixelCode::kIndexed4 ? 16 : layout.code == PixelCode::kIndexed8 ? 256 : 0;
    return colors * paletteColorBytes(layout);
}

image::Image decodePixels(const PixelLayout &layout, std::span<const uint8_t> pixels,
                          std::span<const uint8_t> palette) {
    image::Image img;
    img.w = layout.w;
    img.h = layout.h;
    const size_t count = size_t(layout.w) * size_t(layout.h);
    img.rgba.resize(count * 4);
    const size_t colorBytes = paletteColorBytes(layout);
    const int alphaBits = alphaPlaneBits(layout);
    const std::span<const uint8_t> alpha = pixels.subspan(colorPlane(layout));
    for (size_t i = 0; i < count; ++i) {
        uint8_t *out = &img.rgba[i * 4];
        out[3] = 255;
        switch (layout.code) {
        case PixelCode::kIndexed4:
        case PixelCode::kIndexed8: {
            const size_t index = layout.code == PixelCode::kIndexed4 ? nibble(pixels, i) : pixels[i];
            std::copy_n(&palette[index * colorBytes], colorBytes, out);
            break;
        }
        case PixelCode::kColor16: {
            const unsigned v = readLE16(&pixels[i * 2]);
            out[0] = uint8_t((v >> 11) * 255 / 31);
            out[1] = uint8_t((v >> 5 & 63) * 255 / 63);
            out[2] = uint8_t((v & 31) * 255 / 31);
            break;
        }
        case PixelCode::kColor24:
            std::copy_n(&pixels[i * colorBytes], colorBytes, out);
            break;
        case PixelCode::kIntensity4:
            std::fill_n(out, 3, uint8_t(nibble(pixels, i) * 17));
            break;
        case PixelCode::kIntensity8:
            std::fill_n(out, 3, pixels[i]);
            break;
        }
        if (alphaBits == 8)
            out[3] = alpha[i];
        else if (alphaBits == 4)
            out[3] = uint8_t(nibble(alpha, i) * 17);
        if (layout.flags & kPixelKey && (readLE32(out) & 0xffffff) == (layout.key & 0xffffff))
            out[3] = 0;
    }
    return img;
}

Error parsePicture(std::span<const uint8_t> data, image::Image &out, PixelLayout &layout) {
    if (data.size() < kPictureHeaderSize || readLE16(&data[2]) != 0 || readLE32(&data[8]) != 0)
        return Error::fail("Not a picture");
    layout = {readLE16(&data[4]), readLE16(&data[6]), PixelCode(data[0]), data[1], 0};
    if (!knownSize(layout))
        return Error::fail("Not a picture");
    const size_t palette = paletteBytes(layout);
    if (data.size() != kPictureHeaderSize + palette + pixelBytes(layout))
        return Error::fail("The picture's size is wrong");
    out = decodePixels(layout, data.subspan(kPictureHeaderSize + palette), data.subspan(kPictureHeaderSize, palette));
    return Error::success();
}

Error parsePictureRecord(std::span<const uint8_t> data, size_t at, size_t base, NamedPicture &out) {
    const Error damaged = Error::fail("A picture's record is damaged");
    if (!inside(data, at, kPictureRecordSize))
        return damaged;
    const uint8_t *r = &data[at];
    const uint64_t pixels = base + uint64_t(readLE32(r));
    const uint64_t palette = base + uint64_t(readLE32(r + 32));
    const uint64_t name = base + uint64_t(readLE32(r + 36));
    out.layout = {readLE16(r + 40), readLE16(r + 42), PixelCode(r[46]), r[47], readLE32(r + 48)};
    if (!knownSize(out.layout) || !inside(data, pixels, pixelBytes(out.layout)) || name >= data.size())
        return damaged;
    const size_t paletteSize = paletteBytes(out.layout);
    if (paletteSize != 0 && !inside(data, palette, paletteSize))
        return damaged;
    out.name = readName(data, size_t(name), data.size() - size_t(name));
    out.image = decodePixels(out.layout, data.subspan(size_t(pixels), pixelBytes(out.layout)),
                             data.subspan(paletteSize ? size_t(palette) : 0, paletteSize));
    return Error::success();
}

Error parseSprites(std::span<const uint8_t> data, std::vector<NamedPicture> &out) {
    out.clear();
    for (size_t at = 0; at < data.size();) {
        if (!inside(data, at, 4))
            return Error::fail("The sprites are cut short");
        const size_t size = readLE32(&data[at]);
        if (size < kPictureRecordSize || !inside(data, at + 4, size))
            return Error::fail("The sprites are cut short");
        NamedPicture sprite;
        const auto block = data.subspan(at + 4, size);
        if (Error err = parsePictureRecord(block, 0, 0, sprite))
            return err;
        out.push_back(std::move(sprite));
        at = (at + 4 + size + 3) & ~size_t(3);
    }
    return out.empty() ? Error::fail("No sprites") : Error::success();
}

} // namespace reluva::factor5
