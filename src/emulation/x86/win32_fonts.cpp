// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GDI32's fonts, and the text drawn in them. A font is Reluva's built-in
// bitmap font, whatever its face, unless the program brought that face with
// it in a TrueType file (AddFontResourceA): text is then drawn from that
// file, smoothed, as Windows does. Constants are the Windows SDK's
// (wingdi.h).

#include "emulation/x86/win32.h"
#include "emulation/x86/win32_gdi_era.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"
#include "graphics/font.h"
#include "graphics/truetype.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr const char *kGdi = "GDI32.dll";
constexpr uint32_t kGdiError = 0xffffffffu;
// GetGlyphOutlineA's formats.
constexpr uint32_t kMetrics = 0;
constexpr uint32_t kBitmap = 1;
constexpr uint32_t kGray2 = 4;
constexpr uint32_t kGray8 = 6;

// The built-in font's scale for a font whose cell is `height` pixels high.
int scaleFor(int height) {
    return std::max(1, (height + font::kLineHeight / 2) / font::kLineHeight);
}

// Whether the MAT2 at `at` leaves an outline as it is: 1, 0, 0, 1, as 16.16
// fixed point.
bool isIdentity(const Cpu &c, uint32_t at) {
    if (!c.valid(at, 16))
        return false;
    for (uint32_t i = 0; i < 4; ++i)
        if (c.read32(at + 4 * i) != (i == 0 || i == 3 ? 0x10000u : 0u))
            return false;
    return true;
}

} // namespace

uint32_t Win32Process::makeFont(int32_t height, int weight, const std::string &face) {
    GdiFont f;
    f.height = height == 0 ? 16 : height < 0 ? -height * 5 / 4 : height;
    f.weight = weight;
    f.face = face;
    for (const FontFile &file : _fontFiles) {
        const std::string wanted = text::toLower(face);
        if (wanted != text::toLower(file.font->family()) && wanted != text::toLower(file.font->fullName()))
            continue;
        f.outlines = file.font;
        f.size = height < 0 ? file.font->sizeForEm(float(-height)) : float(f.height);
        f.height = int(std::lround(f.size));
        break;
    }
    const uint32_t handle = _nextGdiObject++;
    _fonts[handle] = std::move(f);
    return handle;
}

const Win32Process::GdiFont &Win32Process::fontOf(const DeviceContext &dc) const {
    static const GdiFont kSystemFont;
    const auto it = _fonts.find(dc.font);
    return it == _fonts.end() ? kSystemFont : it->second;
}

Win32Process::FontSizes Win32Process::fontSizes(const GdiFont &f) {
    if (f.outlines) {
        const int ascent = f.outlines->ascent(f.size);
        const int em = int(std::lround(f.size / f.outlines->sizeForEm(1)));
        return {f.height, ascent, std::max(0, f.height - em)};
    }
    const int scale = scaleFor(f.height);
    return {font::kLineHeight * scale, font::kCapHeight * scale, 0};
}

int Win32Process::textWidth(const DeviceContext &dc, std::string_view text) {
    const GdiFont &f = fontOf(dc);
    int width = int(text.size()) * dc.textExtra;
    if (!f.outlines)
        return width + int(text.size()) * font::kAdvance * scaleFor(f.height);
    for (const char ch : text)
        width += int(std::lround(f.outlines->glyph(text::fromWindows1252(uint8_t(ch)), f.size).advance));
    return width;
}

Win32Process::TextLine Win32Process::textLine(const DeviceContext &dc, std::string_view text) {
    const GdiFont &f = fontOf(dc);
    const FontSizes sizes = fontSizes(f);
    TextLine line;
    line.width = textWidth(dc, text);
    line.height = sizes.height;
    line.ascent = sizes.ascent;
    if (!f.outlines) {
        const int scale = scaleFor(f.height);
        Surface picture;
        picture.create(std::max(1, line.width), line.height, PixelFormat::kRGBA32);
        if (!dc.textExtra)
            font::drawText(picture, 0, 0, text, {255, 255, 255}, scale);
        for (size_t i = 0; dc.textExtra && i < text.size(); ++i)
            font::drawText(picture, int(i) * (font::kAdvance * scale + dc.textExtra), 0, text.substr(i, 1),
                           {255, 255, 255}, scale);
        line.across = picture.w;
        line.cover.resize(size_t(picture.w) * size_t(picture.h));
        for (size_t i = 0; i < line.cover.size(); ++i)
            line.cover[i] = picture.pixels[i * 4 + 3] ? 255 : 0;
        return line;
    }
    // Letters may reach over their places on either side.
    int from = 0;
    int to = line.width;
    const auto eachLetter = [&](const auto &fn) {
        int pen = 0;
        for (const char ch : text) {
            const ttf::Font::Glyph &g = f.outlines->glyph(text::fromWindows1252(uint8_t(ch)), f.size);
            fn(g, pen + g.xoff);
            pen += int(std::lround(g.advance)) + dc.textExtra;
        }
    };
    eachLetter([&](const ttf::Font::Glyph &g, int x) {
        from = std::min(from, x);
        to = std::max(to, x + g.width);
    });
    line.before = -from;
    line.across = to - from;
    line.cover.assign(size_t(line.across) * size_t(line.height), 0);
    eachLetter([&](const ttf::Font::Glyph &g, int x) {
        for (int row = 0; row < g.height; ++row) {
            const int y = line.ascent + g.yoff + row;
            if (y < 0 || y >= line.height)
                continue;
            for (int column = 0; column < g.width; ++column) {
                uint8_t &cover = line.cover[size_t(y * line.across + x - from + column)];
                cover = std::max(cover, g.coverage[size_t(row * g.width + column)]);
            }
        }
    });
    return line;
}

