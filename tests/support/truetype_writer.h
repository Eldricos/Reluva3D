// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Builds small TrueType fonts for tests: glyphs of straight-sided
// contours, a character map, Windows' metrics and name, and a VDMX table
// if asked for. No hinting programs: their tests make their own fonts.

#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** A character's glyph: contours of points on the curve, in font units, y up. */
struct FontGlyph {
    uint32_t codepoint = 0;
    std::vector<std::vector<std::pair<int, int>>> contours;
    int advance = 0;
};

/** VDMX's record for one size: its top and bottom, y up. */
struct FontVdmx {
    int ppem = 0;
    int yMax = 0;
    int yMin = 0;
};

/** The font: 'hhea''s ascent and descent, OS/2's Windows ones and weight. */
struct FontSpec {
    std::string family = "Test";
    int unitsPerEm = 1024;
    int ascent = 800;
    int descent = -200; // below the baseline: negative
    int lineGap = 0;
    int winAscent = 800;
    int winDescent = 200; // below the baseline: positive
    int weight = 400;
    int averageWidth = 400;
    std::vector<FontGlyph> glyphs;
    std::vector<FontVdmx> vdmx; // none: no VDMX table
};

namespace detail {
inline void put16(std::vector<uint8_t> &v, int x) {
    v.push_back(uint8_t((x >> 8) & 255));
    v.push_back(uint8_t(x & 255));
}
inline void put32(std::vector<uint8_t> &v, uint32_t x) {
    put16(v, int(x >> 16));
    put16(v, int(x & 0xffff));
}
inline void set16(std::vector<uint8_t> &v, size_t at, int x) {
    v[at] = uint8_t((x >> 8) & 255);
    v[at + 1] = uint8_t(x & 255);
}
} // namespace detail

