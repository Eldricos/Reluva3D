// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DXT1 to DXT5's blocks, as Microsoft's documentation of the block
// formats gives them.

#include "image/dxt.h"

namespace reluva::image {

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

bool isDxt(uint32_t fourCC) {
    return fourCC == kDxt1 || fourCC == kDxt2 || fourCC == kDxt3 || fourCC == kDxt4 || fourCC == kDxt5;
}

void decodeDxtBlock(uint32_t fourCC, const uint8_t *block, uint32_t pixels[16]) {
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

} // namespace reluva::image
