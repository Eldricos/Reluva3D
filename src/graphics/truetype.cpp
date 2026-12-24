// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/truetype.h"

#include "common/text.h"
#include "graphics/truetype_hinting.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace reluva::ttf {

namespace {

// Coverage as Windows' smoothed text comes out: heavier than the share of
// the pixel the outline covers, as if raised to 1/2.2. Measured on And Then
// There Were None's options screen against a screenshot of the original
// (the text's mean difference 9.4 levels plain, 6.2 at 2.2, the best of
// 1.8 to 3.0): seen, not traced in Windows' code. The table is
// 255 * (i / 255)^(1/2.2), rounded, written out so it's the same on every
// platform, as a maths library's pow needn't be.
uint8_t smoothed(uint8_t coverage) {
    static constexpr std::array<uint8_t, 256> kTable = {
        0,   21,  28,  34,  39,  43,  46,  50,  53,  56,  59,  61,  64,  66,  68,  70,  72,  74,  76,  78,  80,  82,
        84,  85,  87,  89,  90,  92,  93,  95,  96,  98,  99,  101, 102, 103, 105, 106, 107, 109, 110, 111, 112, 114,
        115, 116, 117, 118, 119, 120, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137,
        138, 139, 140, 141, 142, 143, 144, 144, 145, 146, 147, 148, 149, 150, 151, 151, 152, 153, 154, 155, 156, 156,
        157, 158, 159, 160, 160, 161, 162, 163, 164, 164, 165, 166, 167, 167, 168, 169, 170, 170, 171, 172, 173, 173,
        174, 175, 175, 176, 177, 178, 178, 179, 180, 180, 181, 182, 182, 183, 184, 184, 185, 186, 186, 187, 188, 188,
        189, 190, 190, 191, 192, 192, 193, 194, 194, 195, 195, 196, 197, 197, 198, 199, 199, 200, 200, 201, 202, 202,
        203, 203, 204, 205, 205, 206, 206, 207, 207, 208, 209, 209, 210, 210, 211, 212, 212, 213, 213, 214, 214, 215,
        215, 216, 217, 217, 218, 218, 219, 219, 220, 220, 221, 221, 222, 223, 223, 224, 224, 225, 225, 226, 226, 227,
        227, 228, 228, 229, 229, 230, 230, 231, 231, 232, 232, 233, 233, 234, 234, 235, 235, 236, 236, 237, 237, 238,
        238, 239, 239, 240, 240, 241, 241, 242, 242, 243, 243, 244, 244, 245, 245, 246, 246, 247, 247, 248, 248, 249,
        249, 249, 250, 250, 251, 251, 252, 252, 253, 253, 254, 254, 255, 255,
    };
    return kTable[coverage];
}

} // namespace

// Where a letter's accent goes on its base letter.
enum class AccentPlace : uint8_t {
    kAbove,  // centred over it, raised by as much as its top is above the x-height
    kBar,    // a macron: over it at an acute's height, cut to its width, as a spacing one is a letter wide
    kBelow,  // centred, as the accent is drawn: a cedilla
    kOgonek, // its right edge at the base's
    kAfter,  // an apostrophe after it, its top at the base's: the caron of ď, ľ, ť and Ľ
};

struct Composition {
    uint16_t letter;
    uint16_t base;
    uint16_t accent;
    AccentPlace place;
};