/** The font file: glyph 0 empty, then the glyphs in the order given. */
inline std::vector<uint8_t> makeTrueTypeFont(const FontSpec &spec) {
    using detail::put16;
    using detail::put32;
    using detail::set16;
    std::vector<std::pair<std::string, std::vector<uint8_t>>> tables;
    const int glyphCount = int(spec.glyphs.size()) + 1;
    int widest = 0;
    for (const FontGlyph &g : spec.glyphs)
        widest = std::max(widest, g.advance);

    std::vector<uint8_t> head(54, 0);
    set16(head, 0, 1); // version 1.0
    set16(head, 12, 0x5f0f);
    set16(head, 14, 0x3cf5); // the magic number
    set16(head, 18, spec.unitsPerEm);
    tables.push_back({"head", head}); // short 'loca' offsets (index 0)

    std::vector<uint8_t> hhea(36, 0);
    set16(hhea, 0, 1);
    set16(hhea, 4, spec.ascent);
    set16(hhea, 6, spec.descent);
    set16(hhea, 8, spec.lineGap);
    set16(hhea, 10, widest);
    set16(hhea, 34, glyphCount);
    tables.push_back({"hhea", hhea});

    std::vector<uint8_t> maxp;
    put32(maxp, 0x00005000); // version 0.5: the glyph count alone
    put16(maxp, glyphCount);
    tables.push_back({"maxp", maxp});

    std::vector<uint8_t> hmtx;
    std::vector<uint8_t> glyf;
    std::vector<uint8_t> loca;
    put16(hmtx, 0);
    put16(hmtx, 0);
    put16(loca, 0);
    put16(loca, 0); // glyph 0: empty
    for (const FontGlyph &g : spec.glyphs) {
        int xMin = 1 << 30;
        int yMin = 1 << 30;
        int xMax = -(1 << 30);
        int yMax = -(1 << 30);
        size_t points = 0;
        for (const auto &contour : g.contours)
            for (const auto &[x, y] : contour) {
                xMin = std::min(xMin, x);
                yMin = std::min(yMin, y);
                xMax = std::max(xMax, x);
                yMax = std::max(yMax, y);
                ++points;
            }
        put16(hmtx, g.advance);
        put16(hmtx, points ? xMin : 0);
        if (points) {
            put16(glyf, int(g.contours.size()));
            put16(glyf, xMin);
            put16(glyf, yMin);
            put16(glyf, xMax);
            put16(glyf, yMax);
            int end = -1;
            for (const auto &contour : g.contours)
                put16(glyf, end += int(contour.size()));
            put16(glyf, 0); // no instructions
            for (size_t k = 0; k < points; ++k)
                glyf.push_back(1); // on the curve, x and y as 16-bit deltas
            int last = 0;
            for (const auto &contour : g.contours)
                for (const auto &p : contour)
                    put16(glyf, p.first - last), last = p.first;
            last = 0;
            for (const auto &contour : g.contours)
                for (const auto &p : contour)
                    put16(glyf, p.second - last), last = p.second;
            if (glyf.size() % 2)
                glyf.push_back(0);
        }
        put16(loca, int(glyf.size() / 2));
    }
    tables.push_back({"hmtx", hmtx});
    tables.push_back({"loca", loca});
    tables.push_back({"glyf", glyf});

    // cmap: Windows' Unicode map (3, 1), format 4, a segment a character.
    std::vector<std::pair<uint32_t, int>> chars;
    for (size_t i = 0; i < spec.glyphs.size(); ++i)
        chars.emplace_back(spec.glyphs[i].codepoint, int(i) + 1);
    std::sort(chars.begin(), chars.end());
    const int segments = int(chars.size()) + 1;
    std::vector<uint8_t> map;
    put16(map, 4);
    put16(map, 16 + 8 * segments);
    put16(map, 0);
    put16(map, 2 * segments);
    int power = 1;
    int log2 = 0;
    while (power * 2 <= segments)
        power *= 2, ++log2;
    put16(map, 2 * power);
    put16(map, log2);
    put16(map, 2 * segments - 2 * power);
    for (const auto &[cp, glyph] : chars)
        put16(map, int(cp));
    put16(map, 0xffff);
    put16(map, 0); // reserved
    for (const auto &[cp, glyph] : chars)
        put16(map, int(cp));
    put16(map, 0xffff);
    for (const auto &[cp, glyph] : chars)
        put16(map, (glyph - int(cp)) & 0xffff);
    put16(map, 1);
    for (int i = 0; i < segments; ++i)
        put16(map, 0); // idRangeOffset: idDelta alone
    std::vector<uint8_t> cmap;
    put16(cmap, 0);
    put16(cmap, 1);
    put16(cmap, 3);
    put16(cmap, 1);
    put32(cmap, 12);
    cmap.insert(cmap.end(), map.begin(), map.end());
    tables.push_back({"cmap", cmap});

    std::vector<uint8_t> os2(78, 0);
    set16(os2, 2, spec.averageWidth);
    set16(os2, 4, spec.weight);
    set16(os2, 74, spec.winAscent);
    set16(os2, 76, spec.winDescent);
    tables.push_back({"OS/2", os2});

    // name: the family (ID 1), Windows' Unicode in US English.
    std::vector<uint8_t> name;
    put16(name, 0);
    put16(name, 1);
    put16(name, 18);
    put16(name, 3);
    put16(name, 1);
    put16(name, 0x409);
    put16(name, 1);
    put16(name, int(2 * spec.family.size()));
    put16(name, 0);
    for (const char ch : spec.family)
        put16(name, uint8_t(ch));
    tables.push_back({"name", name});

    if (!spec.vdmx.empty()) {
        // One ratio, the default (0:0:0), and its one group.
        std::vector<uint8_t> vdmx;
        put16(vdmx, 1);
        put16(vdmx, 1);
        put16(vdmx, 1);
        put32(vdmx, 0);
        put16(vdmx, 12);
        put16(vdmx, int(spec.vdmx.size()));
        vdmx.push_back(uint8_t(spec.vdmx.front().ppem));
        vdmx.push_back(uint8_t(spec.vdmx.back().ppem));
        for (const FontVdmx &r : spec.vdmx) {
            put16(vdmx, r.ppem);
            put16(vdmx, r.yMax);
            put16(vdmx, r.yMin);
        }
        tables.push_back({"VDMX", vdmx});
    }

    std::sort(tables.begin(), tables.end());
    std::vector<uint8_t> font;
    put32(font, 0x00010000);
    put16(font, int(tables.size()));
    put16(font, 0);
    put16(font, 0);
    put16(font, 0);
    const size_t offset = 12 + 16 * tables.size();
    std::vector<uint8_t> body;
    for (const auto &[tag, data] : tables) {
        font.insert(font.end(), tag.begin(), tag.end());
        put32(font, 0);
        put32(font, uint32_t(offset + body.size()));
        put32(font, uint32_t(data.size()));
        body.insert(body.end(), data.begin(), data.end());
        while (body.size() % 4)
            body.push_back(0);
    }
    font.insert(font.end(), body.begin(), body.end());
    return font;
}

/** A contour of the box from (x0, y0) to (x1, y1), clockwise as TrueType fills it. */
inline std::vector<std::pair<int, int>> fontBox(int x0, int y0, int x1, int y1) {
    return {{x0, y0}, {x0, y1}, {x1, y1}, {x1, y0}};
}

} // namespace reluva::test
