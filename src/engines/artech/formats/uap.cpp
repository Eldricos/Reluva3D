// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/artech/formats/uap.h"

#include "common/bytes.h"

#include <algorithm>
#include <array>

namespace reluva::artech {

namespace {

constexpr size_t kPaletteEntrySize = 8;

// The game draws a colour as itself plus the screen times (255 - alpha)
// / 255 (0x440e09), so the file's colours are already times alpha: none of
// the archives' passes its alpha. Out comes the colour without it.
uint8_t unpremultiply(uint8_t channel, uint32_t alpha) {
    if (alpha == 0)
        return 0;
    return uint8_t(std::min<uint32_t>(255, (channel * 255u + alpha / 2) / alpha));
}

} // namespace

Error decodeUap(const std::vector<uint8_t> &data, Sprite &out) {
    out = {};
    if (data.size() < 16)
        return Error::fail("UAP sprite: cut short");
    const int w = readLE16(data.data());
    const int h = readLE16(data.data() + 2);
    const uint32_t kind = readLE32(data.data() + 8);
    std::vector<std::array<uint8_t, 4>> palette;
    size_t pos = 0;
    if (kind == 4 || kind == 6) {
        // Index 0 is the clear one, not stored: the count includes it.
        const size_t count = readLE16(data.data() + 12);
        pos = 24;
        palette.push_back({0, 0, 0, 0});
        for (size_t i = 1; i < count; ++i, pos += kPaletteEntrySize) {
            if (pos + kPaletteEntrySize > data.size())
                return Error::fail("UAP sprite: its palette is cut short");
            const uint32_t alpha = readLE32(data.data() + pos + 4);
            if (alpha > 255)
                return Error::fail("UAP sprite: a colour's alpha is past 255");
            palette.push_back({unpremultiply(data[pos + 2], alpha), unpremultiply(data[pos + 1], alpha),
                               unpremultiply(data[pos], alpha), uint8_t(alpha)});
        }
    } else if (kind == 5) {
        const uint32_t count = readLE32(data.data() + 12);
        pos = 16;
        if (count > (data.size() - pos) / kPaletteEntrySize)
            return Error::fail("UAP sprite: its palette is cut short");
        for (uint32_t i = 0; i < count; ++i, pos += kPaletteEntrySize)
            palette.push_back({data[pos + 2], data[pos + 1], data[pos], 255});
    } else {
        return Error::fail("UAP sprite of kind " + std::to_string(kind) + ", not 4, 5 or 6");
    }
    // B, G, R order in the palette, as the game's drawing has it (0x440e09);
    // rows are padded to 4 bytes, as BMPs' are.
    const size_t stride = (size_t(w) + 3) & ~size_t(3);
    if (pos > data.size() || (data.size() - pos) / (stride ? stride : 1) < size_t(h))
        return Error::fail("UAP sprite: its pixels are cut short");
    out.x = readLE16(data.data() + 4);
    out.y = readLE16(data.data() + 6);
    out.kind = kind;
    out.image = {w, h, std::vector<uint8_t>(size_t(w) * h * 4)};
    for (int y = 0; y < h; ++y) {
        const uint8_t *row = data.data() + pos + size_t(y) * stride;
        for (int x = 0; x < w; ++x) {
            if (row[x] >= palette.size()) {
                out = {};
                return Error::fail("UAP sprite: a pixel names colour " + std::to_string(row[x]) + " of " +
                                   std::to_string(palette.size()));
            }
            const auto &colour = palette[row[x]];
            std::copy(colour.begin(), colour.end(), out.image.pixel(x, y));
        }
    }
    return Error::success();
}

} // namespace reluva::artech
