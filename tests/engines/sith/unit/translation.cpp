// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Jedi Knight's and Mysteries of the Sith's text for a translation pack
// (T19), with tables, fonts and archives made in code: each string found
// as the game reads its line, written in its place within the line the
// game reads, the fonts' letters, and the tables found where the game
// looks first and written there.
//
//   reluva-tests sith.unit.translation

#include "common/text.h"
#include "engines/sith/formats/font.h"
#include "engines/sith/formats/strings.h"
#include "engines/sith/translation.h"
#include "tests/engines/sith/fixtures.h"
#include "graphics/truetype.h"
#include "tests/support/test.h"
#include "tests/support/truetype_writer.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <string>

using namespace reluva;
using namespace reluva::sith;
using namespace reluva::sith::testing;

namespace {

namespace stdfs = std::filesystem;

using ByteList = std::vector<uint8_t>;

// Files by name, as the game's text is found.
class Files : public Archive {
public:
    explicit Files(std::map<std::string, ByteList> files) : _files(std::move(files)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, bytes] : _files)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return _files.count(std::string(name)) != 0; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto it = _files.find(std::string(name));
        if (it == _files.end())
            return Error::fail("no " + std::string(name));
        out = it->second;
        return Error::success();
    }
    std::string describe() const override { return "test files"; }

private:
    std::map<std::string, ByteList> _files;
};

ByteList bytesOf(std::string_view s) {
    return {s.begin(), s.end()};
}

std::string textOf(const ByteList &b) {
    return {b.begin(), b.end()};
}

// A table with each case the game's reader has: lines before the count,
// comments, a key with its arguments, a comment with quotes after a
// string, a string without quotes and an empty one, a key twice, and a
// line after END.
const char *const kTable = "# made by a test\r\n"
                           "\"BEFORE\" 0 \"not read\"\r\n"
                           "\"BEFORE2\" 0 \"not read\"\r\n"
                           "MSGS 20  # a count\r\n"
                           "   # \"COMMENTED\" 0 \"not read\"\r\n"
                           "\"GUI_OK\"\t\t0 \"Test OK\"\t# says \"OK\"\r\n"
                           "\"ERR_LOAD %s\" 0 \"Test load '%s' failed\"\r\n"
                           "\"BARE\" 0 Test bare\r\n"
                           "\"EMPTY\" 0 \"\"\r\n"
                           "\"NUMBERLESS\"\r\n"
                           "\"TWICE\" 0 \"Test first\"\r\n"
                           "\"TWICE\" 0 \"Test second\"\r\n"
                           "\"Twice\" 0 \"Test third\"\r\n"
                           "END\r\n"
                           "\"AFTER\" 0 \"not read either\"\r\n";

std::vector<TranslatableText> textOfTable(const std::string &file, const std::string &table) {
    return translationAdapter()->text(Files({{file, bytesOf(table)}}));
}

void testText() {
    const auto text = textOfTable("ui/jkstrings.uni", kTable);
    CHECK(text.size() == 5);
    if (text.size() != 5)
        return;
    CHECK(text[0].key.file == "ui/jkstrings.uni" && text[0].key.key == "GUI_OK" && text[0].key.column.empty());
    CHECK(text[0].english == "Test OK" && text[0].font == "text");
    CHECK(text[1].key.key == "ERR_LOAD %s" && text[1].english == "Test load '%s' failed");
    // A key twice is told apart by its place; another case is another key.
    CHECK(text[2].key.key == "TWICE" && text[2].english == "Test first");
    CHECK(text[3].key.key == "TWICE #2" && text[3].english == "Test second");
    CHECK(text[4].key.key == "Twice" && text[4].english == "Test third");

    // The strings are the format reader's, in a table it reads.
    StringTable table;
    const ByteList strings = makeStringsFile();
    CHECK(!parseStrings(strings, table));
    const auto found = translationAdapter()->text(Files({{"ui/jkstrings.uni", strings}}));
    CHECK(found.size() == table.entries.size());
    for (size_t i = 0; i < found.size() && i < table.entries.size(); ++i)
        CHECK(found[i].key.key == table.entries[i].first && found[i].english == table.entries[i].second);

    // The table's own letters are Windows-1252's.
    const auto accented = textOfTable("ui/cutstrings.uni", "MSGS 1\r\n\"CUT_1\" 0 \"Test caf\xe9\"\r\nEND\r\n");
    CHECK(accented.size() == 1 && accented[0].english == "Test caf\xc3\xa9" && accented[0].font == "subtitlefont");
    // The credits by their key: "big" in it is the large font's.
    const auto credits = textOfTable("ui/credits.uni", "MSGS 2\r\n\"CREDITS_big_1\" 0 \"Test A\"\r\n"
                                                       "\"CREDITS_small_2\" 0 \"Test B\"\r\nEND\r\n");
    CHECK(credits.size() == 2 && credits[0].font == "creditlarge" && credits[1].font == "creditsmall");
    // A cut scene's always-shown mark isn't its English; only a COG_ line's is a mark.
    const auto marked = textOfTable("episode/jkm/misc/cogstrings.uni",
                                    "MSGS 3\r\n\"COG_71101\" 0 \"|Test huttese\"\r\n\"COG_71102\" 0 \"|\"\r\n"
                                    "\"OTHER\" 0 \"|Test pipe\"\r\nEND\r\n");
    CHECK(marked.size() == 2 && marked[0].english == "Test huttese" && marked[1].english == "|Test pipe");
    // Before its count a table has nothing.
    CHECK(textOfTable("misc/sithstrings.uni", "\"GUI_OK\" 0 \"Test OK\"\r\n").empty());
}