namespace {

using enum AccentPlace;

// Latin Extended-A's letters made of a Latin letter and a spacing accent,
// as Unicode decomposes them; a lower-case i under an accent is the
// dotless one. Those with a stroke or a bar (đ, ħ, ł, ŧ), and ĳ, ĸ, ŀ, ŉ,
// ŋ, ſ, ĵ (no dotless j) and ģ (a turned comma), aren't here.
constexpr uint16_t kMacron = 0x00af;
constexpr uint16_t kAcute = 0x00b4;
constexpr uint16_t kCedilla = 0x00b8;
constexpr uint16_t kCircumflex = 0x02c6;
constexpr uint16_t kCaron = 0x02c7;
constexpr uint16_t kBreve = 0x02d8;
constexpr uint16_t kDot = 0x02d9;
constexpr uint16_t kRing = 0x02da;
constexpr uint16_t kOgonekMark = 0x02db;
constexpr uint16_t kTilde = 0x02dc;
constexpr uint16_t kDoubleAcute = 0x02dd;
constexpr uint16_t kApostrophe = 0x2019;
constexpr uint16_t kDotlessI = 0x0131;

// Each pair: the capital at `letter`, the small one after it.
struct Pair {
    uint16_t letter;
    char upper;
    uint16_t lower;
    uint16_t accent;
    AccentPlace place;
};
constexpr Pair kPairs[] = {
    {0x0100, 'A', 'a', kMacron, kBar},        {0x0102, 'A', 'a', kBreve, kAbove},
    {0x0104, 'A', 'a', kOgonekMark, kOgonek}, {0x0106, 'C', 'c', kAcute, kAbove},
    {0x0108, 'C', 'c', kCircumflex, kAbove},  {0x010a, 'C', 'c', kDot, kAbove},
    {0x010c, 'C', 'c', kCaron, kAbove},       {0x0112, 'E', 'e', kMacron, kBar},
    {0x0114, 'E', 'e', kBreve, kAbove},       {0x0116, 'E', 'e', kDot, kAbove},
    {0x0118, 'E', 'e', kOgonekMark, kOgonek}, {0x011a, 'E', 'e', kCaron, kAbove},
    {0x011c, 'G', 'g', kCircumflex, kAbove},  {0x011e, 'G', 'g', kBreve, kAbove},
    {0x0120, 'G', 'g', kDot, kAbove},         {0x0124, 'H', 'h', kCircumflex, kAbove},
    {0x0128, 'I', kDotlessI, kTilde, kAbove}, {0x012a, 'I', kDotlessI, kMacron, kBar},
    {0x012c, 'I', kDotlessI, kBreve, kAbove}, {0x012e, 'I', 'i', kOgonekMark, kOgonek},
    {0x0136, 'K', 'k', kCedilla, kBelow},     {0x0139, 'L', 'l', kAcute, kAbove},
    {0x013b, 'L', 'l', kCedilla, kBelow},     {0x0143, 'N', 'n', kAcute, kAbove},
    {0x0145, 'N', 'n', kCedilla, kBelow},     {0x0147, 'N', 'n', kCaron, kAbove},
    {0x014c, 'O', 'o', kMacron, kBar},        {0x014e, 'O', 'o', kBreve, kAbove},
    {0x0150, 'O', 'o', kDoubleAcute, kAbove}, {0x0154, 'R', 'r', kAcute, kAbove},
    {0x0156, 'R', 'r', kCedilla, kBelow},     {0x0158, 'R', 'r', kCaron, kAbove},
    {0x015a, 'S', 's', kAcute, kAbove},       {0x015c, 'S', 's', kCircumflex, kAbove},
    {0x015e, 'S', 's', kCedilla, kBelow},     {0x0160, 'S', 's', kCaron, kAbove},
    {0x0162, 'T', 't', kCedilla, kBelow},     {0x0168, 'U', 'u', kTilde, kAbove},
    {0x016a, 'U', 'u', kMacron, kBar},        {0x016c, 'U', 'u', kBreve, kAbove},
    {0x016e, 'U', 'u', kRing, kAbove},        {0x0170, 'U', 'u', kDoubleAcute, kAbove},
    {0x0172, 'U', 'u', kOgonekMark, kOgonek}, {0x0174, 'W', 'w', kCircumflex, kAbove},
    {0x0176, 'Y', 'y', kCircumflex, kAbove},  {0x0179, 'Z', 'z', kAcute, kAbove},
    {0x017b, 'Z', 'z', kDot, kAbove},         {0x017d, 'Z', 'z', kCaron, kAbove},
};

// Those whose two halves differ, or that have only one.
constexpr Composition kSingles[] = {
    {0x010e, 'D', kCaron, kAbove},      {0x010f, 'd', kApostrophe, kAfter}, {0x0122, 'G', kCedilla, kBelow},
    {0x0130, 'I', kDot, kAbove},        {0x0134, 'J', kCircumflex, kAbove}, {0x013d, 'L', kApostrophe, kAfter},
    {0x013e, 'l', kApostrophe, kAfter}, {0x0164, 'T', kCaron, kAbove},      {0x0165, 't', kApostrophe, kAfter},
    {0x0178, 'Y', 0x00a8, kAbove},
};

const Composition *compositionOf(uint32_t letter) {
    static const std::vector<Composition> kAll = [] {
        std::vector<Composition> all(std::begin(kSingles), std::end(kSingles));
        for (const Pair &p : kPairs) {
            all.push_back({p.letter, uint16_t(p.upper), p.accent, p.place});
            all.push_back({uint16_t(p.letter + 1), p.lower, p.accent, p.place});
        }
        return all;
    }();
    for (const Composition &c : kAll)
        if (c.letter == letter)
            return &c;
    return nullptr;
}

} // namespace

