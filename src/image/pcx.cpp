// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "image/pcx.h"

#include "common/bytes.h"

#include <cstddef>

namespace reluva::image {

namespace {

constexpr size_t kHeader = 128;
constexpr size_t kPaletteSize = 768;
constexpr uint8_t kPaletteMark = 12; // the byte before a 256-colour palette
constexpr uint8_t kRun = 0xc0;       // a run's length, in the low 6 bits
constexpr int kLargest = 16384;      // ours, against a damaged header

} // namespace

bool isPcx(const std::vector<uint8_t> &data) {
    // Its maker, version 3.0 on, run-length encoded, 8 bits a pixel a plane.
    return data.size() > kHeader && data[0] == 10 && data[1] == 5 && data[2] == 1 && data[3] == 8 &&
           (data[65] == 1 || data[65] == 3);
}

Error decodePcx(const std::vector<uint8_t> &data, Image &out, std::vector<uint8_t> *indices) {
    out = Image{};
    if (indices)
        indices->clear();
    if (!isPcx(data))
        return Error::fail("Not a PCX picture of a kind that's read");
    const int w = readLE16(&data[8]) - readLE16(&data[4]) + 1;
    const int h = readLE16(&data[10]) - readLE16(&data[6]) + 1;
    const size_t planes = data[65];
    const size_t planeBytes = readLE16(&data[66]);
    if (w <= 0 || h <= 0 || w > kLargest || h > kLargest || planeBytes < size_t(w))
        return Error::fail("A damaged PCX picture");
    size_t end = data.size();
    const uint8_t *palette = nullptr;
    if (planes == 1) {
        if (data.size() < kHeader + kPaletteSize + 1 || data[data.size() - kPaletteSize - 1] != kPaletteMark)
            return Error::fail("A PCX picture without its palette");
        end -= kPaletteSize + 1;
        palette = data.data() + end + 1;
    }
    // Each byte of the file makes at most 63 pixels' worth.
    const size_t rowBytes = planes * planeBytes;
    if (rowBytes * size_t(h) / 63 > end - kHeader)
        return Error::fail("A PCX picture cut short");
    out.w = w;
    out.h = h;
    out.rgba.assign(size_t(w) * size_t(h) * 4, 255);
    if (indices && palette)
        indices->reserve(size_t(w) * size_t(h));
    std::vector<uint8_t> row(rowBytes);
    size_t at = kHeader;
    for (int y = 0; y < h; ++y) {
        for (size_t x = 0; x < rowBytes;) {
            size_t count = 1;
            if (at < end && data[at] >= kRun)
                count = data[at++] & 0x3f;
            if (at >= end) {
                out = Image{};
                return Error::fail("A PCX picture cut short");
            }
            const uint8_t value = data[at++];
            for (; count > 0 && x < rowBytes; --count)
                row[x++] = value;
        }
        for (int x = 0; x < w; ++x)
            for (size_t c = 0; c < 3; ++c)
                out.pixel(x, y)[c] =
                    palette ? palette[size_t(row[size_t(x)]) * 3 + c] : row[c * planeBytes + size_t(x)];
        if (indices && palette)
            indices->insert(indices->end(), row.begin(), row.begin() + w);
    }
    return Error::success();
}

} // namespace reluva::image
