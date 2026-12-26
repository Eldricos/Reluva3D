// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DXT's blocks as Microsoft's documentation of the formats gives them:
// two 5:6:5 colours and two mixes of them, 2 bits a pixel; DXT3's alpha 4
// bits a pixel; DXT5's two alphas and six or four mixes, 3 bits a pixel.

#include "image/dxt.h"

#include <algorithm>
#include <string>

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
        r = r << 3 | r >> 2;
        g = g << 2 | g >> 4;
        b = b << 3 | b >> 2;
    }
};

// Two colours mixed, `p` parts and `q`, rounded, as R, G, B, A.
void mix(const Rgb &a, uint32_t p, const Rgb &b, uint32_t q, uint8_t *out) {
    const uint32_t n = p + q;
    auto channel = [&](uint32_t x, uint32_t y) { return uint8_t((x * p + y * q + n / 2) / n); };
    out[0] = channel(a.r, b.r);
    out[1] = channel(a.g, b.g);
    out[2] = channel(a.b, b.b);
    out[3] = 255;
}

} // namespace

size_t dxtBytes(DXTFormat format, int w, int h) {
    return size_t((std::max(w, 0) + 3) / 4) * size_t((std::max(h, 0) + 3) / 4) * dxtBlockBytes(format);
}

void decodeDXTBlock(DXTFormat format, const uint8_t *block, uint8_t rgba[64]) {
    const uint8_t *colors = format == DXTFormat::kDXT1 ? block : block + 8;
    const uint32_t c0 = word(colors);
    const uint32_t c1 = word(colors + 2);
    const Rgb a(c0);
    const Rgb b(c1);
    // DXT1 with the first colour no greater: a mix of the two halfway, and
    // transparent black.
    const bool four = format != DXTFormat::kDXT1 || c0 > c1;
    uint8_t palette[4][4] = {};
    mix(a, 1, b, 0, palette[0]);
    mix(a, 0, b, 1, palette[1]);
    if (four) {
        mix(a, 2, b, 1, palette[2]);
        mix(a, 1, b, 2, palette[3]);
    } else {
        mix(a, 1, b, 1, palette[2]);
    }
    for (int i = 0; i < 16; ++i)
        std::copy_n(palette[colors[4 + i / 4] >> (2 * (i % 4)) & 3], 4, rgba + 4 * i);
    if (format == DXTFormat::kDXT3) {
        for (int i = 0; i < 16; ++i)
            rgba[4 * i + 3] = uint8_t((block[i / 2] >> (4 * (i % 2)) & 15) * 17);
    } else if (format == DXTFormat::kDXT5) {
        // Two alphas and 3 bits a pixel: six mixes of them, or (the first no
        // greater) four, then 0 and 255.
        const uint32_t a0 = block[0];
        const uint32_t a1 = block[1];
        uint32_t alphas[8] = {a0, a1, 0, 0, 0, 0, 0, 255};
        const uint32_t steps = a0 > a1 ? 7 : 5;
        for (uint32_t i = 1; i < steps; ++i)
            alphas[i + 1] = (a0 * (steps - i) + a1 * i + steps / 2) / steps;
        uint64_t codes = 0;
        for (int i = 0; i < 6; ++i)
            codes |= uint64_t(block[2 + i]) << (8 * i);
        for (int i = 0; i < 16; ++i)
            rgba[4 * i + 3] = uint8_t(alphas[codes >> (3 * i) & 7]);
    }
}

Error decodeDXT(DXTFormat format, const uint8_t *data, size_t size, int w, int h, Image &out) {
    out = {};
    const size_t need = dxtBytes(format, w, h);
    if (w <= 0 || h <= 0 || size < need)
        return Error::fail("a " + std::to_string(w) + " x " + std::to_string(h) + " DXT picture needs " +
                           std::to_string(need) + " bytes, not " + std::to_string(size));
    out.w = w;
    out.h = h;
    out.rgba.resize(size_t(w) * size_t(h) * 4);
    const int across = (w + 3) / 4;
    uint8_t pixels[64];
    for (int by = 0; by < (h + 3) / 4; ++by)
        for (int bx = 0; bx < across; ++bx) {
            decodeDXTBlock(format, data + (size_t(by) * size_t(across) + size_t(bx)) * dxtBlockBytes(format), pixels);
            for (int y = 0; y < 4 && by * 4 + y < h; ++y)
                for (int x = 0; x < 4 && bx * 4 + x < w; ++x)
                    std::copy_n(pixels + 4 * (y * 4 + x), 4, out.pixel(bx * 4 + x, by * 4 + y));
        }
    return {};
}

} // namespace reluva::image
