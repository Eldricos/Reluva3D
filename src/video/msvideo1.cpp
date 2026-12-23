// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/msvideo1.h"

#include <algorithm>

namespace reluva::msvideo1 {

Decoder::Decoder(int width, int height, int bits)
    : _width(std::max(0, width)), _height(std::max(0, height)), _bits(bits) {
    _picture.create(_width, _height, PixelFormat::kRGBA32);
    for (size_t i = 3; i < _picture.pixels.size(); i += 4)
        _picture.pixels[i] = 255;
}

uint32_t Decoder::color(uint32_t value) const {
    if (_bits == 8)
        return _palette[value & 0xff];
    // RGB555, each 5 bits widened to 8 by repeating its top bits.
    const uint32_t r = (value >> 10) & 0x1f;
    const uint32_t g = (value >> 5) & 0x1f;
    const uint32_t b = value & 0x1f;
    return (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

void Decoder::put(int x, int y, uint32_t rgb) {
    if (x >= _width || y < 0 || y >= _height)
        return;
    uint8_t *p = _picture.row(y) + size_t(x) * 4;
    p[0] = uint8_t(rgb >> 16);
    p[1] = uint8_t(rgb >> 8);
    p[2] = uint8_t(rgb);
}

bool Decoder::decode(const uint8_t *data, uint32_t size) {
    if (size == 0)
        return true;
    const int across = (_width + 3) / 4;
    const int down = (_height + 3) / 4;
    const int blocks = across * down;
    const uint8_t *p = data;
    const uint8_t *end = data + size;
    const uint32_t colorBytes = _bits == 8 ? 1 : 2;
    auto readColor = [&]() -> uint32_t {
        const uint32_t v = colorBytes == 1 ? p[0] : uint32_t(p[0] | p[1] << 8);
        p += colorBytes;
        return v;
    };
    int skip = 0;
    for (int block = 0; block < blocks; ++block) {
        if (skip > 0) {
            --skip;
            continue;
        }
        if (end - p < 2)
            return false;
        const uint8_t a = p[0];
        const uint8_t b = p[1];
        p += 2;
        // Blocks go left to right along a row of blocks, the rows from the
        // bottom up; (x, bottom) is the block's lower left pixel.
        const int x = (block % across) * 4;
        const int bottom = _height - 1 - (block / across) * 4;
        if ((b & 0xfc) == 0x84) {
            skip = ((b - 0x84) << 8 | a) - 1; // this block, and as many after it
            continue;
        }
        // A pixel's bit set picks the first colour of its pair, clear the
        // second: bit 0 is the bottom row's leftmost, row by row upwards.
        const uint32_t flags = uint32_t(b) << 8 | a;
        auto twoColors = [&](const uint32_t *pairs, bool quarters) {
            for (int row = 0; row < 4; ++row)
                for (int col = 0; col < 4; ++col) {
                    const int bit = row * 4 + col;
                    const int pair = quarters ? (row >= 2 ? 2 : 0) + (col >= 2 ? 1 : 0) : 0;
                    put(x + col, bottom - row, color(pairs[pair * 2 + ((flags >> bit & 1) ? 0 : 1)]));
                }
        };
        uint32_t colors[8];
        if (b < 0x80) {
            if (end - p < int(2 * colorBytes))
                return false;
            colors[0] = readColor();
            colors[1] = readColor();
            // A 16-bit stream marks a block of four pairs by the first
            // colour's top bit; an 8-bit one by the flags' range (below).
            const bool quarters = _bits == 16 && (colors[0] & 0x8000);
            if (quarters) {
                if (end - p < int(6 * colorBytes))
                    return false;
                for (int i = 2; i < 8; ++i)
                    colors[i] = readColor();
            }
            twoColors(colors, quarters);
        } else if (_bits == 8 && b >= 0x90) {
            if (end - p < 8)
                return false;
            for (uint32_t &c : colors)
                c = readColor();
            twoColors(colors, true);
        } else {
            const uint32_t fill = color(_bits == 8 ? a : flags);
            for (int row = 0; row < 4; ++row)
                for (int col = 0; col < 4; ++col)
                    put(x + col, bottom - row, fill);
        }
    }
    return true;
}

} // namespace reluva::msvideo1