std::string filled(const std::string &table, const std::map<TranslationKey, std::string> &applied,
                   size_t *count = nullptr) {
    ByteList out;
    CHECK(!translationAdapter()->fill("ui/jkstrings.uni", bytesOf(table), applied, out, count));
    return textOf(out);
}

TranslationKey key(const std::string &k) {
    return {"ui/jkstrings.uni", k, ""};
}

void testFill() {
    size_t count = 0;
    const std::string out = filled(kTable,
                                   {{key("GUI_OK"), "Tęłť \"ok\" caf\xc3\xa9\nnext"},
                                    {key("TWICE #2"), "Tęłť deux"},
                                    {key("TWICE"), "Test first"}},
                                   &count);
    // The translation written in Windows-1252, a quote as an apostrophe, a
    // line end as a space; the line's comment after it gone, its line end kept.
    CHECK(out.find("\"GUI_OK\"\t\t0 \"T??? 'ok' caf\xe9 next\"\r\n\"ERR_LOAD") != std::string::npos);
    CHECK(out.find("says") == std::string::npos);
    // The second of a key twice; the first's English as it was, its line too.
    CHECK(out.find("\"TWICE\" 0 \"T??? deux\"\r\n\"Twice\" 0 \"Test third\"\r\n") != std::string::npos);
    CHECK(out.find("\"TWICE\" 0 \"Test first\"\r\n") != std::string::npos);
    CHECK(count == 2);
    // The rest of the table byte for byte.
    CHECK(out.starts_with("# made by a test\r\n\"BEFORE\" 0 \"not read\"\r\n\"BEFORE2\" 0 \"not read\"\r\n"
                          "MSGS 20  # a count\r\n"));
    CHECK(out.ends_with(
        "\"BARE\" 0 Test bare\r\n\"EMPTY\" 0 \"\"\r\n\"NUMBERLESS\"\r\n\"TWICE\" 0 \"Test first\"\r\n"
        "\"TWICE\" 0 \"T??? deux\"\r\n\"Twice\" 0 \"Test third\"\r\nEND\r\n\"AFTER\" 0 \"not read either\"\r\n"));
    CHECK(filled(kTable, {}) == kTable);

    // The mark written before the translation, once.
    const std::string cog = "MSGS 1\r\n\"COG_71101\" 0 \"|Test\"\r\nEND\r\n";
    ByteList marked;
    CHECK(!translationAdapter()->fill("episode/jkm/misc/cogstrings.uni", bytesOf(cog),
                                      {{{"episode/jkm/misc/cogstrings.uni", "COG_71101", ""}, "T\xc3\xa9st"}}, marked,
                                      nullptr));
    CHECK(textOf(marked) == "MSGS 1\r\n\"COG_71101\" 0 \"|T\xe9st\"\r\nEND\r\n");
    CHECK(!translationAdapter()->fill("episode/jkm/misc/cogstrings.uni", bytesOf(cog),
                                      {{{"episode/jkm/misc/cogstrings.uni", "COG_71101", ""}, "|T\xc3\xa9st"}}, marked,
                                      nullptr));
    CHECK(textOf(marked) == "MSGS 1\r\n\"COG_71101\" 0 \"|T\xe9st\"\r\nEND\r\n");

    // A translation whose printf arguments aren't the English's stays English.
    CHECK(filled(kTable, {{key("ERR_LOAD %s"), "Test %d"}}) == kTable);
    CHECK(filled(kTable, {{key("ERR_LOAD %s"), "Test 50 % de %s"}}) == kTable);
    CHECK(filled(kTable, {{key("ERR_LOAD %s"), "Test 100%% de '%s'"}}).find("\"Test 100%% de '%s'\"\r\n") !=
          std::string::npos);

    // The line up to its closing quote is all the game reads of it: a
    // longer translation is cut to fit.
    const std::string table = "MSGS 1\r\n\"K\" 0 \"Test\"\r\nEND\r\n";
    const size_t before = std::string("\"K\" 0 \"").size();
    const std::string fits(kStringLineBytes - before - 1, 'a');
    const std::string line = filled(table, {{{"ui/jkstrings.uni", "K", ""}, fits + "bc"}});
    const size_t start = line.find("\"K\"");
    const size_t end = line.find("\r\nEND");
    CHECK(end - start == kStringLineBytes && line.substr(end - 2, 2) == "a\"");
}

