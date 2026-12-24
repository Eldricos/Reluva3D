// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/dib.h"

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
    const uint32_t header = c.read32(at);
    const int32_t height = int32_t(c.read32(at + 8));
    if (header < 40 || height == std::numeric_limits<int32_t>::min())
        return std::nullopt;
    Dib d;
    d.width = int32_t(c.read32(at + 4));
    d.height = std::abs(height);
    d.topDown = height < 0;
    d.bits = c.read16(at + 14);
    d.compression = c.read32(at + 16);
    d.sizeImage = c.read32(at + 20);
    if (d.width < 0)
        return std::nullopt;
    if (d.bits > 0 && d.bits <= 8) {
        const uint32_t most = 1u << d.bits;
        const uint32_t used = c.read32(at + 32);
        d.colors = used && used < most ? used : most;
        for (uint32_t i = 0; i < d.colors && c.valid(at + header + 4 * i, 4); ++i)
            d.palette[i] = c.read32(at + header + 4 * i) & 0xffffff;
    } else if (d.compression == kBitFields && c.valid(at + 40, 12)) {
        for (uint32_t i = 0; i < 3; ++i)
            d.masks[i] = c.read32(at + 40 + 4 * i);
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

bool Dib::writable() const {
    constexpr int kLargest = 8192; // pixels a side, as FrameDecoder's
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

bool Dib::writePixels(Cpu &c, uint32_t at, const Surface &picture, const Rect &from, const Rect &to) const {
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
            return indexOf(rgb);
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
