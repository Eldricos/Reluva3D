// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/formats/fonts.h"

#include "common/bytes.h"
#include "engines/xwing/formats/rows.h"

#include <algorithm>
#include <string>

namespace reluva::xwing {

namespace {

// The glyphs of an .FNT whose rows are `rowBytes` of ink and as many of
// mask; false if they don't fill the file.
bool readFnt(const std::vector<uint8_t> &data, size_t rowBytes, Font &out) {
    out = Font();
    size_t at = 0;
    for (size_t c = ' '; at < data.size(); ++c) {
        if (c > 255 || data.size() - at < 2)
            return false;
        Font::Glyph &g = out.glyphs[c];
        g.w = data[at];
        g.h = data[at + 1];
        at += 2;
        if (size_t(g.w) > rowBytes * 8 || data.size() - at < size_t(g.h) * rowBytes * 2)
            return false;
        for (int y = 0; y < g.h; ++y, at += rowBytes * 2) {
            // The leftmost pixel is the top bit.
            const uint32_t ink = rowBytes == 4 ? readLE32(&data[at]) : uint32_t(data[at]) << 24;
            for (int x = 0; x < g.w; ++x)
                g.coverage.push_back(ink << x & 0x80000000 ? 255 : 0);
        }
        out.height = std::max(out.height, g.h);
    }
    return out.height > 0;
}

} // namespace

Error parseAbp(const std::vector<uint8_t> &data, Font &out) {
    constexpr size_t kHeights = 4 + 256 * 4;
    constexpr size_t kWidths = kHeights + 256;
    constexpr size_t kGlyphs = kWidths + 256 + 7;
    constexpr int kFull = 31;
    out = Font();
    if (data.size() < kGlyphs || readLE32(data.data()) != data.size() - kGlyphs)
        return Error::fail("not an ABP font");
    Font font;
    for (size_t c = 0; c < 256; ++c) {
        Font::Glyph &g = font.glyphs[c];
        g.h = data[kHeights + c];
        g.w = data[kWidths + c];
        if (g.w == 0 || g.h == 0)
            continue;
        const size_t at = kGlyphs + size_t(readLE32(&data[4 + c * 4]));
        CodedRows rows;
        size_t used = 0;
        if (at > data.size() || !readCodedRows(data.data() + at, data.size() - at, g.w, g.h, rows, used))
            return Error::fail("character " + std::to_string(c) + " doesn't decode");
        for (uint8_t v : rows.values)
            g.coverage.push_back(uint8_t(std::min<int>(v, kFull) * 255 / kFull));
        font.height = std::max(font.height, g.h);
    }
    out = std::move(font);
    return Error::success();
}

Error parseFnt(const std::vector<uint8_t> &data, Font &out) {
    // Nothing in the file says how long its rows are, but only one length fits it.
    if (readFnt(data, 4, out) || readFnt(data, 1, out))
        return Error::success();
    out = Font();
    return Error::fail("not an FNT font");
}

} // namespace reluva::xwing