struct Font::Info {
    stbtt_fontinfo font;
};

Font::Font() = default;
Font::~Font() = default;

Error Font::load(std::vector<uint8_t> data) {
    _data.clear();
    _glyphs.clear();
    _info = std::make_unique<Info>();
    const int offset = stbtt_GetFontOffsetForIndex(data.data(), 0);
    if (data.size() < 12 || offset < 0 || !stbtt_InitFont(&_info->font, data.data(), offset)) {
        _info.reset();
        return Error::fail("Not a TrueType font");
    }
    _data = std::move(data);
    // stbtt keeps a pointer to the data: point it at our copy.
    stbtt_InitFont(&_info->font, _data.data(), offset);
    stbtt_GetFontVMetrics(&_info->font, &_ascent, &_descent, &_lineGap);
    _hinter = std::make_unique<Hinter>();
    if (!_hinter->load(_data) || !_hinter->hasPrograms())
        _hinter.reset();
    return Error::success();
}

float Font::scale(float pixels) const {
    return _info ? stbtt_ScaleForPixelHeight(&_info->font, pixels) : 0;
}

bool Font::hasLetter(uint32_t codepoint) const {
    return _info && stbtt_FindGlyphIndex(&_info->font, int(codepoint)) != 0;
}

void Font::setFallback(Font *fallback) {
    _fallback = fallback == this ? nullptr : fallback;
    _glyphs.clear();
}

void Font::setComposedLetters(bool on) {
    _composing = on;
    _glyphs.clear();
}

bool Font::composes(uint32_t codepoint) const {
    if (!_composing || !_info || hasLetter(codepoint))
        return false;
    const Composition *how = compositionOf(codepoint);
    return how && hasLetter(how->base) && hasLetter(how->accent);
}

bool Font::fromFallback(uint32_t codepoint) const {
    return _fallback && _info && !hasLetter(codepoint) && !composes(codepoint) && _fallback->hasLetter(codepoint);
}

