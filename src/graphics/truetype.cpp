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
#include <tuple>
#include <utility>
#include <vector>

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

struct Font::Info {
    stbtt_fontinfo font;
};

Font::Font() = default;
Font::~Font() = default;

Error Font::load(std::vector<uint8_t> data) {
    _data.clear();
    _glyphs.clear();
    _inkExtents.clear();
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
    readWindowsMetrics();
    _hinter = std::make_unique<Hinter>();
    if (!_hinter->load(_data) || !_hinter->hasPrograms())
        _hinter.reset();
    return Error::success();
}

void Font::readWindowsMetrics() {
    uint8_t *d = _data.data(); // stb_truetype's lookup takes it so
    const auto font = uint32_t(_info->font.fontstart);
    const size_t size = _data.size();
    auto u16 = [&](size_t at) { return at + 2 <= size ? uint32_t(d[at] << 8 | d[at + 1]) : 0u; };
    auto s16 = [&](size_t at) { return int(int16_t(u16(at))); };
    _family.clear();
    _vdmx.clear();
    if (const uint32_t head = stbtt__find_table(d, font, "head"))
        _unitsPerEm = std::max(1u, u16(head + 18));
    if (const uint32_t hhea = stbtt__find_table(d, font, "hhea"))
        _maxAdvance = int(u16(hhea + 10));
    _winAscent = _ascent;
    _winDescent = -_descent;
    if (const uint32_t os2 = stbtt__find_table(d, font, "OS/2"); os2 && os2 + 78 <= size) {
        _averageWidth = s16(os2 + 2);
        _weightClass = int(u16(os2 + 4));
        _winAscent = int(u16(os2 + 74));
        _winDescent = int(u16(os2 + 76));
    }
    // The family: Windows' record (platform 3) in US English, else any.
    if (const uint32_t name = stbtt__find_table(d, font, "name")) {
        const uint32_t count = u16(name + 2);
        const uint32_t strings = name + u16(name + 4);
        int best = -1;
        for (uint32_t i = 0; i < count; ++i) {
            const size_t r = name + 6 + 12 * size_t(i);
            if (u16(r) != 3 || u16(r + 6) != 1)
                continue;
            const int rank = u16(r + 4) == 0x409 ? 2 : 1;
            if (rank <= best)
                continue;
            const size_t at = strings + u16(r + 10);
            const size_t length = u16(r + 8);
            if (at + length > size)
                continue;
            std::string family;
            for (size_t k = 0; k + 1 < length; k += 2) {
                const uint32_t ch = u16(at + k);
                family += ch < 0x80 ? char(ch) : '?';
            }
            _family = std::move(family);
            best = rank;
        }
    }
    // VDMX: its group for a 1:1 screen, or the default one (0:0:0), the
    // first that matches.
    if (const uint32_t vdmx = stbtt__find_table(d, font, "VDMX")) {
        const uint32_t ratios = u16(vdmx + 4);
        for (uint32_t i = 0; i < ratios; ++i) {
            const size_t r = vdmx + 6 + 4 * size_t(i);
            if (r + 4 > size)
                break;
            const uint8_t x = d[r + 1];
            const uint8_t y0 = d[r + 2];
            const uint8_t y1 = d[r + 3];
            if (!(x == 0 && y0 == 0 && y1 == 0) && !(x == 1 && y0 <= 1 && y1 >= 1))
                continue;
            const size_t group = vdmx + u16(vdmx + 6 + 4 * size_t(ratios) + 2 * size_t(i));
            const uint32_t records = u16(group);
            for (uint32_t k = 0; k < records && group + 4 + 6 * size_t(k) + 6 <= size; ++k) {
                const size_t e = group + 4 + 6 * size_t(k);
                _vdmx[int(u16(e))] = {s16(e + 2), s16(e + 4)};
            }
            break;
        }
    }
}