Win32Process::Glyph Win32Process::glyph(uint32_t dc, uint32_t character) {
    const char text = char(character);
    const TextLine line = textLine(deviceContext(dc), {&text, 1});
    Glyph g;
    g.width = line.width;
    g.height = line.height;
    g.descent = line.height - line.ascent;
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x)
            g.set.push_back(line.cover[size_t(y * line.across + line.before + x)] >= 128);
    return g;
}

void Win32Process::addFontStandIns() {
    // CreateFontA(height, width, escapement, orientation, weight, italic,
    // underline, strike out, charset, precision, clip precision, quality,
    // pitch and family, face): a negative height is the characters', a
    // positive one the cell's; 0 is a default.
    stdcall(kGdi, "CreateFontA", 14, [this](Cpu &c) {
        return makeFont(int32_t(c.arg(0)), int(c.arg(4)), c.arg(13) ? c.string(c.arg(13)) : std::string());
    });
    // AddFontResourceA(path): the fonts added, 0 if none could be.
    stdcall(kGdi, "AddFontResourceA", 1, [this](Cpu &c) {
        const std::string path = fullPath(c.string(c.arg(0)));
        const auto host = mapPath ? mapPath(path, false) : std::nullopt;
        std::vector<uint8_t> file;
        const auto font = std::make_shared<ttf::Font>();
        if (!host || !readFile(*host, file) || font->load(std::move(file)))
            return 0u;
        _fontFiles.push_back({text::toLower(path), font});
        return 1u;
    });
    // RemoveFontResourceA(path): one that's in use is kept by the fonts made of it.
    stdcall(kGdi, "RemoveFontResourceA", 1, [this](Cpu &c) {
        const std::string path = text::toLower(fullPath(c.string(c.arg(0))));
        const auto found =
            std::find_if(_fontFiles.begin(), _fontFiles.end(), [&](const FontFile &file) { return file.path == path; });
        if (found == _fontFiles.end())
            return 0u;
        _fontFiles.erase(found);
        return 1u;
    });
    stdcall(kGdi, "SetTextCharacterExtra", 2,
            [this](Cpu &c) { return uint32_t(std::exchange(deviceContext(c.arg(0)).textExtra, int32_t(c.arg(1)))); });
    stdcall(kGdi, "GetTextCharacterExtra", 1, [this](Cpu &c) { return uint32_t(deviceContext(c.arg(0)).textExtra); });
    // GetGlyphOutlineA(dc, character, format, GLYPHMETRICS*, size, buffer,
    // MAT2*): the bytes the picture takes, which are written if there's a
    // buffer. Only a TrueType font has outlines; they're neither turned nor
    // given as curves.
    stdcall(kGdi, "GetGlyphOutlineA", 7, [this](Cpu &c) {
        const GdiFont &f = fontOf(deviceContext(c.arg(0)));
        const uint32_t format = c.arg(2);
        const uint32_t metrics = c.arg(3);
        if (!f.outlines || !c.valid(metrics, 20) || !isIdentity(c, c.arg(6)) ||
            (format != kMetrics && format != kBitmap && (format < kGray2 || format > kGray8)))
            return kGdiError;
        const ttf::Font::Glyph &g = f.outlines->glyph(text::fromWindows1252(uint8_t(c.arg(1))), f.size);
        // Its box, where its top left is from the pen (up is positive), and
        // how far the pen goes on, right and down.
        c.write32(metrics, uint32_t(g.width));
        c.write32(metrics + 4, uint32_t(g.height));
        c.write32(metrics + 8, uint32_t(g.xoff));
        c.write32(metrics + 12, uint32_t(-g.yoff));
        c.write16(metrics + 16, uint16_t(int16_t(std::lround(g.advance))));
        c.write16(metrics + 18, 0);
        if (format == kMetrics)
            return 0u;
        // Rows of whole double words, the top one first: of bits, or of
        // bytes from 0 to 4, 16 or 64.
        const uint32_t pitch = format == kBitmap ? uint32_t(g.width + 31) / 32 * 4 : uint32_t(g.width + 3) / 4 * 4;
        const uint32_t size = pitch * uint32_t(g.height);
        const uint32_t out = c.arg(5);
        if (!out || !c.arg(4))
            return size;
        if (c.arg(4) < size || !c.valid(out, size))
            return kGdiError;
        const uint32_t most = format == kGray8 ? 64 : format == kGray2 ? 4 : 16;
        for (uint32_t i = 0; i < size; ++i)
            c.write8(out + i, 0);
        for (uint32_t y = 0; y < uint32_t(g.height); ++y)
            for (uint32_t x = 0; x < uint32_t(g.width); ++x) {
                const uint32_t cover = g.coverage[y * uint32_t(g.width) + x];
                const uint32_t at = out + y * pitch + (format == kBitmap ? x / 8 : x);
                if (format != kBitmap)
                    c.write8(at, uint8_t((cover * most + 127) / 255));
                else if (cover >= 128)
                    c.write8(at, uint8_t(c.read8(at) | 0x80 >> (x & 7)));
            }
        return size;
    });
}

} // namespace reluva::x86