void testOverlong() {
    const std::string table = "MSGS 3\r\n\"A %s\" 0 \"Test %s\"\r\n\"B\" 0 \"Test\"\r\n\"C\" 0 \"Test\"\r\nEND\r\n";
    const Files files({{"ui/jkstrings.uni", bytesOf(table)}});
    const std::string longer(kStringLineBytes, 'x');
    const auto out = translationAdapter()->overlong(
        files, {}, {{key("A %s"), "Test %d"}, {key("B"), "Test \"quoted\""}, {key("C"), longer}});
    CHECK(out.size() == 3);
    if (out.size() != 3)
        return;
    CHECK(out[0].key == key("A %s") && out[0].detail.find("(d)") != std::string::npos &&
          out[0].detail.find("(s)") != std::string::npos);
    CHECK(out[1].key == key("B") && out[1].detail.find("written as '") != std::string::npos);
    // Its line's 7 bytes before the string and the closing quote leave 246.
    CHECK(out[2].key == key("C") && out[2].detail.starts_with("8 bytes past the 254 "));
    CHECK(translationAdapter()->overlong(files, {}, {{key("B"), "Test fine"}}).empty());
}

// The cut scenes' subtitles in their area, 620 by 120: in a font of an H
// 7 pixels wide and 40 high, three rows of it, and 88 H's to a row.
void testOverlongSubtitles() {
    Font font;
    font.spaceWidth = 7;
    font.fallback = 'H';
    font.glyphs['H'] = {0, 7};
    font.strip.bitsPerPixel = 8;
    font.strip.cels.push_back({7, 40, std::vector<uint8_t>(7 * 40, 1)});
    const std::string table = "MSGS 1\r\n\"CUT_1\" 0 \"Test\"\r\nEND\r\n";
    const Files files({{"ui/cutstrings.uni", bytesOf(table)}, {"ui/sft/subtitlefont.sft", writeFont(font)}});
    const TranslationKey cut{"ui/cutstrings.uni", "CUT_1", ""};
    const auto told = [&](const std::string &written) {
        const auto out = translationAdapter()->overlong(files, {}, {{cut, written}});
        CHECK(out.size() <= 1 && (out.empty() || out[0].key == cut));
        return out.empty() ? std::string() : out[0].detail;
    };
    CHECK(told("HHH HHH").empty());
    CHECK(told(std::string(88, 'H')).empty());
    // A word wider than the area, a row of its own.
    CHECK(told(std::string(89, 'H')) == "a row 623 pixels wide, past the cut scene's 620");
    // Words of 350 pixels, one to a row: a fourth row is past the area's foot.
    const std::string word(50, 'H');
    CHECK(told(word + " " + word + " " + word).empty());
    CHECK(told(word + " " + word + " " + word + " " + word) == "4 rows, the cut scene's area holds 3");
    // Without the font, nothing is measured.
    CHECK(translationAdapter()
              ->overlong(Files({{"ui/cutstrings.uni", bytesOf(table)}}), {}, {{cut, std::string(89, 'H')}})
              .empty());
}