Font::CellMetrics Font::cellMetrics(int height) {
    CellMetrics m;
    if (!_info)
        return m;
    // An em's ascent and descent. Without VDMX, measuring the glyphs gives
    // the recordings' sizes for Arial's stand-in where its Windows metrics
    // scaled give an em a pixel larger; and on Hatten.ttf they give VDMX's
    // own figures.
    auto extent = [this](int ppem) {
        if (auto it = _vdmx.find(ppem); it != _vdmx.end())
            return std::pair<int, int>{it->second.first, -it->second.second};
        return inkExtent(ppem);
    };
    if (height < 0) {
        m.ppem = -height;
    } else {
        const int wanted = std::max(1, height);
        m.ppem = 1;
        for (int ppem = 2; ppem <= wanted * 2; ++ppem) {
            const auto [a, d] = extent(ppem);
            if (a + d > wanted)
                break;
            m.ppem = ppem;
        }
    }
    std::tie(m.ascent, m.descent) = extent(m.ppem);
    const auto scaled = [&](int units) { return int((int64_t(units) * m.ppem + _unitsPerEm / 2) / _unitsPerEm); };
    // The line gap beyond what the Windows cell holds already of it.
    const int hheaHeight = _ascent - _descent;
    m.externalLeading = std::max(0, scaled(_lineGap - ((_winAscent + _winDescent) - hheaHeight)));
    m.averageWidth = scaled(_averageWidth);
    m.maxWidth = scaled(_maxAdvance);
    return m;
}

float Font::emPixels(int ppem) const {
    return float(ppem) * float(_ascent - _descent) / float(_unitsPerEm);
}

void Font::setSmoothing(bool on) {
    if (on != _smooth)
        _glyphs.clear();
    _smooth = on;
}

int Font::advance(uint32_t codepoint, float pixels) {
    return int(std::lround(glyph(codepoint, pixels).advance));
}

void Font::fillCentres(const void *vertices, int count, float s, Glyph &g) {
    // The contours flattened into lines, in pixels with y down.
    struct Line {
        float x0;
        float y0;
        float x1;
        float y1;
    };
    std::vector<Line> lines;
    const auto *v = static_cast<const stbtt_vertex *>(vertices);
    float px = 0;
    float py = 0;
    for (int i = 0; i < count; ++i) {
        const float x = float(v[i].x) * s;
        const float y = -float(v[i].y) * s;
        if (v[i].type == STBTT_vline) {
            lines.push_back({px, py, x, y});
        } else if (v[i].type == STBTT_vcurve) {
            const float cx = float(v[i].cx) * s;
            const float cy = -float(v[i].cy) * s;
            constexpr int kSteps = 16;
            float lx = px;
            float ly = py;
            for (int k = 1; k <= kSteps; ++k) {
                const float t = float(k) / kSteps;
                const float u = 1 - t;
                const float nx = u * u * px + 2 * u * t * cx + t * t * x;
                const float ny = u * u * py + 2 * u * t * cy + t * t * y;
                lines.push_back({lx, ly, nx, ny});
                lx = nx;
                ly = ny;
            }
        }
        px = x;
        py = y;
    }
    g.coverage.assign(size_t(g.width) * size_t(g.height), 0);
    auto at = [&g](int column, int row) -> uint8_t & {
        return g.coverage[size_t(row) * size_t(g.width) + size_t(column)];
    };
    // Along each row (or column) of pixel centres, where the outline is
    // inside: from each crossing to the next, a nonzero winding apart.
    std::vector<std::pair<float, int>> crossings;
    auto spans = [&](bool rows, int line, auto &&span) {
        const float c = rows ? float(g.yoff + line) + 0.5f : float(g.xoff + line) + 0.5f;
        crossings.clear();
        for (const Line &l : lines) {
            const float a0 = rows ? l.y0 : l.x0;
            const float a1 = rows ? l.y1 : l.x1;
            const float b0 = rows ? l.x0 : l.y0;
            const float b1 = rows ? l.x1 : l.y1;
            if ((a0 <= c && c < a1) || (a1 <= c && c < a0))
                crossings.emplace_back(b0 + (c - a0) * (b1 - b0) / (a1 - a0), a0 < a1 ? 1 : -1);
        }
        std::sort(crossings.begin(), crossings.end());
        int winding = 0;
        for (size_t k = 0; k + 1 < crossings.size(); ++k) {
            winding += crossings[k].second;
            if (winding)
                span(crossings[k].first, crossings[k + 1].first);
        }
    };
    for (int r = 0; r < g.height; ++r) {
        spans(true, r, [&](float from, float to) {
            const int first = std::max(0, int(std::ceil(from - 0.5f)) - g.xoff);
            const int last = std::min(g.width, int(std::ceil(to - 0.5f)) - g.xoff);
            for (int c = first; c < last; ++c)
                at(c, r) = 255;
        });
    }
    // Dropout control, the TrueType spec's rule 3: a span with no pixel's
    // centre in it, where neither pixel beside it is set, sets the one
    // nearer its middle; so thin stems and the ends of strokes, such as
    // '$''s above and below its 'S', aren't lost.
    for (const bool rows : {true, false}) {
        const int lineCount = rows ? g.height : g.width;
        const int across = rows ? g.width : g.height;
        const int offset = rows ? g.xoff : g.yoff;
        for (int line = 0; line < lineCount; ++line) {
            spans(rows, line, [&](float from, float to) {
                const int before = int(std::floor(from - 0.5f)) - offset; // the centre before `from`
                if (int(std::ceil(from - 0.5f)) < int(std::ceil(to - 0.5f)))
                    return; // a centre is inside
                auto pixel = [&](int i) -> uint8_t * {
                    if (i < 0 || i >= across)
                        return nullptr;
                    return rows ? &at(i, line) : &at(line, i);
                };
                uint8_t *left = pixel(before);
                uint8_t *right = pixel(before + 1);
                if ((left && *left) || (right && *right))
                    return;
                const float middle = (from + to) / 2 - float(offset);
                uint8_t *nearer = middle - float(before) - 0.5f < 0.5f ? left : right;
                if (!nearer)
                    nearer = left ? left : right;
                if (nearer)
                    *nearer = 255;
            });
        }
    }
}

