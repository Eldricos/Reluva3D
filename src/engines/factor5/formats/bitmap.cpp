// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/bitmap.h"

#include "common/bytes.h"
#include "engines/factor5/formats/read.h"

#include <algorithm>
#include <vector>

namespace reluva::factor5 {

namespace {

constexpr uint64_t kMaxPixels = 4096 * 4096;

// Runs over the whole picture, not a line at a time: a run's length less
// one in the upper 7 bits, and in the lowest whether one pixel is repeated.
bool unpack(std::span<const uint8_t> data, size_t pixelSize, std::vector<uint8_t> &out, size_t size) {
    size_t at = 0;
    while (out.size() < size) {
        if (at >= data.size())
            return false;
        const size_t count = size_t(data[at] >> 1) + 1;
        const bool repeat = data[at++] & 1;
        const size_t stored = (repeat ? 1 : count) * pixelSize;
        if (!inside(data, at, stored) || out.size() + count * pixelSize > size)
            return false;
        for (size_t i = 0; i < count; ++i) {
            const auto from = data.begin() + std::ptrdiff_t(at + (repeat ? 0 : i * pixelSize));
            out.insert(out.end(), from, from + std::ptrdiff_t(pixelSize));
        }
        at += stored;
    }
    return at == data.size();
}

} // namespace

Error parseBitmap(std::span<const uint8_t> data, image::Image &out) {
    out = {};
    if (data.size() < kBitmapPixels || readLE32(data.data()) != tagLE('B', 'M', ' ', ' '))
        return Error::fail("Not a .BM picture");
    const uint32_t depth = readLE32(&data[kBitmapDepth]);
    const uint32_t w = readLE32(&data[kBitmapWidth]);
    const uint32_t h = readLE32(&data[kBitmapWidth + 4]);
    const uint32_t size = readLE32(&data[kBitmapWidth + 8]);
    const uint64_t pixels = uint64_t(w) * h;
    if ((depth != 8 && depth != 32) || pixels == 0 || pixels > kMaxPixels ||
        !inside(data, kBitmapPixels, uint64_t(size) + kBitmapPalette))
        return Error::fail("The .BM picture is damaged");
    std::vector<uint8_t> stored;
    if (!unpack(data.subspan(kBitmapPixels, size), depth / 8, stored, size_t(pixels) * depth / 8))
        return Error::fail("The .BM picture's pixels are damaged");
    out.w = int(w);
    out.h = int(h);
    if (depth == 32) {
        out.rgba = std::move(stored);
        for (size_t i = 0; i < out.rgba.size(); i += 4)
            std::swap(out.rgba[i], out.rgba[i + 2]); // stored blue first
        return Error::success();
    }
    const auto palette = data.subspan(kBitmapPixels + size, kBitmapPalette);
    out.rgba.reserve(stored.size() * 4);
    for (const uint8_t index : stored) {
        const auto color = palette.begin() + index * 4;
        out.rgba.insert(out.rgba.end(), color, color + 4);
    }
    return Error::success();
}

} // namespace reluva::factor5