// Mysteries of the Sith's cut scenes' lines, COG_ strings, from row 385 to
// the screen's foot: in a font 17 high, as its subtitle font, five rows; an
// H 7 pixels wide, 88 to a row, and a W 20 wide. Its levels' lines and Jedi
// Knight's COG_ strings aren't held there.
void testOverlongMotsSubtitles() {
    Font font;
    font.spaceWidth = 7;
    font.fallback = 'H';
    font.glyphs['H'] = {0, 7};
    font.glyphs['W'] = {7, 20};
    font.strip.bitsPerPixel = 8;
    font.strip.cels.push_back({27, 17, std::vector<uint8_t>(27 * 17, 1)});
    const std::string table = "MSGS 3\r\n\"COG_71101\" 0 \"Test\"\r\n\"COG_60001\" 0 \"Test\"\r\n"
                              "\"COG_81234\" 0 \"|Test\"\r\nEND\r\n";
    const Files files({{"ui/jkstrings.uni", bytesOf(table)}, {"ui/sft/subtitlefont.sft", writeFont(font)}});
    const auto told = [&](const Files &in, const std::string &k, const std::string &written) {
        const auto out = translationAdapter()->overlong(in, {}, {{key(k), written}});
        CHECK(out.size() <= 1 && (out.empty() || out[0].key == key(k)));
        return out.empty() ? std::string() : out[0].detail;
    };
    CHECK(told(files, "COG_71101", std::string(88, 'H')).empty());
    CHECK(told(files, "COG_71101", std::string(89, 'H')) == "a row 623 pixels wide, past the cut scene's 620");
    // Words of 320 pixels, one to a row: a sixth row is past the screen's foot.
    const std::string word(16, 'W');
    const std::string five = word + " " + word + " " + word + " " + word + " " + word;
    CHECK(told(files, "COG_71101", five).empty());
    CHECK(told(files, "COG_71101", five + " " + word) == "6 rows, the cut scene's area holds 5");
    // The mark isn't drawn, so it takes no room.
    CHECK(told(files, "COG_81234", std::string(88, 'H')).empty());
    CHECK(told(files, "COG_60001", std::string(89, 'H')).empty());
    const Files jediKnight({{"ui/jkstrings.uni", bytesOf(table)},
                            {"ui/cutstrings.uni", bytesOf("MSGS 0\r\nEND\r\n")},
                            {"ui/sft/subtitlefont.sft", writeFont(font)}});
    CHECK(told(jediKnight, "COG_71101", std::string(89, 'H')).empty());
}

// A font of `ranges` of characters, each glyph 2 pixels wide.
ByteList makeFont(const std::vector<std::pair<uint16_t, uint16_t>> &ranges) {
    ByteList out = makeHeader("SFNT", {10, 0, 4, 32, uint32_t(ranges.size())}, 40);
    int count = 0;
    for (const auto &[first, last] : ranges) {
        out.insert(out.end(), {uint8_t(first), uint8_t(first >> 8), uint8_t(last), uint8_t(last >> 8)});
        for (int c = first; c <= last; ++c, ++count) {
            put32(out, uint32_t(count * 2));
            put32(out, 2);
        }
    }
    ByteList strip = makeHeader("BM  ", {0x46, 0, 1, 1, 0, 0, 0, 0, 8}, 128);
    put32(strip, uint32_t(count * 2));
    put32(strip, 2);
    strip.resize(strip.size() + size_t(count * 2 * 2), 1);
    out.insert(out.end(), strip.begin(), strip.end());
    return out;
}