void Font::composedGlyph(const Composition &how, float pixels, Glyph &out) {
    // Copies: asking for another glyph may add to the cache.
    const Glyph base = glyph(how.base, pixels);
    const Glyph accent = glyph(how.accent, pixels);
    const auto box = [this](uint32_t cp, int(&b)[4]) {
        if (!stbtt_GetCodepointBox(&_info->font, int(cp), &b[0], &b[1], &b[2], &b[3]))
            b[0] = b[1] = b[2] = b[3] = 0;
    };
    int b[4];
    int a[4];
    int x[4];
    box(how.base, b);
    box(how.accent, a);
    box('x', x);
    // Where the accent goes, in font units, y up.
    float dx = float(b[0] + b[2] - a[0] - a[2]) / 2;
    float dy = 0;
    float advance = base.advance;
    const float s = scale(pixels);
    switch (how.place) {
    case kAbove:
        // Spacing accents sit over a small letter: over a taller one, as
        // much higher as its top is above the x-height.
        dy = float(std::max(0, b[3] - x[3]));
        break;
    case kBar: {
        // A spacing macron can sit as high as an overline: its middle put
        // as far over the letter as the acute's is over an x (its foot is
        // a thin point, nearly on the x).
        int acute[4];
        box(kAcute, acute);
        dy = float(std::max(b[3], x[3]) - x[3]) + float(acute[1] + acute[3] - a[1] - a[3]) / 2;
        break;
    }
    case kBelow:
        break;
    case kOgonek:
        dx = float(b[2] - a[2]);
        break;
    case kAfter: {
        const float gap = float(_ascent - _descent) * 0.02f;
        dx = float(b[2]) + gap - float(a[0]);
        dy = float(b[3] - a[3]);
        advance += (float(a[2] - a[0]) + gap) * s;
        break;
    }
    }
    const int ox = int(std::lround(dx * s));
    const int oy = -int(std::lround(dy * s));
    // The two bitmaps in one, each pixel the more covered of the two.
    const int x0 = std::min(base.xoff, accent.xoff + ox);
    const int y0 = std::min(base.yoff, accent.yoff + oy);
    const int x1 = std::max(base.xoff + base.width, accent.xoff + ox + accent.width);
    const int y1 = std::max(base.yoff + base.height, accent.yoff + oy + accent.height);
    out.advance = advance;
    out.xoff = x0;
    out.yoff = y0;
    out.width = std::max(0, x1 - x0);
    out.height = std::max(0, y1 - y0);
    out.coverage.assign(size_t(out.width) * size_t(out.height), 0);
    const auto put = [&](const Glyph &g, int gx, int gy) {
        for (int r = 0; r < g.height; r++)
            for (int col = 0; col < g.width; col++) {
                uint8_t &to = out.coverage[size_t(gy - y0 + r) * size_t(out.width) + size_t(gx - x0 + col)];
                to = std::max(to, g.coverage[size_t(r) * size_t(g.width) + size_t(col)]);
            }
    };
    put(base, base.xoff, base.yoff);
    Glyph mark = accent;
    if (how.place == kBar) {
        // Only the columns over the base's ink.
        const int from = std::max(0, base.xoff - (accent.xoff + ox));
        const int to = std::min(accent.width, base.xoff + base.width - (accent.xoff + ox));
        for (int r = 0; r < mark.height; r++)
            for (int col = 0; col < mark.width; col++)
                if (col < from || col >= to)
                    mark.coverage[size_t(r) * size_t(mark.width) + size_t(col)] = 0;
    }
    put(mark, accent.xoff + ox, accent.yoff + oy);
}

int Font::lineHeight(float pixels) const {
    return int(std::ceil(float(_ascent - _descent + _lineGap) * scale(pixels)));
}

float Font::sizeForPoints(float points) const {
    if (!_info)
        return points;
    const float em = points * 96.0f / 72.0f;
    return em * stbtt_ScaleForMappingEmToPixels(&_info->font, 1.0f) * float(_ascent - _descent);
}

int Font::ascent(float pixels) const {
    return int(std::lround(float(_ascent) * scale(pixels)));
}

