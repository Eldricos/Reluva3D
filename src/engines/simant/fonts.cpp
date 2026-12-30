// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simant/fonts.h"

#include "common/text.h"

#include <algorithm>
#include <map>

namespace reluva::simant {

namespace {

constexpr size_t kHeader = 26;
constexpr uint16_t kHasHeights = 0x0001;

int word(const std::vector<uint8_t> &b, size_t at) {
    return (b[at] << 8) | b[at + 1];
}
int signedWord(const std::vector<uint8_t> &b, size_t at) {
    return int16_t(uint16_t(word(b, at)));
}
void putWord(std::vector<uint8_t> &out, int v) {
    out.push_back(uint8_t(uint16_t(v) >> 8));
    out.push_back(uint8_t(v));
}

} // namespace

Error readMacFont(const std::vector<uint8_t> &bytes, MacFont &out) {
    out = {};
    if (bytes.size() < kHeader)
        return Error::fail("not a Macintosh font: too short");
    out.type = uint16_t(word(bytes, 0));
    out.first = word(bytes, 2);
    out.last = word(bytes, 4);
    out.widMax = word(bytes, 6);
    out.kernMax = signedWord(bytes, 8);
    out.nDescent = signedWord(bytes, 10);
    out.rectWidth = word(bytes, 12);
    out.height = word(bytes, 14);
    out.ascent = word(bytes, 18);
    out.descent = word(bytes, 20);
    out.leading = word(bytes, 22);
    const size_t row = size_t(word(bytes, 24)) * 2;
    if (out.last < out.first || out.last > 255 || out.height == 0)
        return Error::fail("not a Macintosh font: its letters or height");
    // As the game's loader reads them, one after another (7:aa4c).
    const size_t entries = size_t(out.last - out.first) + 3;
    const size_t locations = kHeader + row * size_t(out.height);
    const size_t widths = locations + entries * 2;
    if (widths + entries * 2 > bytes.size())
        return Error::fail("not a Macintosh font: its tables run past its end");
    for (size_t i = 0; i + 1 < entries; ++i) {
        MacGlyph glyph;
        const int ow = word(bytes, widths + i * 2);
        const int left = word(bytes, locations + i * 2);
        const int right = word(bytes, locations + i * 2 + 2);
        if (right < left || size_t(right) > row * 8)
            return Error::fail("not a Macintosh font: a glyph's place in its strike");
        glyph.present = ow != 0xffff;
        if (glyph.present) {
            glyph.offset = ow >> 8;
            glyph.advance = ow & 0xff;
        }
        glyph.width = right - left;
        glyph.pixels.resize(size_t(glyph.width) * size_t(out.height));
        for (int y = 0; y < out.height; ++y)
            for (int x = 0; x < glyph.width; ++x) {
                const size_t bit = size_t(left + x);
                const uint8_t byte = bytes[kHeader + size_t(y) * row + bit / 8];
                glyph.pixels[size_t(y) * size_t(glyph.width) + size_t(x)] = (byte >> (7 - bit % 8)) & 1;
            }
        out.glyphs.push_back(std::move(glyph));
    }
    out.end = uint16_t(word(bytes, widths + (entries - 1) * 2));
    if (const size_t heights = widths + entries * 2; (out.type & kHasHeights) && heights + entries * 2 <= bytes.size())
        out.heightsEnd = uint16_t(word(bytes, heights + (entries - 1) * 2));
    return Error::success();
}

std::vector<uint8_t> writeMacFont(const MacFont &font) {
    int columns = 0;
    for (const MacGlyph &glyph : font.glyphs)
        columns += glyph.width;
    const int rowWords = (columns + 15) / 16;
    const size_t row = size_t(rowWords) * 2;
    const size_t entries = font.glyphs.size() + 1;
    std::vector<uint8_t> out;
    putWord(out, font.type);
    putWord(out, font.first);
    putWord(out, font.last);
    putWord(out, font.widMax);
    putWord(out, font.kernMax);
    putWord(out, font.nDescent);
    putWord(out, font.rectWidth);
    putWord(out, font.height);
    // In words from its own place, to the offset/width table.
    putWord(out, int((kHeader + row * size_t(font.height) + entries * 2 - 16) / 2));
    putWord(out, font.ascent);
    putWord(out, font.descent);
    putWord(out, font.leading);
    putWord(out, rowWords);
    std::vector<uint8_t> strike(row * size_t(font.height));
    int at = 0;
    std::vector<int> locations;
    for (const MacGlyph &glyph : font.glyphs) {
        locations.push_back(at);
        for (int y = 0; y < font.height; ++y)
            for (int x = 0; x < glyph.width; ++x)
                if (glyph.pixels[size_t(y) * size_t(glyph.width) + size_t(x)])
                    strike[size_t(y) * row + size_t(at + x) / 8] |= uint8_t(0x80 >> ((at + x) % 8));
        at += glyph.width;
    }
    locations.push_back(at);
    out.insert(out.end(), strike.begin(), strike.end());
    for (const int location : locations)
        putWord(out, location);
    for (const MacGlyph &glyph : font.glyphs)
        putWord(out, glyph.present ? (glyph.offset << 8) | glyph.advance : 0xffff);
    putWord(out, font.end);
    if (font.type & kHasHeights) {
        // Each glyph's first row with ink and its rows to its last.
        for (const MacGlyph &glyph : font.glyphs) {
            int top = font.height;
            int bottom = -1;
            for (int y = 0; y < font.height; ++y)
                for (int x = 0; x < glyph.width; ++x)
                    if (glyph.pixels[size_t(y) * size_t(glyph.width) + size_t(x)]) {
                        top = std::min(top, y);
                        bottom = y;
                    }
            putWord(out, bottom < 0 ? 0 : (top << 8) | (bottom - top + 1));
        }
        putWord(out, font.heightsEnd);
    }
    return out;
}

std::shared_ptr<BitmapLetters> macFontLetters(const MacFont &font) {
    auto cells = std::make_shared<std::map<uint8_t, BitmapGlyph>>();
    for (int c = font.first; c <= font.last; ++c) {
        const MacGlyph &own = font.glyphs[size_t(c - font.first)];
        if (!own.present)
            continue;
        BitmapGlyph cell{own.advance, font.height, std::vector<uint8_t>(size_t(own.advance) * size_t(font.height))};
        const int left = font.kernMax + own.offset;
        for (int y = 0; y < font.height; ++y)
            for (int x = 0; x < own.width; ++x)
                if (const int to = left + x; to >= 0 && to < own.advance)
                    cell.pixels[size_t(y) * size_t(own.advance) + size_t(to)] =
                        own.pixels[size_t(y) * size_t(own.width) + size_t(x)];
        cells->emplace(uint8_t(c), std::move(cell));
    }
    return std::make_shared<BitmapLetters>(glyphsInCodePage(
        [cells](uint8_t byte) -> const BitmapGlyph * {
            const auto it = cells->find(byte);
            return it == cells->end() ? nullptr : &it->second;
        },
        text::CodePage::kMacRoman));
}

MacFont macFontForText(const MacFont &font, const TextLetters &text) {
    MacFont out = font;
    out.last = 255;
    out.glyphs.assign(256 - size_t(out.first), {});
    out.glyphs.push_back(font.glyphs.back());
    for (int c = out.first; c <= 255; ++c) {
        MacGlyph &glyph = out.glyphs[size_t(c - out.first)];
        const uint32_t letter = text.letter(uint8_t(c));
        if (text::codePageHas(text::CodePage::kMacRoman, letter)) {
            const int own = text::codePageByte(text::CodePage::kMacRoman, letter);
            if (own >= font.first && own <= font.last && font.glyphs[size_t(own - font.first)].present) {
                glyph = font.glyphs[size_t(own - font.first)];
                continue;
            }
        }
        const BitmapGlyph *drawn = text.glyph(uint8_t(c));
        if (!drawn || drawn->width > 255) {
            // A copy, never "missing": the program draws the missing glyph by its index in a byte (7:af4f), and at
            // 256 that is glyph 0, while it measures it rightly (7:acf0), so the line is drawn garbled.
            glyph = font.glyphs.back();
            continue;
        }
        glyph.present = true;
        glyph.offset = -font.kernMax;
        glyph.advance = drawn->width;
        glyph.width = drawn->width;
        glyph.pixels.assign(size_t(drawn->width) * size_t(font.height), 0);
        for (int y = 0; y < std::min(font.height, drawn->height); ++y)
            for (int x = 0; x < drawn->width; ++x)
                glyph.pixels[size_t(y) * size_t(drawn->width) + size_t(x)] =
                    drawn->pixels[size_t(y) * size_t(drawn->width) + size_t(x)] ? 1 : 0;
        out.widMax = std::max(out.widMax, glyph.advance);
        out.rectWidth = std::max(out.rectWidth, glyph.width);
    }
    return out;
}

} // namespace reluva::simant
