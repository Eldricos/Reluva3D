// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "image/pcx.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::image {

namespace {

constexpr size_t kHeaderSize = 128;
constexpr size_t kPaletteSize = 768;
constexpr int kMaxSide = 16384;

} // namespace

bool isPcx(const uint8_t *data, size_t size) {
    return size > kHeaderSize && data[0] == 10 && data[1] <= 5 && data[2] <= 1 && data[3] == 8 &&
           (data[65] == 1 || data[65] == 3);
}

Error decodePcx(const uint8_t *data, size_t size, Image &out, std::vector<uint8_t> *indices) {
    out = {};
    if (indices)
        indices->clear();
    if (!isPcx(data, size))
        return Error::fail("not a PCX picture of 256 or more colours");
    const int w = readLE16(data + 8) - readLE16(data + 4) + 1;
    const int h = readLE16(data + 10) - readLE16(data + 6) + 1;
    const size_t planes = data[65];
    const size_t pitch = readLE16(data + 66);
    if (w <= 0 || h <= 0 || w > kMaxSide || h > kMaxSide || pitch < size_t(w))
        return Error::fail("a PCX picture of an unusable size");
    // Its palette is the file's last 769 bytes, a 12 first.
    size_t end = size;
    const uint8_t *palette = nullptr;
    if (planes == 1) {
        if (size < kHeaderSize + 1 + kPaletteSize || data[size - kPaletteSize - 1] != 12)
            return Error::fail("a PCX picture without its palette");
        palette = data + size - kPaletteSize;
        end = size - kPaletteSize - 1;
    }
    const size_t total = pitch * planes * size_t(h);
    if (total / 63 > size) // 63 is the longest run, of 2 bytes
        return Error::fail("a PCX picture cut short");
    std::vector<uint8_t> bytes;
    bytes.reserve(total);
    size_t at = kHeaderSize;
    while (bytes.size() < total && at < end) {
        uint8_t value = data[at++];
        size_t count = 1;
        if (data[2] && value >= 0xc0) {
            if (at >= end)
                break;
            count = value & 0x3f;
            value = data[at++];
        }
        bytes.insert(bytes.end(), std::min(count, total - bytes.size()), value);
    }
    if (bytes.size() < total)
        return Error::fail("a PCX picture cut short");
    out.w = w;
    out.h = h;
    out.rgba.resize(size_t(w) * size_t(h) * 4);
    if (indices && palette)
        indices->reserve(size_t(w) * size_t(h));
    for (int y = 0; y < h; ++y) {
        const uint8_t *row = bytes.data() + size_t(y) * pitch * planes;
        for (int x = 0; x < w; ++x) {
            uint8_t *p = out.pixel(x, y);
            for (size_t c = 0; c < 3; ++c)
                p[c] = palette ? palette[size_t(row[x]) * 3 + c] : row[c * pitch + size_t(x)];
            p[3] = 255;
            if (indices && palette)
                indices->push_back(row[x]);
        }
    }
    return Error::success();
}

} // namespace reluva::image
