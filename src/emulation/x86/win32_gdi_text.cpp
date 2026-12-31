// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The typefaces GDI's text calls measure and draw in: Reluva's bitmap font,
// or on a Japanese PC the stand-in for MS Gothic
// (docs/common/x86/windows.md).

#include "emulation/x86/win32.h"

#include "common/code_page.h"
#include "graphics/font.h"
#include "graphics/standard_fonts.h"
#include "graphics/truetype.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace reluva::x86 {

namespace {

// The bitmap font's scale for a font whose cell is `height` pixels high.
int scaleFor(int height) {
    return std::max(1, (height + font::kLineHeight / 2) / font::kLineHeight);
}

} // namespace

int Win32Process::cellHeight(int asked) const {
    if (asked == 0)
        return 16;
    if (asked > 0)
        return asked;
    // MS Gothic's cell is its characters' em, with nothing above it.
    return japanese() ? -asked : -asked * 5 / 4;
}

int Win32Process::characterHeight(const GdiFont &font) const {
    return japanese() ? font.height : font.height * 4 / 5;
}

Win32Process::GdiFont Win32Process::fontOf(const DeviceContext &dc) const {
    const auto found = _fonts.find(dc.font);
    return found == _fonts.end() ? GdiFont() : found->second;
}

ttf::Font &Win32Process::japaneseFont() {
    if (!_japaneseFont) {
        _japaneseFont = std::make_shared<ttf::Font>();
        (void)ttf::loadStandardFont(ttf::StandardFont::kMsGothic, *_japaneseFont); // built in, so it loads
    }
    return *_japaneseFont;
}

Win32Process::FontMetrics Win32Process::fontMetrics(const DeviceContext &dc) {
    const int height = fontOf(dc).height;
    if (japanese()) {
        const int ascent = japaneseFont().ascent(float(height));
        return {height, ascent, height - ascent, japaneseFont().width("x", float(height)), height};
    }
    const int scale = scaleFor(height);
    return {font::kLineHeight * scale, font::kCapHeight * scale, (font::kLineHeight - font::kCapHeight) * scale,
            font::kAdvance * scale, font::kAdvance * scale};
}

int Win32Process::textWidth(const DeviceContext &dc, std::string_view text) {
    const int height = fontOf(dc).height;
    if (japanese())
        return japaneseFont().width(text::toUtf8(codePage(), text), float(height));
    return int(text.size()) * font::kAdvance * scaleFor(height);
}

Surface Win32Process::textPixels(const DeviceContext &dc, std::string_view text) {
    constexpr Color kWhite = {255, 255, 255};
    Surface out;
    out.create(std::max(1, textWidth(dc, text)), fontMetrics(dc).height, PixelFormat::kRGBA32);
    const int height = fontOf(dc).height;
    if (japanese())
        japaneseFont().drawUnsmoothed(out, 0, 0, text::toUtf8(codePage(), text), float(height), kWhite);
    else
        font::drawText(out, 0, 0, text, kWhite, scaleFor(height));
    return out;
}

std::string Win32Process::characterText(uint32_t code) {
    if (code > 0xff)
        return {char(code >> 8), char(code)};
    return {char(code)};
}

Win32Process::GlyphPicture Win32Process::glyphPicture(const DeviceContext &dc, uint32_t character) {
    if (japanese()) {
        const std::string text = characterText(character);
        size_t at = 0;
        const uint32_t codePoint = text::nextCharacter(codePage(), text, at);
        ttf::Font::Glyph g = japaneseFont().shape(codePoint, float(fontOf(dc).height));
        return {g.width, g.height, g.xoff, -g.yoff, int(std::lround(g.advance)), std::move(g.coverage)};
    }
    // The bitmap font's, its whole cell.
    const Surface cell = textPixels(dc, characterText(character & 0xff));
    const FontMetrics m = fontMetrics(dc);
    GlyphPicture g;
    g.width = cell.w;
    g.height = cell.h;
    g.top = m.ascent;
    g.advance = cell.w;
    for (int y = 0; y < cell.h; ++y)
        for (int x = 0; x < cell.w; ++x)
            g.coverage.push_back(cell.row(y)[x * 4 + 3]);
    return g;
}

Win32Process::Glyph Win32Process::glyph(uint32_t dc, uint32_t character) {
    const DeviceContext &d = deviceContext(dc);
    const Surface cell = textPixels(d, characterText(japanese() ? character : character & 0xff));
    Glyph g;
    g.width = cell.w;
    g.height = cell.h;
    g.descent = fontMetrics(d).descent;
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x)
            g.set.push_back(cell.row(y)[x * 4 + 3] != 0);
    return g;
}

} // namespace reluva::x86
