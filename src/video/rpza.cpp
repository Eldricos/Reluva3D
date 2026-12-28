// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/rpza.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::rpza {

namespace {

// `a` parts of one RGB555 colour with 32 - a of another, each part by itself.
uint16_t mix(uint16_t one, uint16_t other, int a) {
    int out = 0;
    for (int shift = 0; shift <= 10; shift += 5)
        out |= (((one >> shift) & 31) * a + ((other >> shift) & 31) * (32 - a)) >> 5 << shift;
    return uint16_t(out);
}

} // namespace

Decoder::Decoder(int width, int height) : _blocksWide((width + 3) / 4), _blocksHigh((height + 3) / 4) {
    _picture.create(width, height, PixelFormat::kRGBA32);
    for (size_t i = 3; i < _picture.pixels.size(); i += 4)
        _picture.pixels[i] = 255;
}

void Decoder::put(int block, const uint16_t *colors) {
    const int left = block % _blocksWide * 4;
    const int top = block / _blocksWide * 4;
    const auto part = [](int v) { return uint8_t(v << 3 | v >> 2); };
    for (int y = 0; y < 4 && top + y < _picture.h; ++y) {
        for (int x = 0; x < 4 && left + x < _picture.w; ++x) {
            const uint16_t color = colors[y * 4 + x];
            uint8_t *out = _picture.row(top + y) + (left + x) * 4;
            out[0] = part((color >> 10) & 31);
            out[1] = part((color >> 5) & 31);
            out[2] = part(color & 31);
        }
    }
}

bool Decoder::decode(const uint8_t *data, uint32_t size) {
    if (size == 0)
        return true;
    if (size < 4)
        return false;
    // A byte of flags, then the frame's length again.
    const uint8_t *p = data + 4;
    const uint8_t *end = data + size;
    const int blocks = _blocksWide * _blocksHigh;
    int at = 0;
    while (at < blocks && p < end) {
        const uint8_t op = *p;
        int count = (op & 31) + 1;
        uint16_t colors[16];
        bool shades = (op & 0xe0) == 0xc0;
        if (!(op & 0x80)) {
            // No code: a block's first colour, and the second's top bit says which kind it is.
            count = 1;
            if (end - p < 3)
                return false;
            if (p[2] & 0x80) {
                shades = true;
            } else {
                if (end - p < 32)
                    return false;
                for (int i = 0; i < 16; ++i)
                    colors[i] = readBE16(p + i * 2);
                put(at++, colors);
                p += 32;
                continue;
            }
        } else {
            ++p;
        }
        if (count > blocks - at)
            return false;
        if (shades) {
            if (end - p < 4 + count * 4)
                return false;
            const uint16_t a = readBE16(p);
            const uint16_t b = readBE16(p + 2);
            const uint16_t between[4] = {b, mix(a, b, 11), mix(a, b, 21), a};
            p += 4;
            for (int i = 0; i < count; ++i, p += 4) {
                const uint32_t flags = readBE32(p);
                for (int n = 0; n < 16; ++n)
                    colors[n] = between[(flags >> (30 - 2 * n)) & 3];
                put(at++, colors);
            }
        } else if ((op & 0xe0) == 0xa0) {
            if (end - p < 2)
                return false;
            std::fill_n(colors, 16, readBE16(p));
            p += 2;
            for (int i = 0; i < count; ++i)
                put(at++, colors);
        } else if ((op & 0xe0) == 0x80) {
            at += count;
        } else {
            return false;
        }
    }
    return true;
}

} // namespace reluva::rpza
