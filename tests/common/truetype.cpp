// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The TrueType hinting interpreter (graphics/truetype_hinting.h), on a font
// made here: at 1024 units to the em and 16 pixels to the em a font unit is
// a 64th of a pixel, the interpreter's own unit, so what's expected can be
// read straight off the outline.
//
//   reluva-tests common.unit.truetype

#include "graphics/truetype.h"
#include "graphics/truetype_hinting.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

void put16(std::vector<uint8_t> &v, int x) {
    v.push_back(uint8_t((x >> 8) & 255));
    v.push_back(uint8_t(x & 255));
}
void put32(std::vector<uint8_t> &v, uint32_t x) {
    put16(v, int(x >> 16));
    put16(v, int(x & 0xffff));
}

struct TestGlyph {
    std::vector<std::pair<int, int>> points; // all on the curve
    std::vector<int> contourEnds;
    std::vector<uint8_t> instructions;
    int advance = 200;
};

// A Windows Unicode character map (format 4) giving codes[i] glyph i + 1;
// codes sorted, below U+FFFF.
std::vector<uint8_t> characterMap(const std::vector<uint32_t> &codes) {
    const int segments = int(codes.size()) + 1; // and the closing U+FFFF
    int range = 2;
    int selector = 0;
    while (range * 2 <= segments * 2)
        range *= 2, selector++;
    std::vector<uint8_t> sub;
    put16(sub, 4);
    put16(sub, 16 + 8 * segments);
    put16(sub, 0);
    put16(sub, segments * 2);
    put16(sub, range);
    put16(sub, selector);
    put16(sub, segments * 2 - range);
    for (uint32_t c : codes)
        put16(sub, int(c));
    put16(sub, 0xffff);
    put16(sub, 0);
    for (uint32_t c : codes)
        put16(sub, int(c));
    put16(sub, 0xffff);
    for (size_t i = 0; i < codes.size(); i++)
        put16(sub, int((i + 1 - codes[i]) & 0xffff));
    put16(sub, 1);
    for (int i = 0; i < segments; i++)
        put16(sub, 0);
    std::vector<uint8_t> cmap;
    put16(cmap, 0);
    put16(cmap, 1);
    put16(cmap, 3); // Windows
    put16(cmap, 1); // Unicode BMP
    put32(cmap, 12);
    cmap.insert(cmap.end(), sub.begin(), sub.end());
    return cmap;
}

