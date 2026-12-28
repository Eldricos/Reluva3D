// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// From Microsoft's published description of the font file format (Knowledge
// Base Q65123) and of vector glyphs (the Windows 3.1 Device Driver Adaptation
// Guide).

#include "graphics/windows_font.h"

#include "common/bytes.h"
#include "common/ne.h"
#include "common/text.h"
#include "graphics/shapes.h"

#include <algorithm>

namespace reluva {

namespace {

constexpr uint16_t kVersion1 = 0x100; // Windows 1's, which Windows 3.1's vector fonts keep to
constexpr uint16_t kVersion2 = 0x200;
constexpr uint16_t kVersion3 = 0x300;
constexpr size_t kTable1 = 117;
constexpr size_t kTable2 = 118;
constexpr size_t kTable3 = 148;
constexpr int kMaxHeight = 1024;

} // namespace

Error WindowsFont::load(std::span<const uint8_t> data) {
    *this = WindowsFont{};
    if (data.size() < kTable1)
        return Error::fail("The font is too short for its header");
    const uint8_t *d = data.data();
    const uint16_t version = readLE16(d);
    const uint16_t type = readLE16(d + 66);
    if (version != kVersion1 && version != kVersion2 && version != kVersion3)
        return Error::fail("Not a Windows font");
    const size_t size = readLE32(d + 2);
    if (size < kTable1 || size > data.size())
        return Error::fail("The font is cut short");
    if (type & 4)
        return Error::fail("The font's pictures are in a device's memory, not the file");
    _vector = type & 1;

    Metrics m;
    m.points = readLE16(d + 68);
    m.ascent = readLE16(d + 74);
    m.internalLeading = readLE16(d + 76);
    m.externalLeading = readLE16(d + 78);
    m.italic = d[80];
    m.underline = d[81];
    m.strikeOut = d[82];
    m.weight = readLE16(d + 83);
    m.charset = d[85];
    const int fixedWidth = readLE16(d + 86);
    m.height = readLE16(d + 88);
    m.pitchAndFamily = d[90];
    m.averageWidth = readLE16(d + 91);
    m.maxWidth = readLE16(d + 93);
    m.firstChar = d[95];
    m.lastChar = d[96];
    m.defaultChar = uint8_t(m.firstChar + d[97]); // both are kept from the first character on
    m.breakChar = uint8_t(m.firstChar + d[98]);
    if (m.height <= 0 || m.height > kMaxHeight || m.lastChar < m.firstChar)
        return Error::fail("The font's height or characters make no sense");
    const size_t face = readLE32(d + 105);
    if (face < size) {
        const auto *begin = reinterpret_cast<const char *>(d + face);
        m.face = text::windows1252ToUtf8(std::string(begin, std::find(begin, begin + (size - face), '\0')));
    }

    const size_t bits = readLE32(d + 113);
    const size_t table = version == kVersion1 ? kTable1 : version == kVersion2 ? kTable2 : kTable3;
    const size_t count = size_t(m.lastChar) - m.firstChar + 1;
    // A vector font's entry is its strokes' offset, then its width if widths differ; a bitmap one's
    // the width, then the offset, of 4 bytes since Windows 3.
    const bool fixedVector = _vector && !(m.pitchAndFamily & 1);
    const size_t entry = _vector ? (fixedVector ? 2 : 4) : version == kVersion3 ? 6 : 4;
    if (table + (count + (_vector ? 1 : 0)) * entry > size)
        return Error::fail("The font's character table is cut short");
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *e = d + table + i * entry;
        Glyph g;
        if (_vector) {
            const size_t begin = readLE16(e);
            const size_t end = readLE16(e + entry);
            g.width = fixedVector ? fixedWidth : readLE16(e + 2);
            g.offset = bits + begin;
            g.size = end > begin ? end - begin : 0;
        } else {
            g.width = readLE16(e);
            g.offset = entry == 6 ? readLE32(e + 2) : readLE16(e + 2);
            g.size = size_t(g.width + 7) / 8 * size_t(m.height);
        }
        if (g.offset > size || g.size > size - g.offset)
            return Error::fail("One of the font's characters is past its end");
        _glyphs.push_back(g);
    }
    _wide = m.height > 128 || m.maxWidth > 128;
    _metrics = std::move(m);
    _data.assign(data.begin(), data.begin() + ptrdiff_t(size));
    return Error::success();
}

const WindowsFont::Glyph &WindowsFont::glyph(uint8_t character) const {
    static const Glyph kNone;
    const auto find = [&](uint8_t c) -> const Glyph * {
        const size_t i = size_t(c) - _metrics.firstChar;
        return c >= _metrics.firstChar && i < _glyphs.size() ? &_glyphs[i] : nullptr;
    };
    if (const Glyph *g = find(character))
        return *g;
    const Glyph *g = find(_metrics.defaultChar);
    return g ? *g : kNone;
}

