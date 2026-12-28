// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Letters a font lacks, made of those it has (T8): what a letter is made
// of, and a bitmap font's built of its own glyphs; and made of a pack's
// TrueType font to a bitmap font's measure (T23); a game's text drawn in
// its pack's code page, with letters made of its font.ttf (T24).
//
//   reluva-tests common.unit.letters

#include "common/archive.h"
#include "common/letters.h"
#include "common/text.h"
#include "common/translation_files.h"
#include "graphics/bitmap_letters.h"
#include "graphics/made_letters.h"
#include "graphics/text_letters.h"
#include "graphics/truetype.h"

#include "tests/support/content_fixture.h"
#include "tests/support/truetype_writer.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::test;

namespace {

// Files in memory, by normalized name.
class Files : public Archive {
public:
    explicit Files(std::map<std::string, std::string> files) : _files(std::move(files)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, data] : _files)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return _files.count(normalizeArchiveName(name)) != 0; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto found = _files.find(normalizeArchiveName(name));
        if (found == _files.end())
            return Error::fail("no " + std::string(name));
        out.assign(found->second.begin(), found->second.end());
        return Error::success();
    }
    std::string describe() const override { return "test files"; }

private:
    std::map<std::string, std::string> _files;
};

// A filled box, in font units.
TestGlyph box(int x0, int y0, int x1, int y1, int advance) {
    return {{{x0, y0}, {x0, y1}, {x1, y1}, {x1, y0}}, {3}, {}, advance};
}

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

BitmapLetters::Glyphs glyphsOf(const Font &font) {
    return [&font](uint32_t c) -> const BitmapGlyph * {
        const auto it = font.find(c);
        return it == font.end() ? nullptr : &it->second;
    };
}

BitmapLetters lettersOf(const Font &font) {
    return BitmapLetters(glyphsOf(font));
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
    // Cyrillic's (T23): Ё of Е, Й of И with a breve, ї of a dotless i.
    const LetterParts *yo = letterParts(0x401);
    CHECK(yo && yo->base == 0x415 && yo->accent == kDiaeresisAccent && yo->place == AccentPlace::kAbove);
    const LetterParts *yoSmall = letterParts(0x451);
    CHECK(yoSmall && yoSmall->base == 0x435 && yoSmall->accent == kDiaeresisAccent);
    const LetterParts *shortI = letterParts(0x439);
    CHECK(shortI && shortI->base == 0x438 && shortI->accent == kBreveAccent);
    CHECK(letterParts(0x419) && letterParts(0x419)->base == 0x418);
    const LetterParts *yi = letterParts(0x457);
    CHECK(yi && yi->base == kDotlessI && yi->accent == kDiaeresisAccent);
    CHECK(letterParts(0x45e) && letterParts(0x45e)->base == 0x443 && letterParts(0x45e)->accent == kBreveAccent);
    CHECK(letterParts(0x453) && letterParts(0x453)->base == 0x433 && letterParts(0x453)->accent == kAcuteAccent);
    // Greek's: a capital's tonos before it, a small letter's over it.
    const LetterParts *alpha = letterParts(0x386);
    CHECK(alpha && alpha->base == 0x391 && alpha->accent == kTonosAccent && alpha->place == AccentPlace::kBefore);
    const LetterParts *alphaSmall = letterParts(0x3ac);
    CHECK(alphaSmall && alphaSmall->base == 0x3b1 && alphaSmall->accent == kTonosAccent &&
          alphaSmall->place == AccentPlace::kAbove);
    CHECK(letterParts(0x3ce) && letterParts(0x3ce)->base == 0x3c9);
    CHECK(letterParts(0x3aa) && letterParts(0x3aa)->base == 0x399 && letterParts(0x3aa)->accent == kDiaeresisAccent);
    CHECK(letterParts(0x3b0) && letterParts(0x3b0)->accent == kDialytikaTonosAccent);
    // Not made of parts: Я, ς, Ђ (a stroke), Greek's own Α.
    for (const uint32_t none : {0x42fu, 0x3c2u, 0x402u, 0x391u, 0x385u})
        CHECK(!letterParts(none));
}