// A TrueType font of these glyphs (glyph 0 empty), its control values,
// font program and control value program, and a character map giving
// codes[i] glyph i + 1 where there are codes.
std::vector<uint8_t> testFont(const std::vector<TestGlyph> &glyphs, const std::vector<int> &cvt,
                              const std::vector<uint8_t> &fpgm, const std::vector<uint8_t> &prep,
                              const std::vector<uint32_t> &codes = {}, int ascender = 0, int descender = 0) {
    std::vector<std::pair<std::string, std::vector<uint8_t>>> tables;
    std::vector<uint8_t> head(54, 0);
    head[18] = 1024 >> 8; // unitsPerEm
    head[19] = 1024 & 255;
    tables.push_back({"head", head});
    std::vector<uint8_t> hhea(36, 0);
    hhea[4] = uint8_t((ascender >> 8) & 255);
    hhea[5] = uint8_t(ascender & 255);
    hhea[6] = uint8_t((descender >> 8) & 255);
    hhea[7] = uint8_t(descender & 255);
    hhea[34] = uint8_t((glyphs.size() + 1) >> 8);
    hhea[35] = uint8_t((glyphs.size() + 1) & 255);
    tables.push_back({"hhea", hhea});
    std::vector<uint8_t> maxp;
    put32(maxp, 0x00010000);
    put16(maxp, int(glyphs.size() + 1));
    for (int i = 0; i < 13; i++)
        put16(maxp, i == 5 ? 4 : i == 6 ? 16 : i == 7 ? 4 : 0); // twilight 4, storage 16, functions 4
    tables.push_back({"maxp", maxp});
    std::vector<uint8_t> hmtx;
    std::vector<uint8_t> glyf;
    std::vector<uint8_t> loca;
    put16(hmtx, 200);
    put16(hmtx, 0);
    put16(loca, 0);
    for (const TestGlyph &g : glyphs) {
        int xMin = 1 << 30;
        int yMin = 1 << 30;
        int xMax = -(1 << 30);
        int yMax = -(1 << 30);
        for (const auto &p : g.points) {
            xMin = std::min(xMin, p.first);
            yMin = std::min(yMin, p.second);
            xMax = std::max(xMax, p.first);
            yMax = std::max(yMax, p.second);
        }
        put16(hmtx, g.advance);
        put16(hmtx, xMin); // its left side bearing: the origin at x 0
        put16(glyf, int(g.contourEnds.size()));
        // Its box, which stb_truetype sizes a bitmap by.
        put16(glyf, xMin);
        put16(glyf, yMin);
        put16(glyf, xMax);
        put16(glyf, yMax);
        for (int e : g.contourEnds)
            put16(glyf, e);
        put16(glyf, int(g.instructions.size()));
        glyf.insert(glyf.end(), g.instructions.begin(), g.instructions.end());
        for (size_t k = 0; k < g.points.size(); k++)
            glyf.push_back(1); // on the curve, coordinates as 16-bit deltas
        int last = 0;
        for (const auto &p : g.points)
            put16(glyf, p.first - last), last = p.first;
        last = 0;
        for (const auto &p : g.points)
            put16(glyf, p.second - last), last = p.second;
        if (glyf.size() % 2)
            glyf.push_back(0);
        put16(loca, int(glyf.size() / 2));
    }
    // An empty glyph 0 first: its offsets all 0 until the first glyph's.
    std::vector<uint8_t> loca0;
    put16(loca0, 0);
    loca0.insert(loca0.end(), loca.begin(), loca.end());
    tables.push_back({"hmtx", hmtx});
    tables.push_back({"loca", loca0});
    tables.push_back({"glyf", glyf});
    std::vector<uint8_t> cvtTable;
    for (int c : cvt)
        put16(cvtTable, c);
    tables.push_back({"cvt ", cvtTable});
    tables.push_back({"fpgm", fpgm});
    tables.push_back({"prep", prep});
    if (!codes.empty())
        tables.push_back({"cmap", characterMap(codes)});

    std::vector<uint8_t> font;
    put32(font, 0x00010000);
    put16(font, int(tables.size()));
    put16(font, 0);
    put16(font, 0);
    put16(font, 0);
    size_t offset = 12 + 16 * tables.size();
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

void testHinting() {
    // Glyph 1: a stem 70 units (1.09 pixels) wide at x 40, 500 high. Its
    // left edge to the grid (MDAP[r]), its right a control value away
    // (MIRP[r]: 70, rounded to a pixel), the rest of it moved with them
    // (IUP), then its top to the grid in y and the rest with it.
    TestGlyph stem;
    stem.points = {{40, 0}, {40, 500}, {110, 500}, {110, 0}};
    stem.contourEnds = {3};
    stem.instructions = {0x01,       // SVTCA[x]
                         0xb0, 0,    // PUSHB 0
                         0x2f,       // MDAP[r]
                         0xb1, 3, 0, // PUSHB 3 0
                         0xe4,       // MIRP[r]: point 3 from rp0, cvt 0
                         0x31,       // IUP[x]
                         0x00,       // SVTCA[y]
                         0xb0, 1,    // PUSHB 1
                         0x2f,       // MDAP[r]
                         0x30};      // IUP[y]
    // Glyph 2: four points put at control values 1 to 4 (MIAP), which
    // the control value program changed through a function: +1 pixel to
    // 1, and to 2 at 16 pixels to the em but to 3 at any other size; +3
    // pixels to 4 by a LOOPCALL.
    TestGlyph probe;
    probe.points = {{0, 0}, {0, 100}, {0, 200}, {0, 300}};
    probe.contourEnds = {0, 1, 2, 3};
    probe.instructions = {0x01, 0xb7, 0, 1, 1, 2, 2, 3, 3, 4, 0x3e, 0x3e, 0x3e, 0x3e};
    // Glyph 3: a delta moving point 0 a pixel right at 16 pixels only.
    TestGlyph delta;
    delta.points = {{100, 0}, {100, 100}};
    delta.contourEnds = {1};
    delta.instructions = {0x01,                // SVTCA[x]
                          0xb0, 0,    0x5f,    // SDS 0: whole steps
                          0xb2, 0x78, 0,    1, // arg (16 - 9 = 7, step +1), point 0, n 1
                          0x5d};               // DELTAP1
    // Glyph 4: the vectors set from (3, 4) by SPVFS, the freedom vector to
    // it, then point 0 shifted a pixel along it (SHPIX): (0.6, 0.8) in 2.14
    // is 9830 and 13107 of 16384, so 64 moves it 38 across and 51 up.
    TestGlyph diagonal;
    diagonal.points = {{100, 0}, {100, 100}};
    diagonal.contourEnds = {1};
    diagonal.instructions = {0xb1, 3, 4,  0x0a,  // SPVFS (3, 4)
                             0x0e,               // SFVTPV
                             0xb1, 0, 64, 0x38}; // SHPIX point 0 by 64
    // fpgm: function 0 adds a pixel to the control value whose index is
    // on the stack.
    const std::vector<uint8_t> fpgm = {0xb0, 0, 0x2c, 0x20, 0x45, 0xb0, 64, 0x60, 0x44, 0x2d};
    const std::vector<uint8_t> prep = {0xb1, 1,    0,  0x2b,              // CALL 0 on cvt 1
                                       0x4b, 0xb0, 16, 0x54,              // MPPEM 16 EQ
                                       0x58,                              // IF
                                       0xb1, 2,    0,  0x2b,              //   CALL 0 on cvt 2
                                       0x1b,                              // ELSE
                                       0xb1, 3,    0,  0x2b,              //   CALL 0 on cvt 3
                                       0x59,                              // EIF
                                       0xb4, 4,    4,  4,    3, 0, 0x2a}; // LOOPCALL 0, 3 times, on cvt 4
    const std::vector<uint8_t> font = testFont({stem, probe, delta, diagonal}, {70, 100, 200, 300, 400}, fpgm, prep);

    ttf::Hinter h;
    CHECK(h.load(font) && h.hasPrograms() && h.unitsPerEm() == 1024);
    ttf::HintedGlyph g;
    CHECK(h.glyph(1, 16, g) && g.hinted && g.x.size() == 4);
    if (g.x.size() == 4) {
        // x: 40 to 64, 110 to 64 + 64; y: 500 to 512, all shifted with it.
        CHECK(g.x[0] == 64 && g.x[1] == 64 && g.x[2] == 128 && g.x[3] == 128);
        CHECK(g.y[1] == 512 && g.y[2] == 512 && g.y[0] == 12 && g.y[3] == 12);
        CHECK(g.advance == 3); // 200 units: 3.125 pixels
    }
    CHECK(h.glyph(2, 16, g) && g.x.size() == 4);
    if (g.x.size() == 4)
        CHECK(g.x[0] == 164 && g.x[1] == 264 && g.x[2] == 300 && g.x[3] == 592);
    // At 12 pixels a unit is 0.75 of a 64th: the ELSE's control value instead.
    CHECK(h.glyph(2, 12, g) && g.x.size() == 4);
    if (g.x.size() == 4)
        CHECK(g.x[0] == 139 && g.x[1] == 150 && g.x[2] == 289 && g.x[3] == 492);
    CHECK(h.glyph(3, 16, g) && g.x.size() == 2 && g.x[0] == 164 && g.x[1] == 100);
    CHECK(h.glyph(3, 12, g) && g.x.size() == 2 && g.x[0] == 75);
    CHECK(h.glyph(4, 16, g) && g.x.size() == 2 && g.x[0] == 138 && g.y[0] == 51 && g.x[1] == 100);
    // An empty glyph: no points, its advance.
    CHECK(h.glyph(0, 16, g) && g.x.empty() && g.advance == 3);
    // Not a font.
    ttf::Hinter none;
    CHECK(!none.load(std::vector<uint8_t>(64, 0)));
}

// The letters a font has, for a translation's check (common/translation.h).
void testLetters() {
    const TestGlyph square{{{0, 0}, {0, 100}, {100, 100}, {100, 0}}, {3}, {}};
    ttf::Font font;
    CHECK(!font.hasLetter('A'));
    CHECK(!font.load(testFont({square, square, square}, {}, {}, {}, {'A', 0xe9, 0x2019})));
    CHECK(font.hasLetter('A') && font.hasLetter(0xe9) && font.hasLetter(0x2019));
    CHECK(!font.hasLetter('B') && !font.hasLetter(0x142) && !font.hasLetter(0x1f600));
}

// A filled box, in font units.
TestGlyph box(int x0, int y0, int x1, int y1, int advance) {
    return {{{x0, y0}, {x0, y1}, {x1, y1}, {x1, y0}}, {3}, {}, advance};
}

// Whether any of the pixels in the box has ink.
bool inked(const Surface &s, int x0, int y0, int x1, int y1) {
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
            if (s.pixels[size_t(y) * size_t(s.pitch) + size_t(x) * 4 + 3])
                return true;
    return false;
}

// A letter the font lacks made of its own letter and accent; else drawn
// from its fallback, at the same em.
void testComposed() {
    // 1024 units an em, 1000 from the ascent to the descent: at 100 pixels,
    // 0.1 pixels a unit, the baseline 80 below the line's top.
    // In the character map's order, which is the codes'.
    const std::vector<TestGlyph> glyphs = {
        box(0, 0, 400, 700, 500),     // Z
        box(0, 0, 200, 500, 300),     // e
        box(0, 0, 400, 500, 500),     // x
        box(0, 0, 400, 500, 500),     // z
        box(0, 750, 1000, 800, 1000), // ¯, an overline's height and a whole em wide
        box(150, 600, 250, 700, 400), // ´
        box(150, 600, 250, 700, 400), // ˙, over a small letter
    };
    ttf::Font font;
    CHECK(!font.load(testFont(glyphs, {}, {}, {}, {'Z', 'e', 'x', 'z', 0xaf, 0xb4, 0x2d9}, 800, -200)));
    CHECK(font.hasLetter('z') && !font.hasLetter(0x17c));
    CHECK(!font.composes(0x17c));
    font.setComposedLetters(true);
    CHECK(font.composes(0x17c) && font.composes(0x17b) && font.composes(0x113));
    // Latin-1's as well (And Then There Were None's RulyRG lacks ý).
    CHECK(font.composes(0xe9) && !font.composes(0xe8));
    // No base or accent for it: not composed.
    CHECK(!font.composes(0x142) && !font.composes(0x10d));
    CHECK(font.width("\u017c", 100) == font.width("z", 100));

    Surface s;
    s.create(100, 120, PixelFormat::kRGBA32);
    // ż: the dot as drawn, rows 10 to 20, over the z, rows 30 to 80.
    font.draw(s, 0, 0, "\u017c", 100, {255, 255, 255});
    CHECK(inked(s, 15, 11, 25, 19) && inked(s, 5, 35, 35, 75));
    CHECK(!inked(s, 0, 21, 100, 29));
    // Ż: the dot raised by as much as Z is over the x, 200 units, clear of it.
    s.create(100, 120, PixelFormat::kRGBA32);
    font.draw(s, 0, 20, "\u017b", 100, {255, 255, 255});
    CHECK(inked(s, 15, 11, 25, 19) && !inked(s, 0, 21, 100, 29));
    // ē: the bar at the acute's middle, 650 units, and cut to the e's 200.
    s.create(100, 120, PixelFormat::kRGBA32);
    font.draw(s, 0, 0, "\u0113", 100, {255, 255, 255});
    CHECK(inked(s, 2, 14, 18, 17) && !inked(s, 21, 0, 100, 30) && !inked(s, 0, 0, 100, 11));

    // A fallback with ł (and ż, which is composed first); none of this one's own from it.
    ttf::Font other;
    CHECK(!other.load(testFont({box(0, 0, 500, 700, 600), box(0, 0, 100, 100, 600), box(0, 0, 100, 100, 900)}, {}, {},
                               {}, {'z', 0x142, 0x17c}, 800, -200)));
    CHECK(!font.fromFallback(0x142));
    font.setFallback(&other);
    CHECK(font.fromFallback(0x142) && !font.fromFallback(0x17c) && !font.fromFallback('z'));
    CHECK(font.width("\u0142", 100) == 60 && font.width("z", 100) == 50);
    // Not its own fallback.
    other.setFallback(&other);
    CHECK(!other.fromFallback(0x17b));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.truetype",
                                        {
                                            {"hinting", [](const std::filesystem::path &) { testHinting(); }},
                                            {"letters", [](const std::filesystem::path &) { testLetters(); }},
                                            {"composed", [](const std::filesystem::path &) { testComposed(); }},
                                        });