const Font::Glyph &Font::glyph(uint32_t cp, float pixels) {
    const auto key = std::make_pair(cp, int(pixels * 16));
    auto it = _glyphs.find(key);
    if (it != _glyphs.end())
        return it->second;
    Glyph &g = _glyphs[key];
    if (!_info)
        return g;
    if (composes(cp)) {
        composedGlyph(*compositionOf(cp), pixels, g);
        return g;
    }
    if (fromFallback(cp)) {
        // Sizes are of the ascent to the descent, which differ between
        // fonts: the fallback's letter at this font's em instead, so its
        // x-height and stems are of the same size.
        const float em = scale(pixels) / stbtt_ScaleForMappingEmToPixels(&_info->font, 1.0f);
        const Info &f = *_fallback->_info;
        const float theirs =
            em * stbtt_ScaleForMappingEmToPixels(&f.font, 1.0f) * float(_fallback->_ascent - _fallback->_descent);
        g = _fallback->glyph(cp, theirs);
        return g;
    }
    if (_hinter && hintedGlyph(cp, pixels, g))
        return g;
    const float s = scale(pixels);
    int advance = 0;
    int bearing = 0;
    stbtt_GetCodepointHMetrics(&_info->font, int(cp), &advance, &bearing);
    g.advance = float(advance) * s;
    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    stbtt_GetCodepointBitmapBox(&_info->font, int(cp), s, s, &x0, &y0, &x1, &y1);
    g.width = std::max(0, x1 - x0);
    g.height = std::max(0, y1 - y0);
    g.xoff = x0;
    g.yoff = y0;
    if (g.width && g.height) {
        g.coverage.resize(size_t(g.width) * size_t(g.height));
        stbtt_MakeCodepointBitmap(&_info->font, g.coverage.data(), g.width, g.height, g.width, s, s, int(cp));
        for (uint8_t &c : g.coverage)
            c = smoothed(c);
    }
    return g;
}

bool Font::hintedGlyph(uint32_t cp, float pixels, Glyph &g) {
    // At the size's whole number of pixels to the em, as Windows scales a
    // hinted font (its 'head' asks for it).
    const int ppem = int(std::lround(pixels * float(_hinter->unitsPerEm()) / float(_ascent - _descent)));
    HintedGlyph h;
    if (ppem <= 0 || !_hinter->glyph(stbtt_FindGlyphIndex(&_info->font, int(cp)), ppem, h))
        return false;
    g.advance = float(h.advance);
    if (h.contourEnds.empty())
        return true;
    // Its contours as stb_truetype's vertices, in 64ths of a pixel: an
    // off-curve point between two others makes the curve's control, two
    // off-curve points in a row have an on-curve one between them.
    std::vector<stbtt_vertex> v;
    int32_t minX = INT32_MAX;
    int32_t minY = INT32_MAX;
    int32_t maxX = INT32_MIN;
    int32_t maxY = INT32_MIN;
    for (size_t k = 0; k < h.x.size(); k++) {
        minX = std::min(minX, h.x[k]);
        maxX = std::max(maxX, h.x[k]);
        minY = std::min(minY, h.y[k]);
        maxY = std::max(maxY, h.y[k]);
    }
    auto add = [&](uint8_t type, int32_t x, int32_t y, int32_t cx, int32_t cy) {
        stbtt_vertex e{};
        e.type = type;
        e.x = stbtt_vertex_type(x);
        e.y = stbtt_vertex_type(y);
        e.cx = stbtt_vertex_type(cx);
        e.cy = stbtt_vertex_type(cy);
        v.push_back(e);
    };
    size_t start = 0;
    for (const int endPoint : h.contourEnds) {
        const size_t end = size_t(endPoint);
        if (end >= h.x.size() || end < start)
            break;
        const size_t n = end - start + 1;
        auto at = [&](size_t k) { return start + k % n; };
        // Start on an on-curve point, or between two off-curve ones.
        size_t first = 0;
        while (first < n && !h.onCurve[at(first)])
            first++;
        int32_t sx = 0;
        int32_t sy = 0;
        if (first < n) {
            sx = h.x[at(first)];
            sy = h.y[at(first)];
        } else {
            first = 0;
            sx = (h.x[at(0)] + h.x[at(1)]) / 2;
            sy = (h.y[at(0)] + h.y[at(1)]) / 2;
        }
        add(STBTT_vmove, sx, sy, 0, 0);
        bool control = false;
        int32_t cx = 0;
        int32_t cy = 0;
        for (size_t k = 1; k <= n; k++) {
            const size_t i = at(first + k);
            const int32_t x = h.x[i];
            const int32_t y = h.y[i];
            if (h.onCurve[i]) {
                if (control)
                    add(STBTT_vcurve, x, y, cx, cy);
                else
                    add(STBTT_vline, x, y, 0, 0);
                control = false;
            } else {
                if (control)
                    add(STBTT_vcurve, (cx + x) / 2, (cy + y) / 2, cx, cy);
                cx = x, cy = y, control = true;
            }
        }
        if (control)
            add(STBTT_vcurve, sx, sy, cx, cy);
        start = end + 1;
    }
    const int x0 = int(std::floor(minX / 64.0));
    const int x1 = int(std::ceil(maxX / 64.0));
    const int y0 = int(std::floor(-maxY / 64.0));
    const int y1 = int(std::ceil(-minY / 64.0));
    g.width = std::max(0, x1 - x0);
    g.height = std::max(0, y1 - y0);
    g.xoff = x0;
    g.yoff = y0;
    if (g.width && g.height) {
        g.coverage.assign(size_t(g.width) * size_t(g.height), 0);
        stbtt__bitmap bitmap{g.width, g.height, g.width, g.coverage.data()};
        stbtt_Rasterize(&bitmap, 0.35f, v.data(), int(v.size()), 1.0f / 64, 1.0f / 64, 0, 0, x0, y0, 1, nullptr);
        for (uint8_t &c : g.coverage)
            c = smoothed(c);
    }
    return true;
}

