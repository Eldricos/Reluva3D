// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// BC1 to BC3's blocks, as Microsoft's documentation of the block
// formats gives them; a renderer without the formats draws them decoded.

#include "graphics/bc_decode.h"

#include <algorithm>
#include <cstring>

namespace reluva::gfx {

namespace {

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

void decodeBlock(TextureFormat format, const uint8_t *block, uint32_t texels[16]) {
    const uint8_t *colors = format == TextureFormat::kBc1 ? block : block + 8;
    const uint32_t c0 = word(colors);
    const uint32_t c1 = word(colors + 2);
    const Rgb a(c0);
    const Rgb b(c1);
    // BC1 with the first colour no greater: a mix of the two halfway, and
    // transparent black.
    const bool four = format != TextureFormat::kBc1 || c0 > c1;
    const uint32_t palette[4] = {0xff000000u | mix(a, 1, b, 0), 0xff000000u | mix(a, 0, b, 1),
                                 0xff000000u | (four ? mix(a, 2, b, 1) : mix(a, 1, b, 1)),
                                 four ? 0xff000000u | mix(a, 1, b, 2) : 0u};
    for (uint32_t i = 0; i < 16; ++i)
        texels[i] = palette[colors[4 + i / 4] >> (2 * (i % 4)) & 3];
    if (format == TextureFormat::kBc2) { // 4 bits of alpha a texel
        for (uint32_t i = 0; i < 16; ++i)
            texels[i] = (texels[i] & 0xffffffu) | (block[i / 2] >> (4 * (i % 2)) & 15) * 17 << 24;
    } else if (format == TextureFormat::kBc3) {
        // Two alphas and 3 bits a texel: six mixes of them, or (the first no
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
            texels[i] = (texels[i] & 0xffffffu) | alphas[codes >> (3 * i) & 7] << 24;
    }
}

void decodeLevel(TextureFormat format, int w, int h, int d, const uint8_t *data, uint8_t *rgba) {
    if (!isCompressed(format)) {
        std::memcpy(rgba, data, textureBytes(format, w, h, d));
        return;
    }
    const int across = std::max(1, (w + 3) / 4);
    const int down = std::max(1, (h + 3) / 4);
    const size_t blockBytes = format == TextureFormat::kBc1 ? 8 : 16;
    for (int slice = 0; slice < d; ++slice)
        for (int by = 0; by < down; ++by)
            for (int bx = 0; bx < across; ++bx) {
                uint32_t texels[16];
                decodeBlock(format, data, texels);
                data += blockBytes;
                for (int i = 0; i < 16; ++i) {
                    const int x = bx * 4 + i % 4;
                    const int y = by * 4 + i / 4;
                    if (x >= w || y >= h)
                        continue;
                    uint8_t *out = &rgba[((size_t(slice) * size_t(h) + size_t(y)) * size_t(w) + size_t(x)) * 4];
                    out[0] = uint8_t(texels[i] >> 16), out[1] = uint8_t(texels[i] >> 8);
                    out[2] = uint8_t(texels[i]), out[3] = uint8_t(texels[i] >> 24);
                }
            }
}

} // namespace reluva::gfx
