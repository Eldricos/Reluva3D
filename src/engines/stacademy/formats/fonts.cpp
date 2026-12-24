// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/formats/fonts.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::stacademy {

namespace {

constexpr int kMaxSide = 512; // far beyond any font's

} // namespace

Error readAaf(const uint8_t *data, size_t size, Font &out) {
    out = {};
    constexpr size_t kTable = 12;
    constexpr size_t kGlyphs = 0x80c;
    constexpr int kFull = 7; // the levels are 0 to 7, but for a few of 8 in FONT0
    if (size < kGlyphs || readBE32(data) != tagBE('A', 'A', 'F', 'F'))
        return Error::fail("not a font");
    out.height = readBE16(data + 4);
    out.gap = readBE16(data + 6);
    out.spaceWidth = readBE16(data + 8);
    out.lineGap = readBE16(data + 10);
    out.glyphs.resize(256);
    for (size_t i = 0; i < 256; ++i) {
        const uint8_t *entry = data + kTable + i * 8;
        Glyph &g = out.glyphs[i];
        g.w = readBE16(entry);
        g.h = readBE16(entry + 2);
        const size_t at = kGlyphs + size_t(readBE32(entry + 4));
        const size_t pixels = size_t(g.w) * size_t(g.h);
        if (g.w > kMaxSide || g.h > kMaxSide || at > size || pixels > size - at)
            return Error::fail("a font cut short");
        g.coverage.resize(pixels);
        for (size_t p = 0; p < pixels; ++p)
            g.coverage[p] = uint8_t(std::min<int>(data[at + p], kFull) * 255 / kFull);
    }
    return Error::success();
}

Error readFon(const uint8_t *data, size_t size, Font &out) {
    out = {};
    constexpr size_t kTable = 20; // after the counts, two pointers the program fills in
    if (size < kTable)
        return Error::fail("not a font");
    const uint32_t count = readLE32(data);
    const uint32_t height = readLE32(data + 4);
    const uint32_t gap = readLE32(data + 8);
    if (!count || count > 256 || !height || height > uint32_t(kMaxSide) || gap > uint32_t(kMaxSide) ||
        size < kTable + count * 8)
        return Error::fail("not a font");
    out.height = int(height);
    out.gap = int(gap);
    const size_t glyphs = kTable + count * 8;
    out.glyphs.resize(count);
    for (size_t i = 0; i < count; ++i) {
        const uint32_t w = readLE32(data + kTable + i * 8);
        const size_t at = glyphs + size_t(readLE32(data + kTable + i * 8 + 4));
        const size_t pitch = (size_t(w) + 7) / 8;
        if (w > uint32_t(kMaxSide) || at > size || pitch * height > size - at)
            return Error::fail("a font cut short");
        Glyph &g = out.glyphs[i];
        g.w = int(w);
        g.h = int(height);
        g.coverage.resize(size_t(w) * height);
        for (size_t y = 0; y < height; ++y)
            for (size_t x = 0; x < w; ++x)
                g.coverage[y * w + x] = data[at + y * pitch + x / 8] >> (7 - x % 8) & 1 ? 255 : 0;
    }
    return Error::success();
}

} // namespace reluva::stacademy