// Cyrillic's and Greek's letters built (T23): й of и and a spacing breve,
// Ά with the tonos before it, ά with an acute where there's no tonos.
void testOtherScripts() {
    const Font font = {
        {0x438, drawn({".....", ".....", ".....", "1...1", "1..11", "1.1.1", "11..1", "1...1"})},
        {0x2d8, drawn({"4..4", ".44.", "....", "....", "....", "....", "....", "...."})},
        {0x391, drawn({"..1..", ".1.1.", "1...1", "11111", "1...1", "1...1", "1...1", "1...1"})},
        {0x384, drawn({"3", "3", ".", ".", ".", ".", ".", "."})},
    };
    const auto letters = std::make_shared<BitmapLetters>(lettersOf(font));
    CHECK((rowsOf(letters->glyph(0x439)) ==
           std::vector<std::string>{"4..4.", ".44..", ".....", "1...1", "1..11", "1.1.1", "11..1", "1...1"}));
    CHECK((rowsOf(letters->glyph(0x386)) == std::vector<std::string>{"3...1..", "3..1.1.", "..1...1", "..11111",
                                                                     "..1...1", "..1...1", "..1...1", "..1...1"}));
    CHECK(!letters->has(0x419)); // no И
    const Font acute = {
        {0x3b1, drawn({".....", ".....", ".....", ".11.1", "1..1.", "1..1.", "1..1.", ".11.1"})},
        {0xb4, drawn({"..5", ".5.", "...", "...", "...", "...", "...", "..."})},
    };
    const auto greek = std::make_shared<BitmapLetters>(lettersOf(acute));
    CHECK((rowsOf(greek->glyph(0x3ac)) ==
           std::vector<std::string>{"..5..", ".5...", ".....", ".11.1", "1..1.", "1..1.", "1..1.", ".11.1"}));

    // A font whose bytes are Windows-1251's: 0xC9 is Й, not É.
    const BitmapGlyph shown = drawn({"1"});
    const auto byByte = [&shown](uint8_t b) { return b == 0xc9 ? &shown : nullptr; };
    const auto cyrillic = glyphsInCodePage(byByte, text::CodePage::kWindows1251);
    const auto western = glyphsInCodePage(byByte, text::CodePage::kWindows1252);
    CHECK(cyrillic(0x419) == &shown && !cyrillic(0xc9) && western(0xc9) == &shown && !western(0x419));
}

// A bitmap font measured, and a TrueType font's letters made to it (T23).
// Croatian's Đ drawn as the font's Ð, the same shape (T34); without Ð,
// none, as there's no D with a bar of parts.
void testDWithStroke() {
    const std::vector<std::string> eth = {"1111.", ".1..1", "111.1", ".1..1", "1111."};
    const Font font = {{0x00d0, drawn(eth)}, {'D', drawn({"111.", "1..1", "1..1", "1..1", "111."})}};
    const BitmapLetters letters = lettersOf(font);
    CHECK(letters.builds(0x0110) && rowsOf(letters.glyph(0x0110)) == eth);
    CHECK(!letters.has(0x0111)); // đ: a stroke, not parts
    const Font noEth = {{'D', drawn({"111.", "1..1", "1..1", "1..1", "111."})}};
    CHECK(!lettersOf(noEth).has(0x0110));
}

