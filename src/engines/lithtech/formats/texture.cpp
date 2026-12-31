// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/formats/texture.h"

#include "engines/lithtech/formats/reader.h"

#include <cstddef>

namespace reluva::lithtech {

namespace {

constexpr uint32_t kVersion = 0xfffffffd;
constexpr uint16_t kAlphaKind = 2;
constexpr size_t kPaletteAt = 172;
constexpr size_t kColours = 256;
constexpr size_t kPixelsAt = kPaletteAt + kColours * 4;

} // namespace

Error readTexture(const std::vector<uint8_t> &data, Texture &out) {
    out = Texture{};
    Reader in(data);
    const uint32_t type = in.u32();
    const uint32_t version = in.u32();
    const size_t w = in.u16();
    const size_t h = in.u16();
    const uint32_t sizes = in.u32();
    out.kind = in.u16();
    in.u16();
    out.flags = in.u32();
    if (!in.ok() || type != 0 || version != kVersion || sizes != out.sizes.size())
        return Error::fail("Not a texture of the version that's read");
    out.alpha = (out.kind & kAlphaKind) != 0;
    size_t pixels = 0;
    for (size_t i = 0; i < out.sizes.size(); ++i)
        pixels += (w >> i) * (h >> i);
    if (w >> 3 == 0 || h >> 3 == 0 || data.size() != kPixelsAt + pixels + (out.alpha ? pixels / 2 : 0))
        return Error::fail("The texture's length isn't what its size says");
    const uint8_t *palette = data.data() + kPaletteAt;
    const uint8_t *index = data.data() + kPixelsAt;
    const uint8_t *alpha = index + pixels;
    for (size_t i = 0; i < out.sizes.size(); ++i) {
        image::Image &image = out.sizes[i];
        image.w = int(w >> i);
        image.h = int(h >> i);
        const size_t n = (w >> i) * (h >> i);
        image.rgba.resize(n * 4);
        for (size_t p = 0; p < n; ++p) {
            const uint8_t *colour = palette + size_t(index[p]) * 4; // its own alpha, then red, green, blue
            uint8_t *pixel = image.rgba.data() + p * 4;
            pixel[0] = colour[1];
            pixel[1] = colour[2];
            pixel[2] = colour[3];
            // The left of each two pixels is in the low half of their byte.
            pixel[3] = out.alpha ? uint8_t((alpha[p / 2] >> (p % 2 * 4) & 15) * 17) : uint8_t(255);
        }
        index += n;
        alpha += n / 2;
    }
    return Error::success();
}

Error readSprite(const std::vector<uint8_t> &data, Sprite &out) {
    out = Sprite{};
    Reader in(data);
    const uint32_t count = in.u32();
    out.rate = in.u32();
    in.take(12);
    for (uint32_t i = 0; i < count && in.ok(); ++i)
        out.textures.push_back(in.text());
    if (!in.ok() || in.left() != 0) {
        out = Sprite{};
        return Error::fail("Not a sprite, or a damaged one");
    }
    return Error::success();
}

} // namespace reluva::lithtech