float Font::scale(float pixels) const {
    return _info ? stbtt_ScaleForPixelHeight(&_info->font, pixels) : 0;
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
    render(cp, pixels, g);
    return g;
}

void Font::render(uint32_t cp, float pixels, Glyph &g) {
    if (!_info)
        return;
    if (_hinter && hintedGlyph(cp, pixels, g))
        return;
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
    if (g.width && g.height && !_smooth) {
        stbtt_vertex *shape = nullptr;
        const int n = stbtt_GetCodepointShape(&_info->font, int(cp), &shape);
        fillCentres(shape, n, s, g);
        stbtt_FreeShape(&_info->font, shape);
    } else if (g.width && g.height) {
        g.coverage.resize(size_t(g.width) * size_t(g.height));
        stbtt_MakeCodepointBitmap(&_info->font, g.coverage.data(), g.width, g.height, g.width, s, s, int(cp));
        for (uint8_t &c : g.coverage)
            c = smoothed(c);
    }
}

std::pair<int, int> Font::inkExtent(int ppem) {
    if (auto it = _inkExtents.find(ppem); it != _inkExtents.end())
        return it->second;
    const bool smooth = _smooth;
    _smooth = false;
    const float pixels = emPixels(ppem);
    int above = 0;
    int below = 0;
    for (uint32_t cp = 0x20; cp <= 0xff; ++cp) {
        if (cp == 0x7f)
            cp = 0xa0;
        Glyph g;
        render(cp, pixels, g);
        for (int y = 0; y < g.height; ++y) {
            const auto row = g.coverage.begin() + ptrdiff_t(y) * g.width;
            if (std::any_of(row, row + g.width, [](uint8_t c) { return c != 0; })) {
                above = std::max(above, -(g.yoff + y));
                below = std::max(below, g.yoff + y + 1);
            }
        }
    }
    _smooth = smooth;
    return _inkExtents[ppem] = {above, below};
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
    if (g.width && g.height && !_smooth) {
        fillCentres(v.data(), int(v.size()), 1.0f / 64, g);
    } else if (g.width && g.height) {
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
    return draw(dst, x, y, utf8, pixels, color, alpha, {0, 0, dst.w, dst.h});
}

int Font::draw(Surface &dst, int x, int y, std::string_view utf8, float pixels, Color color, uint8_t alpha, Rect clip) {
    clip.clip({0, 0, dst.w, dst.h});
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
            if (dy < clip.top || dy >= clip.bottom)
                continue;
            uint8_t *row = dst.row(dy);
            for (int c = 0; c < g.width; c++) {
                const int dx = gx + c;
                if (dx < clip.left || dx >= clip.right)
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
