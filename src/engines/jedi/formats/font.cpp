// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/font.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace reluva::jedi {

namespace {

constexpr size_t kFontHeaderSize = 32;
constexpr size_t kMenuFontHeaderSize = 12;

} // namespace

int Font::width(std::string_view text) const {
    int width = 0;
    for (const char c : text)
        if (const Glyph *glyph = find(c))
            width += glyph->w + gap;
    return std::max(width - gap, 0);
}

Error parseFont(const std::vector<uint8_t> &data, Font &out) {
    out = {};
    if (data.size() < kFontHeaderSize || std::memcmp(data.data(), "FNT\x15", 4) != 0)
        return Error::fail("no FNT header");
    out.height = data[4];
    out.gap = data[5];
    out.blankWidth = data[6];
    out.lineGap = data[7];
    out.first = data[8];
    const int last = data[9];
    if (out.height == 0 || last < out.first)
        return Error::fail("no characters");
    size_t at = kFontHeaderSize;
    for (int c = out.first; c <= last; ++c) {
        const auto cutShort = [&] { return Error::fail("character " + std::to_string(c) + " runs past the end"); };
        if (at >= data.size())
            return cutShort();
        Font::Glyph glyph;
        glyph.w = data[at++];
        const size_t size = size_t(glyph.w) * size_t(out.height);
        if (size > data.size() - at)
            return cutShort();
        // By columns, each from the bottom up.
        glyph.pixels.resize(size);
        for (int x = 0; x < glyph.w; ++x)
            for (int y = 0; y < out.height; ++y)
                glyph.pixels[size_t(y) * size_t(glyph.w) + size_t(x)] =
                    data[at + size_t(x) * size_t(out.height) + size_t(out.height - 1 - y)];
        at += size;
        out.glyphs.push_back(std::move(glyph));
    }
    return Error::success();
}

Error parseMenuFont(const std::vector<uint8_t> &data, Font &out) {
    out = {};
    if (data.size() < kMenuFontHeaderSize)
        return Error::fail("too short");
    out.first = readLE16(data.data());
    const size_t count = readLE16(&data[2]);
    const size_t rowBits = readLE16(&data[4]);
    out.height = readLE16(&data[6]);
    out.baseline = readLE16(&data[8]);
    if (count == 0 || out.height == 0 || rowBits == 0 || rowBits % 8 != 0)
        return Error::fail("no characters");
    const size_t rowBytes = rowBits / 8;
    const size_t glyphBytes = rowBytes * size_t(out.height);
    if (data.size() < kMenuFontHeaderSize + count + count * glyphBytes)
        return Error::fail("its characters run past the end");
    const uint8_t *widths = &data[kMenuFontHeaderSize];
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *rows = widths + count + i * glyphBytes;
        Font::Glyph glyph;
        glyph.w = widths[i];
        if (size_t(glyph.w) > rowBits)
            return Error::fail("character " + std::to_string(size_t(out.first) + i) + " is wider than its rows");
        for (int y = 0; y < out.height; ++y)
            for (size_t x = 0; x < size_t(glyph.w); ++x)
                glyph.pixels.push_back(uint8_t(rows[size_t(y) * rowBytes + x / 8] >> (7 - x % 8) & 1));
        out.glyphs.push_back(std::move(glyph));
    }
    return Error::success();
}

} // namespace reluva::jedi
