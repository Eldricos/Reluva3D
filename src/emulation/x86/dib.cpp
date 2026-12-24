// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/dib.h"

#include "graphics/halftone.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <unordered_map>

namespace reluva::x86 {

namespace {

constexpr uint32_t kRgb = 0;
constexpr uint32_t kBitFields = 3;

bool inside(const Dib::Rect &r, int width, int height) {
    return r[0] >= 0 && r[1] >= 0 && r[2] >= 0 && r[3] >= 0 && r[0] <= width - r[2] && r[1] <= height - r[3];
}

} // namespace

std::optional<Dib> Dib::read(Cpu &c, uint32_t at) {
    if (!at || !c.valid(at, 40))
        return std::nullopt;
    return read(c.memory().data() + at, c.memory().size() - at);
}

std::optional<Dib> Dib::read(const uint8_t *data, size_t size) {
    const auto word = [data](size_t at) {
        return uint32_t(data[at]) | uint32_t(data[at + 1]) << 8 | uint32_t(data[at + 2]) << 16 |
               uint32_t(data[at + 3]) << 24;
    };
    if (size < 40)
        return std::nullopt;
    const uint32_t header = word(0);
    const int32_t height = int32_t(word(8));
    if (header < 40 || height == std::numeric_limits<int32_t>::min())
        return std::nullopt;
    Dib d;
    d.width = int32_t(word(4));
    d.height = std::abs(height);
    d.topDown = height < 0;
    d.bits = int(word(12) >> 16);
    d.compression = word(16);
    d.sizeImage = word(20);
    if (d.width < 0)
        return std::nullopt;
    if (d.bits > 0 && d.bits <= 8) {
        const uint32_t most = 1u << d.bits;
        const uint32_t used = word(32);
        d.colors = used && used < most ? used : most;
        for (size_t i = 0; i < d.colors && size_t(header) + 4 * i + 4 <= size; ++i)
            d.palette[i] = word(header + 4 * i) & 0xffffff;
    } else if (d.compression == kBitFields && size >= 52) {
        for (size_t i = 0; i < 3; ++i)
            d.masks[i] = word(40 + 4 * i);
    } else if (d.bits == 32) {
        d.masks = {0xff0000, 0xff00, 0xff};
    }
    return d;
}

Dib Dib::uncompressed(int width, int height, int bits) {
    Dib d;
    d.width = width;
    d.height = height;
    d.bits = bits;
    d.colors = bits <= 8 ? 1u << bits : 0;
    if (bits == 32)
        d.masks = {0xff0000, 0xff00, 0xff};
    d.sizeImage = d.imageSize();
    return d;
}

Dib Dib::decoded(int wanted) const {
    const int usual = bits > 0 && bits <= 8 ? 8 : 24;
    Dib out = uncompressed(width, height, wanted <= 0 ? usual : std::clamp((wanted + 7) / 8 * 8, 8, 32));
    if (out.bits != 8)
        return out;
    if (usual == 8) {
        out.palette = palette;
        return out;
    }
    out.palette = halftonePalette();
    for (uint32_t &each : out.palette) // a PALETTEENTRY's red is where an RGBQUAD's blue is
        each = (each & 0xff) << 16 | (each & 0xff00) | (each >> 16 & 0xff);
    return out;
}

bool Dib::writable() const {
    constexpr int kLargest = 4096; // pixels a side, as frame_decoder.h's
    if (width <= 0 || height <= 0 || width > kLargest || height > kLargest)
        return false;
    if (compression == kBitFields)
        return bits == 16 || bits == 32;
    return compression == kRgb && (bits == 8 || bits == 16 || bits == 24 || bits == 32);
}

void Dib::write(Cpu &c, uint32_t at) const {
    const std::array<uint32_t, 10> fields{40,
                                          uint32_t(width),
                                          uint32_t(topDown ? -height : height),
                                          uint32_t(bits) << 16 | 1, // and one plane
                                          compression,
                                          sizeImage,
                                          0,
                                          0,
                                          colors,
                                          0};
    for (uint32_t i = 0; i < fields.size(); ++i)
        c.write32(at + 4 * i, fields[i]);
    for (uint32_t i = 0; i < colors; ++i)
        c.write32(at + 40 + 4 * i, palette[i]);
    if (compression == kBitFields)
        for (uint32_t i = 0; i < 3; ++i)
            c.write32(at + 40 + 4 * i, masks[i]);
}

video::FrameFormat Dib::frameFormat(uint32_t handler) const {
    video::FrameFormat f;
    f.handler = handler;
    f.compression = compression;
    f.width = width;
    f.height = height;
    f.topDown = topDown;
    f.bits = bits;
    f.palette = palette;
    f.masks = masks;
    return f;
}

bool Dib::writePixels(Cpu &c, uint32_t at, const Surface &picture, const Rect &from, const Rect &to,
                      bool numbers) const {
    if (!writable() || !at || !c.valid(at, imageSize()) || !inside(from, picture.w, picture.h) ||
        !inside(to, width, height))
        return false;
    if (!from[2] || !from[3])
        return true;
    std::unordered_map<uint32_t, uint32_t> indices; // of the colours looked up
    const auto indexOf = [&](uint32_t rgb) {
        if (const auto known = indices.find(rgb); known != indices.end())
            return known->second;
        uint32_t best = 0;
        int least = std::numeric_limits<int>::max();
        for (uint32_t i = 0; i < colors && least; ++i) {
            int distance = 0;
            for (int shift = 0; shift < 24; shift += 8) {
                const int d = int(rgb >> shift & 0xff) - int(palette[i] >> shift & 0xff);
                distance += d * d;
            }
            if (distance < least) {
                least = distance;
                best = i;
            }
        }
        indices.emplace(rgb, best);
        return best;
    };
    const auto valueOf = [&](const uint8_t *p) {
        const uint32_t rgb = uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2];
        if (bits == 24)
            return rgb;
        if (bits == 8)
            return numbers ? p[2] : indexOf(rgb);
        uint32_t value = 0;
        for (size_t i = 0; i < 3; ++i) {
            const uint32_t low = masks[i] & (~masks[i] + 1);
            if (low)
                value |= uint32_t(uint64_t(p[i]) * (uint64_t(masks[i] / low) + 1) >> 8) * low;
        }
        return value;
    };
    const uint32_t bytes = uint32_t(bits / 8);
    for (int y = 0; y < to[3]; ++y) {
        const uint8_t *source = picture.row(from[1] + int(int64_t(y) * from[3] / to[3]));
        const int row = topDown ? to[1] + y : height - 1 - to[1] - y;
        uint8_t *out = c.memory().data() + at + size_t(row) * stride() + size_t(to[0]) * bytes;
        for (int x = 0; x < to[2]; ++x) {
            const uint32_t value = valueOf(source + 4 * (from[0] + int64_t(x) * from[2] / to[2]));
            for (uint32_t b = 0; b < bytes; ++b)
                *out++ = uint8_t(value >> (8 * b));
        }
    }
    return true;
}

} // namespace reluva::x86
