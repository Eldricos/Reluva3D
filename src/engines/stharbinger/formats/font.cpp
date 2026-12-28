// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stharbinger/formats/font.h"

#include "common/text.h"

#include <algorithm>
#include <map>

namespace reluva::stharbinger {

bool Font::load(SeekableReadStream &stream, std::string_view otherShapes, const FontLettering &lettering) {
    _glyphs.clear();
    _letters.reset();
    _text = {};
    int count = stream.readUint16LE();
    if (stream.err() || count <= 0 || count > 224)
        return false;
    int tallest = 0;
    for (int i = 0; i < count; i++) {
        const int height = stream.readByte();
        const int width = stream.readByte();
        const int length = stream.readByte();
        std::vector<uint8_t> bits(size_t(length), 0);
        if (length && stream.read(bits.data(), uint32_t(length)) != uint32_t(length)) {
            _glyphs.clear();
            return false;
        }
        // Its rows' bits, cut at its advance: no glyph of the game's has ink
        // past it, and a letter built of it is that wide.
        const int pitch = height ? length / height : 0;
        BitmapGlyph g{width, height, std::vector<uint8_t>(size_t(width) * size_t(height), 0)};
        for (int r = 0; r < height; r++)
            for (int c = 0; c < width && c < pitch * 8; c++)
                if (bits[size_t(r * pitch + c / 8)] & (0x80 >> (c % 8)))
                    g.pixels[size_t(r * width + c)] = 1;
        tallest = std::max(tallest, height);
        _glyphs.push_back(std::move(g));
    }
    _raised = std::max(3, (tallest + 1) / 2);
    auto raisedGlyphs = std::make_shared<std::map<uint8_t, BitmapGlyph>>();
    for (size_t i = 0; i < _glyphs.size(); i++) {
        const char c = char(0x20 + i);
        if (otherShapes.find(c) != std::string_view::npos)
            continue;
        const BitmapGlyph &own = _glyphs[i];
        BitmapGlyph g{own.width, own.height + _raised, std::vector<uint8_t>(size_t(_raised) * size_t(own.width), 0)};
        g.pixels.insert(g.pixels.end(), own.pixels.begin(), own.pixels.end());
        raisedGlyphs->emplace(uint8_t(c), std::move(g));
    }
    _letters = std::make_shared<BitmapLetters>(lettering.glyphs([raisedGlyphs](uint8_t byte) -> const BitmapGlyph * {
        const auto it = raisedGlyphs->find(byte);
        return it == raisedGlyphs->end() ? nullptr : &it->second;
    }));
    _text = lettering.textLetters(_letters);
    _fontCodePage = lettering.font;
    _byByte = lettering.text == lettering.font;
    return true;
}

Font::Drawn Font::getGlyph(char c) const {
    if (_glyphs.empty())
        return {};
    // The letter's glyph at its byte in the font's code page.
    const uint32_t letter = _text.letter(uint8_t(c));
    const int at = _byByte                                    ? int(uint8_t(c))
                   : text::codePageHas(_fontCodePage, letter) ? int(text::codePageByte(_fontCodePage, letter))
                                                              : -1;
    const int index = at - 0x20;
    if (index >= 0 && index < int(_glyphs.size()))
        return {&_glyphs[size_t(index)], 0};
    if (uint8_t(c) >= 0x80 || !_byByte)
        if (const BitmapGlyph *built = _text.glyph(uint8_t(c)))
            return {built, _raised};
    return {&_glyphs[0], 0};
}

int Font::getStringWidth(const std::string &text) const {
    int w = 0;
    for (char c : text)
        if (const Drawn d = getGlyph(c); d.glyph)
            w += d.glyph->width;
    return w;
}

int Font::inkAbove(const std::string &text) const {
    int above = 0;
    for (char c : text) {
        const Drawn d = getGlyph(c);
        if (!d.glyph || d.raised <= 0)
            continue;
        const BitmapGlyph &g = *d.glyph;
        for (int r = 0; r < d.raised && r < g.height; r++)
            if (std::any_of(g.pixels.begin() + r * g.width, g.pixels.begin() + (r + 1) * g.width,
                            [](uint8_t p) { return p != 0; })) {
                above = std::max(above, d.raised - r);
                break;
            }
    }
    return above;
}

void Font::drawGlyph(Surface &dst, int x, int y, const BitmapGlyph &g, uint8_t color, bool shadow) {
    for (int r = 0; r < g.height; r++) {
        for (int c = 0; c < g.width; c++) {
            if (!g.pixels[size_t(r * g.width + c)])
                continue;
            // The shadow covers the pixels right, below and diagonally below.
            static const int kOffsets[3][2] = {{1, 0}, {0, 1}, {1, 1}};
            int n = shadow ? 3 : 1;
            for (int k = 0; k < n; k++) {
                int px = x + c + (shadow ? kOffsets[k][0] : 0);
                int py = y + r + (shadow ? kOffsets[k][1] : 0);
                if (px >= 0 && py >= 0 && px < dst.w && py < dst.h)
                    *draw::at(dst, px, py) = color;
            }
        }
    }
}

void Font::drawString(Surface &dst, int x, int y, const std::string &text, uint8_t color, uint8_t shadow) const {
    // Shadows first, so every character's pixels end up on top.
    for (int pass = 0; pass < 2; pass++) {
        int cx = x;
        for (char ch : text) {
            const Drawn d = getGlyph(ch);
            if (!d.glyph)
                return;
            drawGlyph(dst, cx, y - d.raised, *d.glyph, pass == 0 ? shadow : color, pass == 0);
            cx += d.glyph->width;
        }
    }
}

} // namespace reluva::stharbinger
