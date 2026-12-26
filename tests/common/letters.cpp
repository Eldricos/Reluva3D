// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Letters a font lacks, made of those it has (T8): what a letter is made
// of, and a bitmap font's built of its own glyphs.
//
//   reluva-tests common.unit.letters

#include "common/letters.h"
#include "graphics/bitmap_letters.h"

#include "tests/support/content_fixture.h"

#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::test;

namespace {

// A glyph drawn as rows: '.' clear, a digit that value.
BitmapGlyph drawn(const std::vector<std::string> &rows) {
    BitmapGlyph g{int(rows.front().size()), int(rows.size()), {}};
    for (const std::string &row : rows)
        for (char c : row)
            g.pixels.push_back(c == '.' ? 0 : uint8_t(c - '0'));
    return g;
}

std::vector<std::string> rowsOf(const BitmapGlyph *g) {
    std::vector<std::string> out;
    if (!g)
        return out;
    for (int y = 0; y < g->height; y++) {
        std::string row;
        for (int x = 0; x < g->width; x++) {
            const uint8_t p = g->pixels[size_t(y) * size_t(g->width) + size_t(x)];
            row += p ? char('0' + p) : '.';
        }
        out.push_back(row);
    }
    return out;
}

using Font = std::map<uint32_t, BitmapGlyph>;

BitmapLetters lettersOf(const Font &font) {
    return BitmapLetters([&font](uint32_t c) {
        const auto it = font.find(c);
        return it == font.end() ? nullptr : &it->second;
    });
}

const std::vector<std::string> kE = {".....", ".....", ".....", ".111.", "1...1", "11111", "1....", ".1111"};
const std::vector<std::string> kO = {".....", ".....", ".....", ".111.", "1...1", "1...1", "1...1", ".111."};

void testParts() {
    const LetterParts *e = letterParts(0xe9); // é
    CHECK(e && e->base == 'e' && e->accent == kAcuteAccent && e->place == AccentPlace::kAbove);
    const LetterParts *i = letterParts(0xef); // ï
    CHECK(i && i->base == kDotlessI && i->accent == kDiaeresisAccent);
    const LetterParts *capital = letterParts(0xc5); // Å
    CHECK(capital && capital->base == 'A' && capital->accent == kRingAccent);
    const LetterParts *y = letterParts(0xff); // ÿ
    CHECK(y && y->base == 'y' && y->accent == kDiaeresisAccent);
    const LetterParts *c = letterParts(0x10d); // č
    CHECK(c && c->base == 'c' && c->accent == kCaronAccent);
    const LetterParts *d = letterParts(0x10f); // ď
    CHECK(d && d->base == 'd' && d->accent == kApostropheAccent && d->place == AccentPlace::kAfter);
    const LetterParts *a = letterParts(0x105); // ą
    CHECK(a && a->base == 'a' && a->place == AccentPlace::kOgonek);
    // Not made of parts: a stroke, a ligature, no accent, Latin-1's ×.
    for (const uint32_t none : {0x142u, 0xe6u, 0xf8u, uint32_t('e'), 0xd7u, 0x180u})
        CHECK(!letterParts(none));
}

// An accent from a letter with it, taken from above its base letter's top:
// a capital's for a capital, a small letter's for a small one, in the
// font's own colours.
void testFromLetters() {
    const Font font = {
        {'e', drawn(kE)},
        {0xe9, drawn({"...2.", "..2..", ".....", ".111.", "1...1", "11111", "1....", ".1111"})},
        {'o', drawn(kO)},
        {'A', drawn({".....", ".....", "..1..", ".1.1.", "1...1", "11111", "1...1", "1...1"})},
        {0xc1, drawn({"..66.", ".....", "..1..", ".1.1.", "1...1", "11111", "1...1", "1...1"})},
        {'O', drawn({".....", ".....", ".111.", "1...1", "1...1", "1...1", "1...1", ".111."})},
    };
    const BitmapLetters letters = lettersOf(font);
    CHECK(!letters.builds('e') && !letters.builds(0xe9) && letters.builds(0xf3));
    CHECK((rowsOf(letters.glyph(0xf3)) ==
           std::vector<std::string>{"..2..", ".2...", ".....", ".111.", "1...1", "1...1", "1...1", ".111."}));
    CHECK((rowsOf(letters.glyph(0xd3)) ==
           std::vector<std::string>{".66..", ".....", ".111.", "1...1", "1...1", "1...1", "1...1", ".111."}));
    // Kept, once built.
    CHECK(letters.glyph(0xf3) == letters.glyph(0xf3));
    // No base letter: none.
    CHECK(!letters.has(0xfa) && !letters.has(0x142));
}

// A font of ASCII only: its marks for accents, turned or doubled where
// it has none like them, an i's dot taken off, an apostrophe after.
void testFromMarks() {
    const Font font = {
        {'e', drawn(kE)},
        {'o', drawn(kO)},
        {'c', drawn({"....", "....", "....", ".11.", "1...", "1...", "1...", ".11."})},
        {'i', drawn({".1.", "...", "...", ".1.", ".1.", ".1.", ".1.", ".1."})},
        {'l', drawn({".1.", ".1.", ".1.", ".1.", ".1.", ".1.", ".1.", ".1."})},
        {'E', drawn({"1111", "1...", "1...", "111.", "1...", "1...", "1...", "1111"})},
        {'\'', drawn({".3.", ".3.", "...", "...", "...", "...", "...", "..."})},
        {'^', drawn({".4.", "4.4", "...", "...", "...", "...", "...", "..."})},
        {'"', drawn({"5.5", "...", "...", "...", "...", "...", "...", "..."})},
    };
    const auto letters = std::make_shared<BitmapLetters>(lettersOf(font));
    CHECK((rowsOf(letters->glyph(0xe9)) ==
           std::vector<std::string>{"..3..", "..3..", ".....", ".111.", "1...1", "11111", "1....", ".1111"}));
    // č: the circumflex turned over.
    CHECK((rowsOf(letters->glyph(0x10d)) ==
           std::vector<std::string>{"4.4.", ".4..", "....", ".11.", "1...", "1...", "1...", ".11."}));
    // ő: two acutes.
    CHECK((rowsOf(letters->glyph(0x151)) ==
           std::vector<std::string>{".3.3.", ".3.3.", ".....", ".111.", "1...1", "1...1", "1...1", ".111."}));
    // ï: the dotless i's, its dot gone.
    CHECK((rowsOf(letters->glyph(0xef)) ==
           std::vector<std::string>{"...", "5.5", "...", ".1.", ".1.", ".1.", ".1.", ".1."}));
    // ľ: wider by the apostrophe and a column.
    CHECK((rowsOf(letters->glyph(0x13e)) ==
           std::vector<std::string>{".1.3.", ".1.3.", ".1...", ".1...", ".1...", ".1...", ".1...", ".1..."}));
    // É: no room over the capital, so over its top.
    CHECK((rowsOf(letters->glyph(0xc9)) ==
           std::vector<std::string>{"1311", "13..", "1...", "111.", "1...", "1...", "1...", "1111"}));
    // ą: no ogonek, no cedilla, no comma; ł isn't made of parts.
    CHECK(!letters->has(0x105) && !letters->has(0x142));
    // In the game's code page as well: č is built, but not in Windows-1252.
    const auto ascii = bitmapFontLetters(letters, text::CodePage::kAscii, text::CodePage::kWindows1252);
    const auto western = bitmapFontLetters(letters, text::CodePage::kWindows1252, text::CodePage::kWindows1252);
    CHECK(ascii('e') && !ascii(0xe9) && western(0xe9) && western(0xc9));
    CHECK(letters->has(0x10d) && !western(0x10d));
    CHECK(!western(0xfa)); // ú: no u
    // A Cyrillic pack's text in this Windows-1252 font: Е's byte (0xC5)
    // would draw Å, and É has no byte in Windows-1251.
    const auto cyrillic = bitmapFontLetters(letters, text::CodePage::kWindows1251, text::CodePage::kWindows1252);
    CHECK(cyrillic('e') && !cyrillic(0x415) && !cyrillic(0xc9) && !cyrillic(0xc5));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.letters",
                                        {
                                            {"parts", [](const std::filesystem::path &) { testParts(); }},
                                            {"from letters", [](const std::filesystem::path &) { testFromLetters(); }},
                                            {"from marks", [](const std::filesystem::path &) { testFromMarks(); }},
                                        });