void testLetters() {
    // small0 has é; med0 hasn't, nor an e to build it of (it builds é
    // where it has e, as below); the credits' fonts are their own.
    const Files files({{"ui/sft/small0.sft", makeFont({{33, 90}, {0xe9, 0xe9}})},
                       {"ui/sft/med0.sft", makeFont({{33, 100}})},
                       {"ui/sft/creditlarge.sft", makeFont({{33, 34}})}});
    TranslationFonts fonts;
    CHECK(!translationAdapter()->letters(files, true, fonts));
    CHECK(fonts.count("small0") && fonts.count("med0") && fonts.count("creditlarge") && fonts.count("text"));
    if (!fonts.count("text") || !fonts.count("small0"))
        return;
    CHECK(fonts["small0"](0xe9) && !fonts["med0"](0xe9) && !fonts["text"](0xe9));
    const Files withE({{"ui/sft/med0.sft", makeFont({{33, 122}})}});
    TranslationFonts built;
    CHECK(!translationAdapter()->letters(withE, true, built) && built["med0"](0xe9) && !built["med0"](0x142));
    CHECK(fonts["text"]('A') && !fonts["text"]('a') && fonts["med0"]('a'));
    // A space needs no glyph; a letter not in Windows-1252 none can have.
    CHECK(fonts["text"](' ') && !fonts["small0"](0x142));
    // Windows-1252's own above 0x7f: ’ is byte 0x92.
    const Files quote({{"ui/sft/small0.sft", makeFont({{0x92, 0x92}})}});
    CHECK(!translationAdapter()->letters(quote, true, fonts));
    CHECK(fonts["small0"](0x2019) && !fonts["small0"](0x92));
    // The credits' fonts aren't the others'.
    CHECK(fonts.count("text") && fonts["text"](0x2019));
    // A Cyrillic pack's: small0's é is at 0xE9, Windows-1251's й, so it
    // draws neither. ’ is 0x92 in both, so it's drawn.
    const Files both({{"ui/sft/small0.sft", makeFont({{33, 90}, {0x92, 0x92}, {0xe9, 0xe9}})}});
    TranslationFonts cyrillic;
    CHECK(!translationAdapter()->forScript(TranslationScript::kCyrillic)->letters(both, true, cyrillic));
    CHECK(cyrillic.count("small0") && cyrillic["small0"]('A') && cyrillic["small0"](0x2019));
    CHECK(!cyrillic["small0"](0x439) && !cyrillic["small0"](0xe9));

    TranslationFonts none;
    CHECK(translationAdapter()->letters(Files({}), true, none));
    CHECK(translationAdapter()->letters(Files({{"ui/sft/small0.sft", bytesOf("SFNT")}}), true, none));
}

// A TrueType font of an H and a Ж, boxes, the Ж wide enough to have an inside.
std::vector<uint8_t> zheFont() {
    const auto box = [](int x1, int advance) {
        return test::TestGlyph{{{0, 0}, {0, 700}, {x1, 700}, {x1, 0}}, {3}, {}, advance};
    };
    return test::testFont({box(400, 500), box(700, 800)}, {}, {}, {}, {'H', 0x416}, 800, -200);
}

// A font 12 high: H a block outlined in 5 (`scale` times, for a 16-bit
// strip) around 9, Windows-1252's Æ and é blocks of 7.
Font outlinedFont(uint32_t scale = 1) {
    Font font;
    font.fallback = '?';
    font.strip.flags = kBitmapTransparent;
    font.strip.bitsPerPixel = scale == 1 ? 8 : 16;
    const int h = 12;
    std::vector<std::vector<uint32_t>> columns;
    const auto add = [&](uint16_t code, const std::vector<std::vector<uint32_t>> &glyph) {
        font.glyphs[code] = {int32_t(columns.size()), int32_t(glyph.size())};
        columns.insert(columns.end(), glyph.begin(), glyph.end());
    };
    std::vector<std::vector<uint32_t>> hGlyph(7, std::vector<uint32_t>(h, 0));
    for (int x = 1; x <= 5; ++x)
        for (int y = 2; y <= 9; ++y)
            hGlyph[size_t(x)][size_t(y)] = (x == 1 || x == 5 || y == 2 || y == 9 ? 5 : 9) * scale;
    add('H', hGlyph);
    std::vector<std::vector<uint32_t>> block(9, std::vector<uint32_t>(h, 0));
    for (int x = 1; x <= 7; ++x)
        for (int y = 2; y <= 9; ++y)
            block[size_t(x)][size_t(y)] = 7 * scale;
    add(0xc6, block);
    add(0xe9, block);
    Bitmap::Cel cel{int(columns.size()), h, {}};
    for (int y = 0; y < h; ++y)
        for (const auto &column : columns) {
            cel.pixels.push_back(uint8_t(column[size_t(y)]));
            if (scale != 1)
                cel.pixels.push_back(uint8_t(column[size_t(y)] >> 8));
        }
    font.strip.cels.push_back(std::move(cel));
    return font;
}

// The pixel values of a glyph of a font from fontForText.
std::set<uint32_t> valuesOf(const Font &font, uint16_t code) {
    std::set<uint32_t> out;
    const Bitmap::Cel &cel = font.strip.cels.at(0);
    const Font::Glyph *g = font.glyph(code);
    const size_t depth = size_t(font.strip.bitsPerPixel) / 8;
    for (int y = 0; g && y < cel.h; ++y)
        for (int x = g->x; x < g->x + g->width; ++x) {
            const size_t at = (size_t(y) * size_t(cel.w) + size_t(x)) * depth;
            out.insert(depth == 2 ? uint32_t(cel.pixels[at] | (cel.pixels[at + 1] << 8)) : cel.pixels[at]);
        }
    return out;
}