void testMade() {
    // H: ink in rows 2 to 9, a column clear before it and two after; its
    // rows 2 to 5 of 7s, 6 to 9 of 9s.
    const std::vector<std::string> h = {".......", ".......", ".7..7..", ".7..7..", ".7777..", ".7..7..",
                                        ".9..9..", ".9..9..", ".9..9..", ".9..9..", ".......", "......."};
    const std::vector<std::string> x = {".......", ".......", ".......", ".......", ".......", ".......",
                                        ".9..9..", "..99...", "..99...", ".9..9..", ".......", "......."};
    const Font font = {{'H', drawn(h)}, {'x', drawn(x)}};
    const auto measure = measureBitmapFont(glyphsOf(font), 0);
    CHECK(measure && measure->height == 12 && measure->baseline == 9 && measure->capitals == 8);
    CHECK(measure && measure->left == 1 && measure->spacing == 2);
    CHECK(measure && measure->ink == (std::vector<uint8_t>{7, 7, 7, 7, 7, 7, 9, 9, 9, 9, 9, 9}));
    const Font noH = {{'x', drawn(x)}};
    CHECK(!measureBitmapFont(glyphsOf(noH), 0));
    const Font blankH = {{'H', drawn({"...", "..."})}};
    CHECK(!measureBitmapFont(glyphsOf(blankH), 0));

    // 1024 units an em, 1000 from the ascent to the descent. H is 700 tall;
    // Ж the same, 300 wide; ı a stem 30 units wide at 75: at the size
    // whose H is 8 rows, straddling two pixels, neither covered by half.
    const std::vector<TestGlyph> glyphs = {
        box(0, 0, 400, 700, 500),  // H
        box(75, 0, 105, 700, 300), // ı
        box(0, 0, 300, 700, 400),  // Ж
    };
    auto ttf = std::make_shared<ttf::Font>();
    CHECK(!ttf->load(testFont(glyphs, {}, {}, {}, {'H', 0x131, 0x416}, 800, -200)));
    const MadeLetters made(ttf, *measure);
    CHECK(made.size() >= 10.5f && made.size() <= 11);
    const BitmapGlyph *zhe = made.glyph(0x416);
    // Its rows the H's, in their colours; a column before, two after.
    const std::vector<std::string> rows = rowsOf(zhe);
    CHECK(rows.size() == 12 && rows[0] == std::string(rows[0].size(), '.') && rows[1] == rows[0]);
    CHECK(rows.size() == 12 && rows[10] == rows[0] && rows[11] == rows[0]);
    CHECK(rows.size() == 12 && rows[2].front() == '.' && rows[2][1] == '7' && rows[9][1] == '9');
    CHECK(rows.size() == 12 && rows[5].substr(rows[5].size() - 2) == ".." && rows[5][rows[5].size() - 3] == '7');
    // The stem kept, though it covers no pixel by half.
    const BitmapGlyph *stem = made.glyph(0x131);
    size_t ink = 0;
    for (const std::string &row : rowsOf(stem))
        ink += size_t(std::count_if(row.begin(), row.end(), [](char c) { return c != '.'; }));
    CHECK(stem && ink >= 8);
    CHECK(!made.glyph('Q') && !made.glyph(0x430)); // not the font's
    // No font: nothing made.
    const MadeLetters none(nullptr, *measure);
    CHECK(none.size() == 0 && !none.glyph('H'));
}

// A font whose letters are outlined (T25): its edge and inside measured
// apart, a letter made with its outline in the edge's colour around the
// inside's.
void testOutlined() {
    const std::vector<std::string> h = {"........", "........", ".5555555", ".5999995", ".5999995", ".5999995",
                                        ".5999995", ".5999995", ".5999995", ".5555555", "........", "........"};
    const Font font = {{'H', drawn(h)}};
    const auto measure = measureBitmapFont(glyphsOf(font), 0);
    CHECK(measure && measure->edge == std::vector<uint8_t>(12, 5));
    CHECK(measure && measure->fill == (std::vector<uint8_t>{9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9}));
    // Rows 2 and 9 are all edge: the ink's commonest there is the edge's.
    CHECK(measure && measure->ink[2] == 5 && measure->ink[5] == 9);
    auto ttf = std::make_shared<ttf::Font>();
    CHECK(!ttf->load(
        testFont({box(0, 0, 400, 700, 500), box(0, 0, 600, 700, 700)}, {}, {}, {}, {'H', 0x416}, 800, -200)));
    const MadeLetters made(ttf, *measure);
    const std::vector<std::string> zhe = rowsOf(made.glyph(0x416));
    // A box: its top row and sides the edge's, its middle the inside's.
    CHECK(zhe.size() == 12 && zhe[2].find('5') != std::string::npos && zhe[2].find('9') == std::string::npos);
    CHECK(zhe.size() == 12 && zhe[5][1] == '5' && zhe[5].find('9') != std::string::npos);
    CHECK(measure && measure->outlined);
    // Fitted between the outline's rows: its inside's from row 3 to 8.
    CHECK(zhe.size() == 12 && zhe[3].find('9') != std::string::npos && zhe[8].find('9') != std::string::npos);
    CHECK(zhe.size() == 12 && zhe[9].find('9') == std::string::npos && zhe[9].find('5') != std::string::npos);
    // A stem a pixel wide: its ink the inside's, the outline beside it and
    // over and under it, not on it; the corners clear (T35).
    auto stemFont = std::make_shared<ttf::Font>();
    CHECK(!stemFont->load(
        testFont({box(0, 0, 400, 700, 500), box(0, 0, 90, 700, 200)}, {}, {}, {}, {'H', 'l'}, 800, -200)));
    const MadeLetters stems(stemFont, *measure);
    std::vector<std::string> l = rowsOf(stems.glyph('l'));
    std::erase(l, "....");
    CHECK(l.size() >= 6 && l.front() == "..5." && l.back() == "..5.");
    CHECK(l.size() >= 6 && std::all_of(l.begin() + 1, l.end() - 1, [](const auto &row) { return row == ".595"; }));
    // Grey levels around a solid letter aren't an outline: where its strokes
    // end on a pixel's side, its solid colour is on its edge.
    const std::vector<std::string> shaded = {"........", "........", ".5999995", ".5999995", ".5999995", ".5999995",
                                             ".5999995", ".5999995", ".5999995", ".5999995", "........", "........"};
    const auto grey = measureBitmapFont(glyphsOf(Font{{'H', drawn(shaded)}}), 0);
    CHECK(grey && grey->edge[5] == 5 && grey->fill[5] == 9 && !grey->outlined);
    // Strokes a pixel wide, shaded, with hardly an inside: not outlined either.
    const std::vector<std::string> fine = {"........", "........", ".5......", ".5......", ".5.555..", ".5.595..",
                                           ".5.555..", ".5......", ".5......", ".5......", "........", "........"};
    const auto thin = measureBitmapFont(glyphsOf(Font{{'H', drawn(fine)}}), 0);
    CHECK(thin && thin->edge[5] == 5 && thin->fill[5] == 9 && !thin->outlined);
    // A font of one colour a row is drawn as before: its edge, inside and ink alike.
    const Font plain = {{'H', drawn({".....", ".....", ".777.", ".777.", ".777.", "....."})}};
    const auto flat = measureBitmapFont(glyphsOf(plain), 0);
    CHECK(flat && flat->edge == flat->ink && flat->fill == flat->ink && !flat->outlined);
}

