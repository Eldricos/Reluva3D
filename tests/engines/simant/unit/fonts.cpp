// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimAnt's fonts (T50): a Macintosh font file read and written again as
// it was, its letters by code point, and the font written with a pack's
// letters at its code page's bytes.
//
//   reluva-tests simant.unit.fonts

#include "engines/simant/fonts.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

using namespace reluva;
using namespace reluva::simant;

namespace {

// A glyph `width` columns of ink in rows 1 to 3 of 5, from the pen.
MacGlyph bar(int width, int advance) {
    MacGlyph glyph{true, 1, advance, width, std::vector<uint8_t>(size_t(width) * 5)};
    for (int y = 1; y <= 3; ++y)
        for (int x = 0; x < width; ++x)
            glyph.pixels[size_t(y) * size_t(width) + size_t(x)] = 1;
    return glyph;
}

// A font of 'A' to 0x8e, Mac Roman's é: a bar for each, the rest missing.
MacFont font() {
    MacFont out;
    out.type = 0x9001;
    out.first = 0x41;
    out.last = 0x8e;
    out.widMax = 4;
    out.kernMax = -1;
    out.rectWidth = 3;
    out.height = 5;
    out.ascent = 4;
    out.descent = 1;
    for (int c = out.first; c <= out.last; ++c)
        out.glyphs.push_back(c == 0x41 || c == 0x65 || c == 0x8e ? bar(c == 0x8e ? 2 : 3, 4) : MacGlyph{});
    out.glyphs.push_back(bar(1, 2));
    return out;
}

void testWritten(const std::filesystem::path &) {
    const MacFont own = font();
    const std::vector<uint8_t> bytes = writeMacFont(own);
    MacFont read;
    CHECK(!readMacFont(bytes, read));
    CHECK(read == own);
    CHECK(writeMacFont(read) == bytes);
    // The tables as the game's loader reads them: header, strike, then 2 bytes an entry.
    const size_t entries = size_t(own.last - own.first) + 3;
    const size_t row = size_t((bytes[24] << 8) | bytes[25]) * 2;
    CHECK(bytes.size() == 26 + row * 5 + entries * 2 * 3);
    CHECK(readMacFont({bytes.begin(), bytes.begin() + 40}, read));
}

void testLetters(const std::filesystem::path &) {
    const std::shared_ptr<BitmapLetters> letters = macFontLetters(font());
    // é at Mac Roman's byte; its cell the pen's advance, its image a column in, past kernMax.
    const BitmapGlyph *e = letters->glyph(0xe9);
    CHECK(e && e->width == 4 && e->height == 5);
    CHECK(e && e->pixels[0] == 0 && e->pixels[4] == 1 && e->pixels[5] == 1 && e->pixels[6] == 0);
    CHECK(letters->has('A') && !letters->has('B'));
}

void testForText(const std::filesystem::path &) {
    const MacFont own = font();
    const TextLetters text(macFontLetters(own), text::CodePage::kWindows1252);
    const MacFont written = macFontForText(own, text);
    CHECK(written.last == 255 && written.glyphs.size() == size_t(256 - 0x41 + 1));
    // Windows-1252's é is Mac Roman's, as it was; ASCII stays.
    CHECK(written.glyphs[0xe9 - 0x41] == own.glyphs[0x8e - 0x41]);
    CHECK(written.glyphs[0] == own.glyphs[0]);
    // A letter neither has nor builds draws the missing glyph, as a glyph of its own; that one is kept.
    CHECK(written.glyphs[0xfe - 0x41] == own.glyphs.back() && written.glyphs[0xfe - 0x41].present);
    CHECK(written.glyphs.back() == own.glyphs.back());
    MacFont read;
    CHECK(!readMacFont(writeMacFont(written), read) && read == written);
}

} // namespace

static const test::Suite kSuite("simant.unit.fonts",
                                {{"written", testWritten}, {"letters", testLetters}, {"for text", testForText}});