// A game's font for a Windows-1251 pack's text (T25): byte 0xC6 is Ж,
// made of the pack's TrueType font in the font's outline and fill, not
// the font's Æ; 0xE9 is й, which neither has, so the game draws its
// fallback; H is the font's own, where it was.
void testFontForText() {
    auto made = std::make_shared<ttf::Font>();
    CHECK(!made->load(zheFont()));
    for (const uint32_t scale : {1u, 1000u}) {
        const Font font = outlinedFont(scale);
        Font out;
        CHECK(!fontForText(font, {text::CodePage::kWindows1251, text::CodePage::kWindows1252, made}, out));
        const int stripWidth = font.strip.cels[0].w;
        CHECK(out.glyph('H') && out.glyph('H')->x == font.glyph('H')->x &&
              out.glyph('H')->width == font.glyph('H')->width);
        CHECK(out.glyph(0xc6) && out.glyph(0xc6)->x >= stripWidth && out.glyph(0xc6)->width != 9);
        CHECK(!out.glyph(0xe9) && !out.glyph(0xdf) && out.fallback == '?');
        CHECK(valuesOf(out, 0xc6) == (std::set<uint32_t>{0, 5 * scale, 9 * scale}));
        // The font's own pixels stay; the file reads back as written.
        const Bitmap::Cel &cel = out.strip.cels[0];
        CHECK(cel.h == 12 && cel.w == stripWidth + out.glyph(0xc6)->width);
        CHECK(valuesOf(out, 'H') == valuesOf(font, 'H'));
        Font again;
        CHECK(!parseFont(writeFont(out), again) && again.strip.cels[0].pixels == cel.pixels &&
              again.glyphs.size() == out.glyphs.size());
        // Without a TrueType font, Ж is nothing either.
        Font unmade;
        CHECK(!fontForText(font, {text::CodePage::kWindows1251, text::CodePage::kWindows1252, nullptr}, unmade));
        CHECK(!unmade.glyph(0xc6) && unmade.glyph('H') && unmade.strip.cels[0].w == stripWidth);
        // The game's own code page: the same font.
        Font own;
        CHECK(!fontForText(font, {}, own) && writeFont(own) == writeFont(font));
    }
    // A strip of more colours than a byte's: kept as it is.
    Font many = outlinedFont(1000);
    for (size_t i = 0; i < many.strip.cels[0].pixels.size() / 2; ++i) {
        many.strip.cels[0].pixels[i * 2] = uint8_t(i + 1);
        many.strip.cels[0].pixels[i * 2 + 1] = uint8_t((i + 1) >> 8);
    }
    Font out;
    CHECK(fontForText(many, {text::CodePage::kWindows1251, text::CodePage::kWindows1252, made}, out));
}

void writeText(const stdfs::path &file, const std::string &text) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

std::string tableOf(const std::string &k, const std::string &english) {
    return "MSGS 1\r\n\"" + k + "\" 0 \"" + english + "\"\r\nEND\r\n";
}

// An install: its resources' tables and a font in Res1hi.gob, two
// episodes' tables in theirs.
stdfs::path makeInstall(const stdfs::path &dir) {
    writeBytes(dir / "Resource" / "Res1hi.gob",
               makeGob({{"ui\\jkstrings.uni", bytesOf(tableOf("GUI_OK", "Test OK"))},
                        {"ui\\credits.uni", bytesOf(tableOf("CREDITS_big_1", "Test credits"))},
                        {"ui\\sft\\small0.sft", makeFont({{32, 126}})}}));
    writeBytes(dir / "Resource" / "Res2.gob",
               makeGob({{"misc\\sithstrings.uni", bytesOf(tableOf("ERR", "Test error"))}}));
    writeBytes(dir / "Episode" / "JK1.GOB",
               makeGob({{"misc\\cogstrings.uni", bytesOf(tableOf("01LEVEL", "Test level"))}}));
    writeBytes(dir / "Episode" / "JK1MP.GOB",
               makeGob({{"misc\\cogstrings.uni", bytesOf(tableOf("MP", "Test multiplayer"))}}));
    return dir;
}

std::string read(const Archive &files, const std::string &name) {
    ByteList bytes;
    if (files.read(name, bytes))
        return "(not read)";
    return textOf(bytes);
}