// A game's adapter, made up, with no text of its own: for its code page.
class NoText : public TranslationAdapter {
public:
    std::vector<TranslatableText> text(const Archive &) const override { return {}; }
    std::string table(std::string_view) const override { return "text.tsv"; }
    Error fill(std::string_view, const std::vector<uint8_t> &bytes, const std::map<TranslationKey, std::string> &,
               std::vector<uint8_t> &out, size_t *) const override {
        out = bytes;
        return Error::success();
    }
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<NoText>(*this); }
};

// A Windows-1252 font drawing a Windows-1251 pack's text (T24): each byte
// its code page's letter, the font's own where it has it, else one made of
// the pack's TrueType font; and the check counting the letters so drawn.
void testTextLetters() {
    const std::vector<std::string> h = {".......", ".......", ".7..7..", ".7..7..", ".7777..", ".7..7..",
                                        ".9..9..", ".9..9..", ".9..9..", ".9..9..", ".......", "......."};
    const std::vector<std::string> ae = {".......", ".......", ".7777..", "7.7....", "77777..", "7.7....",
                                         "9.9....", "9.9....", "9.9....", "9.999..", ".......", "......."};
    // By the font file's bytes: Windows-1252's 0xC6 is Æ, Windows-1251's Ж.
    const Font byByte = {{'H', drawn(h)}, {0xc6, drawn(ae)}};
    const auto own = [&byByte](uint8_t b) -> const BitmapGlyph * {
        const auto it = byByte.find(b);
        return it == byByte.end() ? nullptr : &it->second;
    };
    auto ttf = std::make_shared<ttf::Font>();
    CHECK(!ttf->load(testFont({box(0, 0, 400, 700, 500), box(0, 0, 300, 700, 400), box(0, 0, 300, 700, 400)}, {}, {},
                              {}, {'H', 0x416, 0xfffd}, 800, -200)));

    const FontLettering cyrillic{text::CodePage::kWindows1251, text::CodePage::kWindows1252, ttf};
    const auto letters = std::make_shared<BitmapLetters>(cyrillic.glyphs(own));
    CHECK(rowsOf(letters->glyph(0xc6)) == ae && rowsOf(letters->glyph('H')) == h && !letters->has(0x416));
    const TextLetters text = cyrillic.textLetters(letters);
    CHECK(text.codePage() == text::CodePage::kWindows1251 && text.letter(0xc6) == 0x416);
    // Ж made, to the font's measure: as tall as its H, in its colours; not
    // the font's Æ, which byte 0xC6 was.
    CHECK(text.made(0xc6) && text.glyph(0xc6) && text.glyph(0xc6)->height == 12);
    CHECK(rowsOf(text.glyph(0xc6)) != ae && rowsOf(text.glyph(0xc6))[2].find('7') != std::string::npos);
    CHECK(rowsOf(text.glyph('H')) == h && !text.made('H'));
    CHECK(!letters->has(0x42f) && !text.glyph(0xdf) && !text.made(0xdf)); // Я: neither font has it
    // Windows-1251 has no letter at 0x98: none made, though the TrueType has U+FFFD.
    CHECK(text.letter(0x98) == 0xfffd && !text.glyph(0x98) && !text.made(0x98));
    // Without the pack's font, nothing made.
    const TextLetters unmade =
        FontLettering{text::CodePage::kWindows1251, text::CodePage::kWindows1252, nullptr}.textLetters(letters);
    CHECK(!unmade.glyph(0xc6) && !unmade.made(0xc6) && rowsOf(unmade.glyph('H')) == h);
    // The game's own: byte 0xC6 its font's Æ.
    const FontLettering game;
    const TextLetters own1252 = game.textLetters(std::make_shared<BitmapLetters>(game.glyphs(own)));
    CHECK(rowsOf(own1252.glyph(0xc6)) == ae && !own1252.made(0xc6));
    // A font with no H can't be measured, so nothing is made for it.
    const Font noH = {{'x', drawn(ae)}};
    CHECK(!madeLettersFor(ttf, lettersOf(noH)) && !madeLettersFor(nullptr, *letters) && madeLettersFor(ttf, *letters));

    // The check, as the font draws the pack's text.
    const NoText adapter;
    const auto ru = adapter.forScript(TranslationScript::kCyrillic);
    const auto drawnRu = translationFontLetters(*ru, letters, ttf);
    CHECK(drawnRu(0x416) && drawnRu('H') && !drawnRu(0x42f) && !drawnRu(0xc6)); // Æ isn't Windows-1251's
    CHECK(!translationFontLetters(*ru, letters, nullptr)(0x416));
    const auto drawnLatin = translationFontLetters(adapter, letters, ttf);
    CHECK(drawnLatin(0xc6) && !drawnLatin(0x416)); // Ж isn't Windows-1252's, made or not
    // No pack: no font.ttf, and no failure.
    std::shared_ptr<ttf::Font> none = ttf;
    CHECK(!lettersFont(adapter, none) && !none);
}

