// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The texture and Z buffer formats offered, and the compressed ones'
// pixels, as Microsoft's documentation of the block formats gives them.

#include "emulation/x86/directx/internal.h"

#include "emulation/x86/directx/d3d8.h"

namespace reluva::x86::dx {

namespace {

PixelFormat format(uint32_t flags, uint32_t bits, uint32_t a, uint32_t r, uint32_t g, uint32_t b) {
    PixelFormat f;
    f.flags = flags | (a ? uint32_t(kPfAlphaPixels) : 0u);
    f.bits = bits, f.a = a, f.r = r, f.g = g, f.b = b;
    return f;
}

uint32_t word(const uint8_t *p) {
    return uint32_t(p[0] | p[1] << 8);
}

// A 565 colour's channels, 0 to 255: the top bits again below.
struct Rgb {
    uint32_t r;
    uint32_t g;
    uint32_t b;
    explicit Rgb(uint32_t v) : r(v >> 11 & 31), g(v >> 5 & 63), b(v & 31) {
        r = r << 3 | r >> 2, g = g << 2 | g >> 4, b = b << 3 | b >> 2;
    }
};

// Two colours mixed, `p` parts and `q`, rounded.
uint32_t mix(const Rgb &a, uint32_t p, const Rgb &b, uint32_t q) {
    const uint32_t n = p + q;
    auto channel = [&](uint32_t x, uint32_t y) { return (x * p + y * q + n / 2) / n; };
    return channel(a.r, b.r) << 16 | channel(a.g, b.g) << 8 | channel(a.b, b.b);
}

} // namespace

bool PixelFormat::compressed() const {
    return (flags & kPfFourCC) &&
           (fourCC == kDxt1 || fourCC == kDxt2 || fourCC == kDxt3 || fourCC == kDxt4 || fourCC == kDxt5);
}

std::vector<uint32_t> fourCCs(DirectX::Formats formats) {
    if (formats == DirectX::Formats::kPlain)
        return {};
    return {kDxt1, kDxt2, kDxt3, kDxt4, kDxt5};
}

std::vector<PixelFormat> textureFormats(DirectX::Formats formats) {
    std::vector<PixelFormat> all = {
        format(kPfRgb, 16, 0, 0xf800, 0x07e0, 0x001f),           format(kPfRgb, 16, 0x8000, 0x7c00, 0x03e0, 0x001f),
        format(kPfRgb, 16, 0xf000, 0x0f00, 0x00f0, 0x000f),      format(kPfRgb, 16, 0, 0x7c00, 0x03e0, 0x001f),
        format(kPfRgb, 32, 0xff000000u, 0xff0000, 0xff00, 0xff), format(kPfRgb, 32, 0, 0xff0000, 0xff00, 0xff)};
    if (formats == DirectX::Formats::kPlain)
        return all;
    all.push_back(rgbFormat(8));
    all.push_back(format(kPfLuminance, 8, 0, 0xff, 0, 0));
    all.push_back(format(kPfLuminance, 8, 0xf0, 0x0f, 0, 0));
    all.push_back(format(kPfLuminance, 16, 0xff00, 0xff, 0, 0));
    // V8U8, L6V5U5 and L8V8U8 in 32 bits.
    all.push_back(format(kPfBumpDuDv, 16, 0, 0x00ff, 0xff00, 0));
    all.push_back(format(kPfBumpDuDv | kPfBumpLuminance, 16, 0, 0x001f, 0x03e0, 0xfc00));
    all.push_back(format(kPfBumpDuDv | kPfBumpLuminance, 32, 0, 0x0000ff, 0x00ff00, 0xff0000));
    for (const uint32_t code : fourCCs(formats)) {
        PixelFormat f;
        f.flags = kPfFourCC;
        f.fourCC = code;
        all.push_back(f);
    }
    return all;
}

bool cardTakes(const DirectX &owner, const PixelFormat &format) {
    if (!owner.card)
        return true;
    for (const uint32_t code : owner.card->textureFormats)
        if (formatOf(code) == format)
            return true;
    return false;
}

std::vector<PixelFormat> textureFormats(const DirectX &owner) {
    std::vector<PixelFormat> all = textureFormats(owner.formats);
    std::erase_if(all, [&](const PixelFormat &f) { return !cardTakes(owner, f); });
    return all;
}

std::vector<PixelFormat> depthFormats(const DirectX &owner) {
    if (owner.card && owner.card->only16)
        return {zFormat(16)};
    return depthFormats(owner.formats);
}

std::vector<uint32_t> fourCCs(const DirectX &owner) {
    std::vector<uint32_t> all = fourCCs(owner.formats);
    std::erase_if(all, [&](uint32_t code) {
        PixelFormat f;
        f.flags = kPfFourCC;
        f.fourCC = code;
        return !cardTakes(owner, f);
    });
    return all;
}

std::vector<PixelFormat> depthFormats(DirectX::Formats formats) {
    PixelFormat z24 = zFormat(32);
    z24.g = 0xffffff;
    std::vector<PixelFormat> all = {zFormat(16), z24, zFormat(32)};
    if (formats == DirectX::Formats::kPlain)
        return all;
    z24.flags |= kPfStencilBuffer;
    z24.r = 8; // dwStencilBitDepth
    z24.b = 0xff000000u;
    all.push_back(z24);
    return all;
}

void decodeBlock(uint32_t fourCC, const uint8_t *block, uint32_t *pixels) {
    const uint8_t *colors = fourCC == kDxt1 ? block : block + 8;
    const uint32_t c0 = word(colors);
    const uint32_t c1 = word(colors + 2);
    const Rgb a(c0);
    const Rgb b(c1);
    // DXT1 with the first colour no greater: a mix of the two halfway, and
    // transparent black.
    const bool four = fourCC != kDxt1 || c0 > c1;
    const uint32_t palette[4] = {0xff000000u | mix(a, 1, b, 0), 0xff000000u | mix(a, 0, b, 1),
                                 0xff000000u | (four ? mix(a, 2, b, 1) : mix(a, 1, b, 1)),
                                 four ? 0xff000000u | mix(a, 1, b, 2) : 0u};
    for (uint32_t i = 0; i < 16; ++i)
        pixels[i] = palette[colors[4 + i / 4] >> (2 * (i % 4)) & 3];
    if (fourCC == kDxt2 || fourCC == kDxt3) { // 4 bits of alpha a pixel
        for (uint32_t i = 0; i < 16; ++i)
            pixels[i] = (pixels[i] & 0xffffffu) | (block[i / 2] >> (4 * (i % 2)) & 15) * 17 << 24;
    } else if (fourCC == kDxt4 || fourCC == kDxt5) {
        // Two alphas and 3 bits a pixel: six mixes of them, or (the first no
        // greater) four, then 0 and 255.
        const uint32_t a0 = block[0];
        const uint32_t a1 = block[1];
        uint32_t alphas[8] = {a0, a1, 0, 0, 0, 0, 0, 255};
        const uint32_t steps = a0 > a1 ? 7 : 5;
        for (uint32_t i = 1; i < steps; ++i)
            alphas[i + 1] = (a0 * (steps - i) + a1 * i + steps / 2) / steps;
        uint64_t codes = 0;
        for (uint32_t i = 0; i < 6; ++i)
            codes |= uint64_t(block[2 + i]) << (8 * i);
        for (uint32_t i = 0; i < 16; ++i)
            pixels[i] = (pixels[i] & 0xffffffu) | alphas[codes >> (3 * i) & 7] << 24;
    }
}

} // namespace reluva::x86::dx