int WindowsFont::width(uint8_t character) const {
    return glyph(character).width;
}

int WindowsFont::width(std::string_view text) const {
    int total = 0;
    for (const char c : text)
        total += width(uint8_t(c));
    return total;
}

bool WindowsFont::pixel(uint8_t character, int x, int y) const {
    const Glyph &g = glyph(character);
    if (_vector || x < 0 || y < 0 || x >= g.width || y >= _metrics.height)
        return false;
    // Kept as columns of bytes, each running down the whole height.
    return _data[g.offset + size_t(x / 8) * size_t(_metrics.height) + size_t(y)] & (0x80 >> (x % 8));
}

std::vector<std::vector<Point>> WindowsFont::strokes(uint8_t character) const {
    std::vector<std::vector<Point>> lines;
    if (!_vector)
        return lines;
    const Glyph &g = glyph(character);
    const size_t unit = _wide ? 2 : 1;
    const int penUp = _wide ? -32768 : -128;
    const auto value = [&](size_t i) {
        const uint8_t *p = _data.data() + g.offset + i * unit;
        return _wide ? int(int16_t(readLE16(p))) : int(int8_t(*p));
    };
    Point at;
    lines.push_back({at});
    const size_t count = g.size / unit;
    for (size_t i = 0; i < count;) {
        const bool lifted = value(i) == penUp;
        i += lifted ? 1 : 0;
        if (i + 2 > count)
            break;
        at.x += value(i);
        at.y += value(i + 1);
        i += 2;
        if (lifted)
            lines.emplace_back();
        lines.back().push_back(at);
    }
    std::erase_if(lines, [](const auto &line) { return line.size() < 2; });
    return lines;
}

template<typename Plot>
int WindowsFont::drawWith(const Surface &surface, int x, int y, std::string_view text, int height,
                          const Plot &plot) const {
    if (_glyphs.empty())
        return x;
    const int cell = _metrics.height;
    if (!_vector) {
        for (const char c : text) {
            const auto character = uint8_t(c);
            const int w = width(character);
            for (int gy = std::max(0, -y); gy < std::min(cell, surface.h - y); ++gy)
                for (int gx = std::max(0, -x); gx < std::min(w, surface.w - x); ++gx)
                    if (pixel(character, gx, gy))
                        plot(x + gx, y + gy);
            x += w;
        }
        return x;
    }
    const int size = height > 0 ? height : cell;
    const auto scaled = [&](int v) { return int((int64_t(v) * size + (v < 0 ? -cell : cell) / 2) / cell); };
    int advance = 0;
    for (const char c : text) {
        shapes::Region region({0, 0, surface.w, surface.h});
        for (auto line : strokes(uint8_t(c))) {
            for (Point &p : line)
                p = {x + scaled(advance + p.x), y + scaled(p.y)};
            shapes::stroke(line, false, 1, shapes::PenStyle::kSolid, region);
            // The outline leaves its last point out; a letter's lines have theirs.
            region.add(line.back().y, line.back().x, line.back().x + 1);
        }
        region.emit([&](int row, int x0, int x1) {
            for (int px = x0; px < x1; ++px)
                plot(px, row);
        });
        advance += width(uint8_t(c));
    }
    return x + scaled(advance);
}

int WindowsFont::draw(Surface &surface, int x, int y, std::string_view text, Color color, int height) const {
    if (surface.format != PixelFormat::kRGBA32)
        return x;
    return drawWith(surface, x, y, text, height, [&](int px, int py) {
        uint8_t *p = surface.row(py) + size_t(px) * 4;
        p[0] = color.r;
        p[1] = color.g;
        p[2] = color.b;
        p[3] = 255;
    });
}

int WindowsFont::draw(Surface &surface, int x, int y, std::string_view text, uint8_t index, int height) const {
    if (surface.format != PixelFormat::kCLUT8)
        return x;
    return drawWith(surface, x, y, text, height, [&](int px, int py) { surface.row(py)[px] = index; });
}

Error readWindowsFonts(const std::vector<uint8_t> &file, std::vector<WindowsFont> &out) {
    out.clear();
    WindowsFont font;
    if (file.size() < 2 || file[0] != 'M' || file[1] != 'Z') {
        if (Error err = font.load(file))
            return err;
        out.push_back(std::move(font));
        return Error::success();
    }
    NeImage image;
    if (Error err = parseNe(file, image))
        return err;
    Error first = Error::fail("The file has no fonts");
    for (const NeImage::Resource &r : image.resources) {
        if (!r.type.is(kResourceFont))
            continue;
        if (Error err = font.load(neResourceData(file, r)))
            first = std::move(err);
        else
            out.push_back(std::move(font));
    }
    return out.empty() ? first : Error::success();
}

} // namespace reluva
