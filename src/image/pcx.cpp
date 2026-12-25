// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "image/pcx.h"

#include "common/bytes.h"
#include "graphics/palette.h"

#include <algorithm>
#include <array>

namespace reluva::image {

namespace {

constexpr size_t kHeaderSize = 128;
constexpr size_t kPaletteSize = 768;
constexpr int kMaxSide = 16384;
constexpr int kNoPaletteVersion = 3;

/** The palette of a picture of 16 colours or fewer: R, G, B for each. */
std::array<uint8_t, 48> smallPalette(const uint8_t *header) {
    const int bits = header[3];
    const int planes = header[65];
    std::array<uint8_t, 48> colors = kEgaColors;
    if (bits == 2) {
        // CGA's: the background, then one of two sets of three, plain or bright.
        const int first = (header[19] & 0x40 ? 3 : 2) + (header[19] & 0x20 ? 8 : 0);
        const std::array<int, 4> entries{header[16] >> 4, first, first + 2, first + 4};
        for (size_t i = 0; i < entries.size(); ++i)
            std::copy_n(&kEgaColors[size_t(entries[i]) * 3], 3, &colors[i * 3]);
    } else if (planes == 1) {
        std::fill_n(&colors[3], 3, uint8_t(255)); // black and white, whatever its palette holds
    } else if (header[1] != kNoPaletteVersion) {
        std::copy_n(header + 16, colors.size(), colors.begin());
    }
    return colors;
}

} // namespace

bool isPcx(const uint8_t *data, size_t size) {
    if (size <= kHeaderSize || data[0] != 10 || data[1] > 5 || data[2] > 1)
        return false;
    const int bits = data[3];
    const int planes = data[65];
    return (bits == 8 && (planes == 1 || planes == 3)) || (bits == 1 && planes >= 1 && planes <= 4) ||
           (bits == 2 && planes == 1);
}

Error decodePcx(const uint8_t *data, size_t size, Image &out, std::vector<uint8_t> *indices) {
    out = {};
    if (indices)
        indices->clear();
    if (!isPcx(data, size))
        return Error::fail("not a PCX picture of a kind Reluva reads");
    const int w = readLE16(data + 8) - readLE16(data + 4) + 1;
    const int h = readLE16(data + 10) - readLE16(data + 6) + 1;
    const size_t bits = data[3];
    const size_t planes = data[65];
    const size_t pitch = readLE16(data + 66);
    if (w <= 0 || h <= 0 || w > kMaxSide || h > kMaxSide || pitch * 8 < size_t(w) * bits)
        return Error::fail("a PCX picture of an unusable size");
    size_t end = size;
    const std::array<uint8_t, 48> small = smallPalette(data);
    const uint8_t *palette = bits < 8 ? small.data() : nullptr;
    // For 256 colours it is the file's last 769 bytes, a 12 first.
    if (bits == 8 && planes == 1) {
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
    const unsigned mask = (1U << bits) - 1;
    for (int y = 0; y < h; ++y) {
        const uint8_t *row = bytes.data() + size_t(y) * pitch * planes;
        for (int x = 0; x < w; ++x) {
            uint8_t *p = out.pixel(x, y);
            p[3] = 255;
            if (!palette) {
                for (size_t c = 0; c < 3; ++c)
                    p[c] = row[c * pitch + size_t(x)];
                continue;
            }
            // The leftmost pixel is in its byte's highest bits, the first plane an index's lowest bit.
            const size_t bit = size_t(x) * bits;
            const size_t shift = 8 - bits - bit % 8;
            unsigned index = 0;
            for (size_t plane = 0; plane < planes; ++plane)
                index |= ((unsigned(row[plane * pitch + bit / 8]) >> shift) & mask) << plane;
            std::copy_n(palette + size_t(index) * 3, 3, p);
            if (indices)
                indices->push_back(uint8_t(index));
        }
    }
    return Error::success();
}

} // namespace reluva::image