// The pack's font.ttf: none, one, or one that isn't TrueType.
void testPackFont() {
    std::shared_ptr<ttf::Font> out = std::make_shared<ttf::Font>();
    CHECK(!packLettersFont(Files({{"other.ttf", "x"}}), out) && !out);
    const std::vector<uint8_t> bytes = testFont({box(0, 0, 400, 700, 500)}, {}, {}, {}, {'H'}, 800, -200);
    CHECK(!packLettersFont(Files({{"font.ttf", std::string(bytes.begin(), bytes.end())}}), out) && out &&
          out->hasLetter('H'));
    const Error bad = packLettersFont(Files({{"font.ttf", "broken"}}), out);
    CHECK(bad && bad.message.find("font.ttf") != std::string::npos && !out);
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

static const reluva::test::Suite
    kSuite("common.unit.letters", {
                                      {"parts", [](const std::filesystem::path &) { testParts(); }},
                                      {"from letters", [](const std::filesystem::path &) { testFromLetters(); }},
                                      {"from marks", [](const std::filesystem::path &) { testFromMarks(); }},
                                      {"other scripts", [](const std::filesystem::path &) { testOtherScripts(); }},
                                      {"d with stroke", [](const std::filesystem::path &) { testDWithStroke(); }},
                                      {"made of TrueType", [](const std::filesystem::path &) { testMade(); }},
                                      {"outlined", [](const std::filesystem::path &) { testOutlined(); }},
                                      {"pack font", [](const std::filesystem::path &) { testPackFont(); }},
                                      {"text letters", [](const std::filesystem::path &) { testTextLetters(); }},
                                  });