int Font::width(std::string_view utf8, float pixels) {
    float x = 0;
    for (size_t i = 0; i < utf8.size();)
        x += glyph(text::nextUtf8(utf8, i), pixels).advance;
    return int(std::ceil(x));
}

int Font::draw(Surface &dst, int x, int y, std::string_view utf8, float pixels, Color color, uint8_t alpha) {
    if (dst.format != PixelFormat::kRGBA32)
        return x;
    const int baseline = y + ascent(pixels);
    float pen = float(x);
    for (size_t i = 0; i < utf8.size();) {
        const Glyph &g = glyph(text::nextUtf8(utf8, i), pixels);
        const int gx = int(std::lround(pen)) + g.xoff;
        const int gy = baseline + g.yoff;
        for (int r = 0; r < g.height; r++) {
            const int dy = gy + r;
            if (dy < 0 || dy >= dst.h)
                continue;
            uint8_t *row = dst.row(dy);
            for (int c = 0; c < g.width; c++) {
                const int dx = gx + c;
                if (dx < 0 || dx >= dst.w)
                    continue;
                const int a = g.coverage[size_t(r) * size_t(g.width) + size_t(c)] * alpha / 255;
                if (!a)
                    continue;
                uint8_t *p = row + dx * 4;
                p[0] = uint8_t((color.r * a + p[0] * (255 - a)) / 255);
                p[1] = uint8_t((color.g * a + p[1] * (255 - a)) / 255);
                p[2] = uint8_t((color.b * a + p[2] * (255 - a)) / 255);
                p[3] = uint8_t(std::max<int>(p[3], a + p[3] * (255 - a) / 255));
            }
        }
        pen += g.advance;
    }
    return int(std::ceil(pen));
}

std::vector<std::string> Font::wrap(std::string_view utf8, float pixels, int maxWidth) {
    std::vector<std::string> lines;
    std::string line;
    size_t start = 0;
    auto flush = [&] {
        lines.push_back(line);
        line.clear();
    };
    while (start <= utf8.size()) {
        size_t end = utf8.find_first_of(" \n", start);
        if (end == std::string_view::npos)
            end = utf8.size();
        const std::string_view word = utf8.substr(start, end - start);
        if (!word.empty()) {
            const std::string candidate = line.empty() ? std::string(word) : line + " " + std::string(word);
            if (!line.empty() && width(candidate, pixels) > maxWidth)
                flush(), line = std::string(word);
            else
                line = candidate;
        }
        if (end < utf8.size() && utf8[end] == '\n')
            flush();
        start = end + 1;
    }
    if (!line.empty() || lines.empty())
        flush();
    return lines;
}

} // namespace reluva::ttf
