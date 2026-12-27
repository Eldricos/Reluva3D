// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/formats/ffn.h"

#include <algorithm>
#include <cstring>

namespace reluva::nfs {

namespace {

uint16_t le16(const uint8_t *p) {
    return static_cast<uint16_t>(p[0] | p[1] << 8);
}
uint32_t le32(const uint8_t *p) {
    return p[0] | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
           static_cast<uint32_t>(p[3]) << 24;
}

constexpr size_t kHeaderSize = 32;
constexpr size_t kGlyphSize = 11;
constexpr uint8_t kAtlas4Bit = 0x7a;

} // namespace

Error parseFont(const std::vector<uint8_t> &data, Font &out) {
    out = {};
    auto bad = [](const std::string &why) { return Error::fail("Not a valid .ffn font: " + why); };
    if (data.size() < kHeaderSize || std::memcmp(data.data(), "FNTF", 4) != 0)
        return bad("no FNTF header");
    const unsigned count = le16(&data[10]);
    out.flags = le16(&data[12]);
    out.penX = static_cast<int8_t>(data[16]);
    out.penY = static_cast<int8_t>(data[17]);
    out.lineHeight = data[18];
    out.lineGap = static_cast<int8_t>(data[19]);
    const uint32_t atlas = le32(&data[28]);
    if (kHeaderSize + count * kGlyphSize > atlas || static_cast<uint64_t>(atlas) + 16 > data.size())
        return bad("its glyph table runs past its atlas");

    // The atlas: a picture block as in .fsh files, of 4-bit pixels.
    if (data[atlas] != kAtlas4Bit)
        return bad("its atlas has unknown type " + std::to_string(data[atlas]));
    out.atlasWidth = le16(&data[atlas + 4]);
    out.atlasHeight = le16(&data[atlas + 6]);
    const size_t pixels = static_cast<size_t>(out.atlasWidth) * out.atlasHeight;
    if (atlas + 16 + (pixels + 1) / 2 > data.size())
        return bad("its atlas runs past the end");
    out.coverage.resize(pixels);
    for (size_t i = 0; i < pixels; ++i) {
        const uint8_t b = data[atlas + 16 + i / 2];
        out.coverage[i] = static_cast<uint8_t>((i % 2 == 0 ? b >> 4 : b & 0x0f) * 17); // high nibble first
    }

    // Each glyph: code (u16), width, height, x (u16), y (u16), advance,
    // x offset, y offset (signed).
    for (unsigned i = 0; i < count; ++i) {
        const uint8_t *g = &data[kHeaderSize + i * kGlyphSize];
        const unsigned code = le16(g);
        Font::Glyph glyph;
        glyph.width = g[2];
        glyph.height = g[3];
        glyph.x = le16(g + 4);
        glyph.y = le16(g + 6);
        glyph.advance = g[8];
        glyph.offsetX = static_cast<int8_t>(g[9]);
        glyph.offsetY = static_cast<int8_t>(g[10]);
        if (code > 255 || glyph.width == 0)
            continue;
        if (glyph.x + glyph.width > out.atlasWidth || glyph.y + glyph.height > out.atlasHeight)
            return bad("glyph " + std::to_string(code) + " lies outside its atlas");
        out.glyphs[code] = glyph;
    }
    return Error::success();
}

Error writeFontGlyphs(const std::vector<uint8_t> &data, const std::map<uint8_t, FontGlyphPicture> &glyphs,
                      std::vector<uint8_t> &out) {
    Font font;
    if (Error e = parseFont(data, font))
        return e;
    const unsigned count = le16(&data[10]);
    const uint32_t atlas = le32(&data[28]);
    // The records each code has, and those added for the codes it lacks.
    std::map<uint8_t, size_t> record;
    for (unsigned i = 0; i < count; ++i) {
        const uint8_t *g = &data[kHeaderSize + i * kGlyphSize];
        if (const unsigned code = le16(g); code <= 255 && g[2] > 0)
            record.emplace(uint8_t(code), i);
    }
    unsigned total = count;
    for (const auto &[code, picture] : glyphs)
        if (!record.contains(code))
            record.emplace(code, total++);
    if (total > 255)
        return Error::fail("the font would have " + std::to_string(total) + " glyphs, past the 255 of a font of bytes");

    // Shelves of the new pictures below the atlas, a row apart, each from
    // a column of 8 as the front end's fonts have theirs.
    constexpr int kColumn = 8;
    int width = font.atlasWidth;
    for (const auto &[code, picture] : glyphs)
        width = std::max(width, (picture.width + kColumn - 1) / kColumn * kColumn);
    struct Placed {
        int x = 0;
        int y = 0;
    };
    std::map<uint8_t, Placed> at;
    int x = 0;
    int y = font.atlasHeight + (glyphs.empty() ? 0 : 1);
    int shelf = 0;
    for (const auto &[code, picture] : glyphs) {
        if (picture.width <= 0)
            continue;
        if (x + picture.width > width) {
            y += shelf + 1;
            x = 0;
            shelf = 0;
        }
        at[code] = {x, y};
        x += (picture.width + kColumn) / kColumn * kColumn;
        shelf = std::max(shelf, picture.height);
    }
    const int height = y + shelf;
    if (width > 0xffff || height > 0xffff)
        return Error::fail("its atlas would be " + std::to_string(width) + " by " + std::to_string(height));
    std::vector<uint8_t> coverage(size_t(width) * size_t(height), 0);
    for (int row = 0; row < font.atlasHeight; ++row)
        std::copy_n(font.coverage.begin() + std::ptrdiff_t(size_t(row) * size_t(font.atlasWidth)), font.atlasWidth,
                    coverage.begin() + std::ptrdiff_t(size_t(row) * size_t(width)));
    for (const auto &[code, place] : at) {
        const FontGlyphPicture &picture = glyphs.at(code);
        for (int row = 0; row < picture.height; ++row)
            for (int col = 0; col < picture.width; ++col)
                coverage[size_t(place.y + row) * size_t(width) + size_t(place.x + col)] =
                    picture.coverage[size_t(row) * size_t(picture.width) + size_t(col)];
    }

    // The glyph records where the font has them: past them, the room some
    // fonts keep before their atlas.
    const size_t records = std::max<size_t>(kHeaderSize + total * kGlyphSize, atlas);
    const size_t atlasAt = (records + 3) & ~size_t(3);
    out.assign(data.begin(), data.begin() + std::ptrdiff_t(std::min<size_t>(atlas, atlasAt)));
    out.resize(atlasAt + 16 + (coverage.size() + 1) / 2, 0);
    const auto put16 = [&out](size_t to, unsigned v) {
        out[to] = uint8_t(v);
        out[to + 1] = uint8_t(v >> 8);
    };
    const auto put32 = [&out](size_t to, size_t v) {
        for (int i = 0; i < 4; ++i)
            out[to + size_t(i)] = uint8_t(v >> (8 * i));
    };
    for (const auto &[code, picture] : glyphs) {
        const size_t to = kHeaderSize + record.at(code) * kGlyphSize;
        const Placed place = at.contains(code) ? at.at(code) : Placed{};
        put16(to, code);
        out[to + 2] = uint8_t(std::max(0, picture.width));
        out[to + 3] = uint8_t(picture.width > 0 ? picture.height : 0);
        put16(to + 4, unsigned(place.x));
        put16(to + 6, unsigned(place.y));
        out[to + 8] = uint8_t(picture.advance);
        out[to + 9] = uint8_t(int8_t(picture.offsetX));
        out[to + 10] = uint8_t(int8_t(picture.offsetY));
    }
    put16(10, total);
    put32(4, kHeaderSize + total * kGlyphSize + 16 + (coverage.size() + 1) / 2);
    put32(28, atlasAt);
    out[atlasAt] = kAtlas4Bit;
    put16(atlasAt + 4, unsigned(width));
    put16(atlasAt + 6, unsigned(height));
    for (size_t i = 0; i < coverage.size(); ++i) {
        // 0-255 back to 4 bits, rounded, high nibble first
        const auto nibble = uint8_t((coverage[i] + 8) / 17);
        out[atlasAt + 16 + i / 2] |= uint8_t(i % 2 == 0 ? nibble << 4 : nibble);
    }
    return Error::success();
}

int Font::measure(std::string_view text) const {
    int w = 0;
    for (char c : text)
        w += glyphs[static_cast<uint8_t>(c)].advance;
    return w;
}

int Font::draw(Surface &surface, int x, int y, std::string_view text, Color color) const {
    x += penX;
    y += penY;
    for (char c : text) {
        const Glyph &g = glyphs[static_cast<uint8_t>(c)];
        for (int gy = 0; gy < g.height; ++gy) {
            const int sy = y + g.offsetY + gy;
            if (sy < 0 || sy >= surface.h)
                continue;
            uint8_t *row = surface.row(sy);
            const uint8_t *src = &coverage[static_cast<size_t>(g.y + gy) * atlasWidth + g.x];
            for (int gx = 0; gx < g.width; ++gx) {
                const int sx = x + g.offsetX + gx;
                const unsigned a = src[gx];
                if (sx < 0 || sx >= surface.w || a == 0)
                    continue;
                uint8_t *p = row + sx * 4;
                p[0] = static_cast<uint8_t>((color.r * a + p[0] * (255 - a)) / 255);
                p[1] = static_cast<uint8_t>((color.g * a + p[1] * (255 - a)) / 255);
                p[2] = static_cast<uint8_t>((color.b * a + p[2] * (255 - a)) / 255);
            }
        }
        x += g.advance;
    }
    return x - penX;
}

} // namespace reluva::nfs