void testTextFiles(const stdfs::path &tmp) {
    const stdfs::path dir = makeInstall(tmp / "game");
    {
        const auto files = textFiles(dir, {});
        CHECK(files->list() == std::vector<std::string>({"ui/jkstrings.uni", "ui/credits.uni", "misc/sithstrings.uni",
                                                         "episode/jk1/misc/cogstrings.uni",
                                                         "episode/jk1mp/misc/cogstrings.uni", "ui/sft/small0.sft"}));
        CHECK(read(*files, "episode/jk1/misc/cogstrings.uni") == tableOf("01LEVEL", "Test level"));
        CHECK(read(*files, "EPISODE\\JK1MP\\misc\\cogStrings.uni") == tableOf("MP", "Test multiplayer"));
        CHECK(!files->has("ui/cutstrings.uni") && read(*files, "ui/cutstrings.uni") == "(not read)");
        CHECK(translationAdapter()->text(*files).size() == 5);
    }

    // A mod's loose copies: in resource under one at C:'s top, which wins;
    // an episode's in its folder, over its archive's.
    const stdfs::path mod = tmp / "mod";
    writeText(mod / "resource" / "ui" / "jkstrings.uni", tableOf("GUI_OK", "Test resource"));
    writeText(mod / "ui" / "credits.uni", tableOf("CREDITS_big_1", "Test top"));
    writeText(mod / "resource" / "ui" / "credits.uni", tableOf("CREDITS_big_1", "Test under"));
    writeText(mod / "Episode" / "JK1" / "misc" / "cogstrings.uni", tableOf("01LEVEL", "Test folder"));
    {
        const auto files = textFiles(dir, {{mod, {}}});
        CHECK(read(*files, "ui/jkstrings.uni") == tableOf("GUI_OK", "Test resource"));
        CHECK(read(*files, "ui/credits.uni") == tableOf("CREDITS_big_1", "Test top"));
        CHECK(read(*files, "episode/jk1/misc/cogstrings.uni") == tableOf("01LEVEL", "Test folder"));
        CHECK(read(*files, "episode/jk1mp/misc/cogstrings.uni") == tableOf("MP", "Test multiplayer"));
        // A layer's choice hides what it would take from below.
        const auto hidden = textFiles(dir, {{mod, {"resource/ui/jkstrings.uni"}}});
        CHECK(read(*hidden, "ui/jkstrings.uni") == tableOf("GUI_OK", "Test OK"));
    }

    // One at the top is every episode's.
    const stdfs::path top = tmp / "top";
    writeText(top / "misc" / "cogstrings.uni", tableOf("01LEVEL", "Test every"));
    const auto files = textFiles(dir, {{top, {}}});
    CHECK(files->has("misc/cogstrings.uni") && !files->has("episode/jk1/misc/cogstrings.uni"));
    CHECK(translationAdapter()->table("misc/cogstrings.uni") == "cogstrings.tsv");
    CHECK(translationAdapter()->table("episode/jk1mp/misc/cogstrings.uni") == "cogstrings-jk1mp.tsv");
    CHECK(translationAdapter()->table("ui/jkstrings.uni") == "jkstrings.tsv");
}

// A pack in `folder` of these rows: file, key, English, translation.
void writePack(const stdfs::path &folder, const std::vector<std::vector<std::string>> &rows,
               const std::string &language = "fr") {
    writeText(folder / "reluva.mod.ini", "[mod]\nschema = 1\nid = jk.test\nname = Test\ntype = translation\n"
                                         "[compatibility]\nengine = sith\ngame = jk\n[translation]\nlanguage = " +
                                             language + "\n");
    std::string lines;
    for (const auto &row : rows)
        lines += row[0] + "\t" + row[1] + "\t\t" + row[2] + "\t" + row[3] + "\n";
    writeText(folder / "strings.tsv", "file\tkey\tcolumn\tenglish\ttranslation\n" + lines);
}

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void testTranslateFiles(const stdfs::path &tmp) {
    const stdfs::path dir = makeInstall(tmp / "game");
    const stdfs::path pack = tmp / "pack";
    writePack(pack, {{"ui/jkstrings.uni", "GUI_OK", "Test OK", "Tęłť ok"},
                     {"episode/jk1/misc/cogstrings.uni", "01LEVEL", "Test level", "Tęłť niveau"}});
    // Its own font, by the game's name, and one the game hasn't got.
    const ByteList font = makeFont({{32, 126}, {0xe9, 0xe9}});
    writeBytes(pack / "ui" / "sft" / "small0.sft", font);
    writeBytes(pack / "ui" / "sft" / "other.sft", font);
    // A table of its own isn't the game's place: its lines are.
    writeText(pack / "ui" / "credits.uni", tableOf("CREDITS_big_1", "Test whole"));
    const stdfs::path folder = tmp / "translation";
    writeText(folder / "stale.uni", "left from before");
    stdfs::create_directories(tmp / "mod");
    std::vector<ContentFolderLayer> layers = {{tmp / "mod", {}}};
    std::vector<std::string> told;
    CHECK(!translateFiles(dir, nullptr, pack, folder, layers, &told));
    CHECK(!stdfs::exists(folder / "stale.uni") && !told.empty());
    // At C:'s top, where the game looks first; the episode's in its folder.
    CHECK(fileText(folder / "ui" / "jkstrings.uni") == tableOf("GUI_OK", "T??? ok"));
    CHECK(fileText(folder / "episode" / "jk1" / "misc" / "cogstrings.uni") == tableOf("01LEVEL", "T??? niveau"));
    CHECK(!stdfs::exists(folder / "ui" / "credits.uni") && !stdfs::exists(folder / "episode" / "jk1mp"));
    CHECK(fileText(folder / "ui" / "sft" / "small0.sft") == textOf(font));
    CHECK(!stdfs::exists(folder / "ui" / "sft" / "other.sft"));
    CHECK(layers.size() == 2 && layers.back().folder == folder);
    if (layers.size() == 2) {
        const auto files = textFiles(dir, layers);
        CHECK(read(*files, "ui/jkstrings.uni") == tableOf("GUI_OK", "T??? ok"));
    }

    // A Cyrillic pack: the game's font written with the letters made of
    // its font.ttf; a pack's own font left as it is.
    const stdfs::path cyrillic = tmp / "cyrillic";
    writePack(cyrillic, {{"ui/jkstrings.uni", "GUI_OK", "Test OK", "Жок"}}, "ru");
    const std::vector<uint8_t> ttf = zheFont();
    writeBytes(cyrillic / "font.ttf", ByteList(ttf.begin(), ttf.end()));
    std::vector<ContentFolderLayer> cyrillicLayers;
    told.clear();
    CHECK(!translateFiles(dir, nullptr, cyrillic, tmp / "cyrillic-files", cyrillicLayers, &told));
    Font written;
    CHECK(!parseFont(bytesOf(fileText(tmp / "cyrillic-files" / "ui" / "sft" / "small0.sft")), written) &&
          written.glyph(0xc6) && !written.glyph(0xe9) && written.glyph('H'));
    CHECK(std::find(told.begin(), told.end(), "1 of the game's fonts written with the pack's letters") != told.end());
    writeBytes(cyrillic / "ui" / "sft" / "small0.sft", font);
    CHECK(!translateFiles(dir, nullptr, cyrillic, tmp / "cyrillic-files", cyrillicLayers, nullptr));
    CHECK(fileText(tmp / "cyrillic-files" / "ui" / "sft" / "small0.sft") == textOf(font));

    // Its English as its translation: nothing written, no layer.
    const stdfs::path same = tmp / "same";
    writePack(same, {{"ui/jkstrings.uni", "GUI_OK", "Test OK", "Test OK"}});
    std::vector<ContentFolderLayer> plain;
    CHECK(!translateFiles(dir, nullptr, same, tmp / "same-files", plain, nullptr));
    CHECK(plain.empty() && stdfs::is_empty(tmp / "same-files"));
    // No translation: nothing done.
    CHECK(!translateFiles(dir, nullptr, "", tmp / "none", plain, nullptr));
    CHECK(plain.empty() && !stdfs::exists(tmp / "none"));
}

} // namespace

static const reluva::test::Suite
    kSuite("sith.unit.translation",
           {
               {"text", [](const stdfs::path &) { testText(); }},
               {"fill", [](const stdfs::path &) { testFill(); }},
               {"overlong", [](const stdfs::path &) { testOverlong(); }},
               {"cut scenes", [](const stdfs::path &) { testOverlongSubtitles(); }},
               {"cut scenes of Mysteries of the Sith", [](const stdfs::path &) { testOverlongMotsSubtitles(); }},
               {"letters", [](const stdfs::path &) { testLetters(); }},
               {"fonts for text", [](const stdfs::path &) { testFontForText(); }},
               {"text files", testTextFiles},
               {"translate files", testTranslateFiles},
           });
