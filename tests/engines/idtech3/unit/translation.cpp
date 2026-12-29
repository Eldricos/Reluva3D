// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Elite Force's text for a translation pack (T19), with tables and fonts
// made in code: each kind of table's strings found as the game's readers
// take them, a translation written in their place, a table kept under its
// reader's limit, the fonts' letters, and the files laid over a mounted
// game, the menus' fields' grid among them.
//
//   reluva-tests idtech3.unit.translation

#include "engines/idtech3/eliteforce/translation.h"
#include "engines/idtech3/formats/shader.h"
#include "engines/registry.h"
#include "graphics/truetype.h"
#include "image/image.h"
#include "tests/support/test.h"
#include "tests/support/truetype_writer.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

using namespace reluva;
using namespace reluva::idtech3;
using namespace reluva::idtech3::eliteforce;

namespace {

namespace stdfs = std::filesystem;

using ByteList = std::vector<uint8_t>;

class Files : public Archive {
public:
    explicit Files(std::map<std::string, std::string> files) : _files(std::move(files)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, text] : _files)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return _files.count(std::string(name)) != 0; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto it = _files.find(std::string(name));
        if (it == _files.end())
            return Error::fail("no " + std::string(name));
        out.assign(it->second.begin(), it->second.end());
        return Error::success();
    }
    std::string describe() const override { return "test files"; }

private:
    std::map<std::string, std::string> _files;
};

// "key=english" for each line, in order.
std::vector<std::string> textOf(const std::string &file, const std::string &data) {
    std::vector<std::string> out;
    for (const TranslatableText &t : translationAdapter()->text(Files({{file, data}}))) {
        CHECK(t.key.file == file && t.key.column.empty() && t.font == "text");
        out.push_back(t.key.key + "=" + t.english);
    }
    return out;
}

using Lines = std::vector<std::string>;

void testText() {
    // Every string in order, numbered from 1: a "/" alone and an empty
    // one are places kept, comments of both kinds skipped, a line end
    // inside a string kept.
    CHECK(textOf("ext_data/mp_normaltext.dat",
                 "// \"not read\"\n\"Test one\" /* \"not read\" */\n\"/\"\n\"\"\n"
                 "\"Test four\"\n\"Test\nfive\"") == (Lines{"1=Test one", "4=Test four", "5=Test\nfive"}));
    // A NUL ends a string, as it ends the game's.
    CHECK(textOf("ext_data/mp_normaltext.dat", std::string("\"Test one\0rest\"", 15)) == (Lines{"1=Test one"}));
    // In twos: a button and its description.
    CHECK(textOf("ext_data/sp_buttontext.dat", "\"TEST A\" \"Test a\"\n\"/\" \"\"\n\"TEST C\" \"Test c\"\n") ==
          (Lines{"1=TEST A", "1 description=Test a", "3=TEST C", "3 description=Test c"}));
    // A key and its string; a key twice told apart by its place; Windows-1252.
    CHECK(textOf("ext_data/objectives.dat",
                 "OBJ_ONE \"Test one\"\nOBJ_TWO, \"Test caf\xe9\"\nOBJ_ONE \"Test again\"\n") ==
          (Lines{"OBJ_ONE=Test one", "OBJ_TWO,=Test caf\xc3\xa9", "OBJ_ONE #2=Test again"}));
    // A row's first strings are shown, the rest are commands.
    CHECK(textOf("ext_data/sp_holodeck.dat", "MAP1 \"Test garden\" \"Test line\" \"use test\" \"map test\"\n"
                                             "MAP2 \"Test range\" \"\" \"use range\"\n") ==
          (Lines{"MAP1=Test garden", "MAP1 2=Test line", "MAP2=Test range"}));
    CHECK(textOf("ext_data/sp_transporter.dat", "SITE1 \"Test bridge\" \"use bridge\"\n") ==
          (Lines{"SITE1=Test bridge"}));
    // Groups by their heads; a model, a sound, a menu's type and a
    // number aren't text.
    CHECK(textOf("ext_data/sp_library.dat", "MAINTOPIC1 \"Test tech\"\nMAINDESC \"Test about\"\n"
                                            "SUBTOPIC1 \"Test fighter\"\nSUBDESC \"Test desc\"\nSTARTTEXTY 114\n"
                                            "TEXT \"Test text\"\nMODEL \"models/test.md3\"\nSOUND \"sound/test.mp3\"\n"
                                            "SUBTOPIC2 \"Test pod\"\nTEXT \"Test pod text\"\n"
                                            "MAINTOPIC2 \"Test races\"\nSUBTOPIC1 \"Test avatar\"\n") ==
          (Lines{"MAINTOPIC1=Test tech", "MAINTOPIC1 MAINDESC=Test about", "MAINTOPIC1 SUBTOPIC1=Test fighter",
                 "MAINTOPIC1 SUBTOPIC1 SUBDESC=Test desc", "MAINTOPIC1 SUBTOPIC1 TEXT=Test text",
                 "MAINTOPIC1 SUBTOPIC2=Test pod", "MAINTOPIC1 SUBTOPIC2 TEXT=Test pod text", "MAINTOPIC2=Test races",
                 "MAINTOPIC2 SUBTOPIC1=Test avatar"}));
    CHECK(textOf("ext_data/sp_logs.dat", "LOG1 \"Test name\"\nMENUTYPE \"PERSONALLOG\"\nBUTTON1 \"53840.1\"\n"
                                         "TEXT1 \"Test log\"\nTEXTX 3\n") ==
          (Lines{"LOG1=Test name", "LOG1 BUTTON1=53840.1", "LOG1 TEXT1=Test log"}));
    // A block's string named by its item.
    CHECK(textOf("ext_data/items.dat", "{\nitemname ITM_TEST\nclassname weapon_test\npickupname \"Test gun\"\n}\n"
                                       "{\npickupname \"Test nameless\"\n}\n") == (Lines{"ITM_TEST=Test gun"}));
    // Files that aren't text, and a language's own copy, have none.
    const auto none = translationAdapter()->text(Files({{"ext_data/weapons.dat", "\"Test\"\n"},
                                                        {"ext_data/mp_normaltext_deutsch.dat", "\"Test\"\n"},
                                                        {"ext_data/fonts.dat", "{ }"}}));
    CHECK(none.empty());
    CHECK(translationAdapter()->table("ext_data/sp_logs.dat") == "sp_logs.tsv");
}

TranslationKey key(const std::string &file, const std::string &k) {
    return {file, k, ""};
}

std::string filled(const std::string &file, const std::string &data,
                   const std::map<TranslationKey, std::string> &applied, size_t *count = nullptr) {
    ByteList out;
    const ByteList in(data.begin(), data.end());
    CHECK(!translationAdapter()->fill(file, in, applied, out, count));
    return {out.begin(), out.end()};
}

void testFill() {
    const std::string file = "ext_data/mp_ingametext.dat";
    const std::string data = "// test\n\"Test one\"\t// after\n\"Test %d of %s\"\n\"Test three\"\n";
    size_t count = 0;
    // Written in its quotes; a quote an apostrophe, a line end a space,
    // letters in Windows-1252; the comment after it kept.
    CHECK(filled(file, data, {{key(file, "1"), "T\xc3\xa9st \"un\"\r\nnext\tend"}, {key(file, "3"), "Test three"}},
                 &count) == "// test\n\"T\xe9st 'un'  next end\"\t// after\n\"Test %d of %s\"\n\"Test three\"\n");
    // The English as its translation isn't counted.
    CHECK(count == 1);
    // Its arguments kept: in English otherwise.
    CHECK(filled(file, data, {{key(file, "2"), "Tęłť %s of %d"}}) == data);
    // and the strings after it written all the same.
    CHECK(filled(file, data, {{key(file, "2"), "Test %s"}, {key(file, "3"), "T\xc3\xa9st"}}) ==
          "// test\n\"Test one\"\t// after\n\"Test %d of %s\"\n\"T\xe9st\"\n");
    CHECK(filled(file, data, {{key(file, "2"), "T\xc3\xa9st %d / %s"}}) ==
          "// test\n\"Test one\"\t// after\n\"T\xe9st %d / %s\"\n\"Test three\"\n");
    // A percent sign that's no conversion is text, a translation's too.
    const std::string percent = "\"Test 75%/n done, 100% accurate, 5%%\"\n";
    CHECK(filled(file, percent, {{key(file, "1"), "T\xc3\xa9st 75 %/n fait, 100 % juste, 5%%"}}) ==
          "\"T\xe9st 75 %/n fait, 100 % juste, 5%%\"\n");
    CHECK(filled(file, percent, {{key(file, "1"), "Test %s"}}) == percent);
    const std::string done = "\"Test 100%% done\"\n";
    CHECK(filled(file, done, {{key(file, "1"), "Test % d"}}) == done);
    // Cut to what the game's parser keeps.
    const std::string longer = filled(file, data, {{key(file, "3"), std::string(kStringBytes + 5, 'x')}});
    CHECK(longer.find("\"" + std::string(kStringBytes, 'x') + "\"") != std::string::npos);
    CHECK(longer.find(std::string(kStringBytes + 1, 'x')) == std::string::npos);
    // A file that isn't a table comes back as it is.
    CHECK(filled("ext_data/weapons.dat", "\"Test\"", {{key("ext_data/weapons.dat", "1"), "x"}}) == "\"Test\"");
}

void testLimit() {
    // mp_ingametext's reader takes under 5,000 bytes (cgame.qvm 5121).
    const std::string file = "ext_data/mp_ingametext.dat";
    const std::string comment = "// " + std::string(1000, 'c') + "\n";
    std::string data;
    for (int i = 0; i < 5; ++i)
        data += comment + "\"Test " + std::to_string(i + 1) + "\"\n";
    const auto applying = [&](size_t size) {
        std::map<TranslationKey, std::string> applied;
        for (int i = 0; i < 5; ++i)
            applied[key(file, std::to_string(i + 1))] = std::string(size, char('a' + i));
        return applied;
    };
    // Over with its comments: written without them, line ends kept.
    size_t count = 0;
    std::string compact;
    for (int i = 0; i < 5; ++i)
        compact += "\"" + std::string(500, char('a' + i)) + "\"\n";
    CHECK(filled(file, data, applying(500), &count) == compact);
    CHECK(count == 5);
    CHECK(translationAdapter()->overlong(Files({{file, data}}), {}, applying(500)).empty());
    // Over even so: its last translation left in English.
    count = 0;
    std::string fewer;
    for (int i = 0; i < 4; ++i)
        fewer += "\"" + std::string(kStringBytes, char('a' + i)) + "\"\n";
    fewer += "\"Test 5\"\n";
    CHECK(filled(file, data, applying(kStringBytes), &count) == fewer);
    CHECK(count == 4);
    const auto over = translationAdapter()->overlong(Files({{file, data}}), {}, applying(kStringBytes));
    CHECK(over.size() == 1);
    if (over.size() == 1)
        CHECK(over[0].key == key(file, "5") &&
              over[0].detail == "ext_data/mp_ingametext.dat would be 10155 bytes, and its reader takes 4999: this "
                                "and the 0 translations after it shown in English");
    // Its reader takes one byte less than its limit: 4,999 fit, 5,000 don't.
    const std::string big = "// " + std::string(4000, 'c') + "\n\"Test\"\n";
    CHECK(filled(file, big, {{key(file, "1"), std::string(992, 'b')}}).size() == 4999);
    CHECK(filled(file, big, {{key(file, "1"), std::string(993, 'b')}}) == "\"" + std::string(993, 'b') + "\"\n");
    // A table with no limit found is written whole, comments and all.
    const std::string objectives = comment + "OBJ_A \"Test\"\n";
    CHECK(filled("ext_data/objectives.dat", objectives,
                 {{key("ext_data/objectives.dat", "OBJ_A"), std::string(kStringBytes, 'o')}}) ==
          comment + "OBJ_A \"" + std::string(kStringBytes, 'o') + "\"\n");
}

void testOverlong() {
    const std::string file = "ext_data/tactical.dat";
    const Files files({{file, "TACT_A \"Test %d of %d\"\nTACT_B \"Test b\"\nTACT_C \"Test c\"\n"}});
    const auto over = translationAdapter()->overlong(files, {},
                                                     {{key(file, "TACT_A"), "Test %s"},
                                                      {key(file, "TACT_B"), "Test \"b\""},
                                                      {key(file, "TACT_C"), std::string(kStringBytes + 3, 'c')}});
    CHECK(over.size() == 3);
    if (over.size() == 3) {
        CHECK(over[0].key.key == "TACT_A" && over[0].detail == "its % arguments (s) aren't the English's (dd): "
                                                               "shown in English");
        CHECK(over[1].key.key == "TACT_B" && over[1].detail.find("written as '") != std::string::npos);
        CHECK(over[2].key.key == "TACT_C" && over[2].detail == "3 bytes past the 1024 the game reads of a "
                                                               "string: cut short");
    }
    CHECK(translationAdapter()->overlong(files, {}, {{key(file, "TACT_B"), "Test bee"}}).empty());
}

// A fonts.dat of three fonts, each with `letters` (and nothing else).
std::string fontsOf(const std::vector<std::vector<int>> &letters) {
    std::string out = "// test fonts\n";
    for (const std::vector<int> &font : letters) {
        out += "{\n";
        for (int c = 0; c < 256; ++c) {
            const bool has = std::find(font.begin(), font.end(), c) != font.end();
            out += has ? "{ 1, 2, 7, }" : "{ 0, 0, -1, }";
            out += c % 5 == 4 ? "\t// ASCII " + std::to_string(c) + "\n" : "   ";
        }
        out += "}\n";
    }
    return out;
}

using Entries = std::map<int, FontEntry>;
constexpr const char *kPictures[] = {"gfx/2d/chars_tiny.tga", "gfx/2d/chars_medium.tga", "gfx/2d/chars_big.tga"};

// A font's picture, 256 square: each of `entries`' places a block, of
// ink (alpha 255) but for a clear pixel round it.
std::string pictureOf(const Entries &entries, int height) {
    image::Image img;
    img.w = img.h = 256;
    img.rgba.assign(256 * 256 * 4, 0);
    for (const auto &[code, e] : entries)
        for (int y = e.y + 1; y < e.y + height - 1; ++y)
            for (int x = e.x + 1; x < e.x + e.length - 1; ++x) {
                uint8_t *p = img.pixel(x, y);
                p[0] = p[1] = p[2] = p[3] = 255;
            }
    const std::vector<uint8_t> tga = image::encodeTga(img, true);
    return {tga.begin(), tga.end()};
}

// fonts.dat and the three pictures of fonts of `entries`.
std::map<std::string, std::string> fontFiles(const std::vector<Entries> &fonts) {
    std::map<std::string, std::string> out;
    std::string data;
    for (size_t i = 0; i < fonts.size(); ++i) {
        data += "{\n";
        for (int c = 0; c < 256; ++c) {
            const auto it = fonts[i].find(c);
            const FontEntry e = it == fonts[i].end() ? FontEntry{} : it->second;
            data += "{ " + std::to_string(e.x) + ", " + std::to_string(e.y) + ", " + std::to_string(e.length) + ", }\n";
        }
        data += "}\n";
        out[kPictures[i]] = pictureOf(fonts[i], kFontHeights[i]);
    }
    out["ext_data/fonts.dat"] = data;
    return out;
}

// A picture's alpha at (x, y).
int alphaAt(const std::vector<uint8_t> &tga, int x, int y) {
    image::Image img;
    CHECK(!image::decode(tga, img));
    return img.w == 256 && img.h == 256 ? img.pixel(x, y)[3] : -1;
}

// Whether two places of two pictures, `rows` high, have the same pixels.
bool samePixels(const std::string &a, const FontEntry &at, const std::vector<uint8_t> &b, const FontEntry &bt,
                int rows) {
    image::Image one;
    image::Image two;
    if (image::decode(std::vector<uint8_t>(a.begin(), a.end()), one) || image::decode(b, two) ||
        at.length != bt.length || at.length <= 0)
        return false;
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < at.length; ++x)
            if (!std::equal(one.pixel(at.x + x, at.y + y), one.pixel(at.x + x, at.y + y) + 4,
                            two.pixel(bt.x + x, bt.y + y)))
                return false;
    return true;
}

// A TrueType font of H, Н and Ж, boxes of different widths, and Ё, a box
// taller than H.
std::vector<uint8_t> zheFont() {
    const auto box = [](int x1, int advance, int top = 700) {
        return test::TestGlyph{{{0, 0}, {0, top}, {x1, top}, {x1, 0}}, {3}, {}, advance};
    };
    return test::testFont({box(400, 500), box(500, 600, 1000), box(700, 800), box(400, 500)}, {}, {}, {},
                          {'H', 0x401, 0x416, 0x41d}, 800, -200);
}

void testFontsForText() {
    // tiny has capitals only, its small letters at theirs; Windows-1252's
    // Æ and é of their own, far from the rest.
    const std::vector<Entries> fonts = {{{'H', {0, 0, 5}},
                                         {'h', {0, 0, 5}},
                                         {'T', {6, 0, 4}},
                                         {'t', {6, 0, 4}},
                                         {0xc6, {200, 100, 6}},
                                         {0xe6, {200, 100, 6}}},
                                        {{'H', {0, 0, 7}}, {'e', {8, 0, 6}}, {0xe9, {200, 100, 6}}},
                                        {{'H', {0, 0, 9}}}};
    const std::map<std::string, std::string> given = fontFiles(fonts);
    const Files files(given);
    auto made = std::make_shared<ttf::Font>();
    CHECK(!made->load(zheFont()));
    const FontLettering cyrillic{text::CodePage::kWindows1251, text::CodePage::kWindows1252, made};
    FontsForText out;
    CHECK(!fontsForText(files, cyrillic, out));
    CHECK(out.changed && out.entries.size() == 3 && out.pictures.size() == 3);
    CHECK(out.unplaced == (std::vector<int>{0, 0, 0}));
    if (out.entries.size() == 3 && out.pictures.size() == 3) {
        for (size_t i = 0; i < 3; ++i) {
            const std::vector<FontEntry> &e = out.entries[i];
            // H kept: its pixels, wherever the picture packed again has it.
            CHECK(samePixels(given.at(kPictures[i]), fonts[i].at('H'), out.pictures[i], e['H'], kFontHeights[i]));
            // Ж (0xC6 in Windows-1251) made, in room clear of H, inked
            // white, with a clear column each side.
            const FontEntry zhe = e[0xc6];
            CHECK(zhe.length > 0 && zhe.length != 6 && zhe.y + kFontHeights[i] <= 256);
            CHECK(zhe.y >= kFontHeights[i] + 1 || zhe.x > fonts[i].at('H').length);
            bool inked = false;
            for (int y = zhe.y; y < zhe.y + kFontHeights[i]; ++y)
                for (int x = zhe.x; x < zhe.x + zhe.length; ++x)
                    inked = inked || alphaAt(out.pictures[i], x, y) > 0;
            CHECK(inked);
            for (int y = zhe.y; y < zhe.y + kFontHeights[i]; ++y)
                CHECK((zhe.x == 0 || alphaAt(out.pictures[i], zhe.x - 1, y) == 0) &&
                      (zhe.x + zhe.length == 256 || alphaAt(out.pictures[i], zhe.x + zhe.length, y) == 0));
        }
        // ж at Ж's place in the capitals' font; none in medium, which has
        // small letters and the TrueType hasn't got ж.
        CHECK(out.entries[0][0xe6] == out.entries[0][0xc6] && out.entries[1][0xe6].length == -1);
        CHECK(out.entries[0]['t'] == out.entries[0]['T'] &&
              samePixels(given.at(kPictures[0]), fonts[0].at('T'), out.pictures[0], out.entries[0]['T'], 10));
        // й (0xE9): none, and é's place cleared.
        CHECK(out.entries[1][0xe9].length == -1 &&
              samePixels(given.at(kPictures[1]), fonts[1].at('e'), out.pictures[1], out.entries[1]['e'], 16));
        CHECK(alphaAt(out.pictures[1], 202, 103) == 0);
        // Н (0xCD), made as H is: the game draws tiny's 0xCD two rows
        // more, from three higher, so it's H's rows three down in its place.
        const FontEntry en = out.entries[0][0xcd];
        CHECK(en.length > 0 && en.y + 12 <= 256);
        CHECK(alphaAt(out.pictures[0], en.x + 2, en.y + 3) == 0 &&
              alphaAt(out.pictures[0], en.x + 2, en.y + 4) == 255 &&
              alphaAt(out.pictures[0], en.x + 2, en.y + 11) == 255);
        // Ё (0xA8), drawn in the font's rows only: what it has above H is cut.
        CHECK(out.entries[0][0xa8].length > 0 && out.cut[0] == 1);
    }
    // What was written reads back the same, its own letters kept.
    std::map<std::string, std::string> written{{"ext_data/fonts.dat", out.fonts}};
    for (size_t i = 0; i < out.pictures.size(); ++i)
        written[kPictures[i]] = std::string(out.pictures[i].begin(), out.pictures[i].end());
    FontsForText again;
    CHECK(!fontsForText(Files(written), {text::CodePage::kWindows1251, text::CodePage::kWindows1251, made}, again));
    CHECK(!again.changed && again.entries == out.entries);

    // The game's own code page and no TrueType: all as it was.
    FontsForText same;
    CHECK(!fontsForText(files, {}, same));
    CHECK(!same.changed && same.entries.size() == 3);
    if (same.entries.size() == 3)
        CHECK(same.entries[0][0xc6] == fonts[0].at(0xc6) && same.entries[1][0xe9] == fonts[1].at(0xe9));

    // No room left in big: Ж, Н and Ё are none, and counted.
    Entries full;
    for (int band = 0; band < 10; ++band)
        full['A' + band] = {0, band * 24, 256};
    FontsForText crowded;
    const std::map<std::string, std::string> crowdedFiles = fontFiles({fonts[0], fonts[1], full});
    CHECK(!fontsForText(Files(crowdedFiles), cyrillic, crowded));
    CHECK(crowded.unplaced.size() == 3 && crowded.unplaced[2] == 3 && crowded.unplaced[0] == 0);
    if (crowded.entries.size() == 3)
        CHECK(crowded.entries[2][0xc6].length == -1 && samePixels(crowdedFiles.at(kPictures[2]), full.at('H'),
                                                                  crowded.pictures[2], crowded.entries[2]['H'], 24));
    // Shelves a row apart.
    if (crowded.entries.size() == 3)
        CHECK(crowded.entries[2]['B'].y - crowded.entries[2]['A'].y == 25);

    // Room on the last shelf for one, then two, of the letters added: the
    // alphabet first, the tallest first (Н, drawn 27 rows at 0xCD, then Ж).
    if (out.entries.size() == 3) {
        const int wideZhe = out.entries[2][0xc6].length;
        const int wideEn = out.entries[2][0xcd].length;
        for (const int fit : {1, 2}) {
            Entries some;
            for (int band = 0; band < 9; ++band)
                some['A' + band] = {0, band * 24, 256};
            some['J'] = {0, 216, 256 - fit - wideEn - (fit == 2 ? wideZhe : 0)};
            FontsForText room;
            CHECK(!fontsForText(Files(fontFiles({fonts[0], fonts[1], some})), cyrillic, room));
            if (room.entries.size() == 3)
                CHECK(room.entries[2][0xcd].length > 0 && (room.entries[2][0xc6].length > 0) == (fit == 2) &&
                      room.entries[2][0xa8].length == -1 && room.unplaced[2] == 3 - fit);
        }
    }

    // Fonts it can't read.
    std::map<std::string, std::string> tooSmall = fontFiles(fonts);
    image::Image img;
    img.w = img.h = 128;
    img.rgba.assign(128 * 128 * 4, 0);
    const std::vector<uint8_t> tga = image::encodeTga(img, true);
    tooSmall[kPictures[1]] = std::string(tga.begin(), tga.end());
    CHECK(fontsForText(Files(tooSmall), cyrillic, out));
    std::map<std::string, std::string> missing = fontFiles(fonts);
    missing.erase(kPictures[2]);
    CHECK(fontsForText(Files(missing), cyrillic, out));
    CHECK(fontsForText(Files({}), cyrillic, out));
}

// The fields' grid: a byte's cell 16 square, its left 8 columns drawn;
// each of `cells` ink in its columns 1 to 5 from its first row to its
// last, and `extra` more ink in a cell's rows and columns.
struct GridInk {
    int first;
    int last;
};
std::string gridPicture(const std::map<int, GridInk> &cells, const std::map<int, GridInk> &accents = {}) {
    image::Image img;
    img.w = img.h = 256;
    img.rgba.assign(256 * 256 * 4, 0);
    const auto ink = [&img](int code, int first, int last, int left, int right) {
        for (int y = first; y <= last; ++y)
            for (int x = left; x <= right; ++x) {
                uint8_t *p = img.pixel(code % 16 * 16 + x, code / 16 * 16 + y);
                p[0] = p[1] = p[2] = p[3] = 255;
            }
    };
    for (const auto &[code, rows] : cells)
        ink(code, rows.first, rows.last, 1, 5);
    for (const auto &[code, rows] : accents)
        ink(code, rows.first, rows.last, 3, 4);
    const std::vector<uint8_t> tga = image::encodeTga(img, true);
    return {tga.begin(), tga.end()};
}

// A cell's drawn columns' alpha, by row.
std::vector<std::vector<int>> gridCell(const std::vector<uint8_t> &tga, int code) {
    image::Image img;
    std::vector<std::vector<int>> out(16, std::vector<int>(8, -1));
    if (image::decode(tga, img) || img.w != 256 || img.h != 256)
        return out;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 8; ++x)
            out[size_t(y)][size_t(x)] = img.pixel(code % 16 * 16 + x, code / 16 * 16 + y)[3];
    return out;
}

bool rowInked(const std::vector<std::vector<int>> &cell, int row) {
    return std::any_of(cell[size_t(row)].begin(), cell[size_t(row)].end(), [](int a) { return a > 0; });
}

void testCharsGridForText() {
    // Z and E capitals from the cell's second row, as the game's, and É
    // squashed under its accent; á with its accent above its a; £ at
    // 0xA3, Windows-1250's Ł, which isn't built.
    const std::map<int, GridInk> cells{{'Z', {1, 14}},  {'E', {1, 14}},  {'a', {6, 14}},
                                       {0xe1, {6, 14}}, {0xc9, {3, 14}}, {0xa3, {2, 14}}};
    const std::string grid = gridPicture(cells, {{0xe1, {2, 3}}, {0xc9, {0, 1}}});
    const std::vector<uint8_t> given(grid.begin(), grid.end());
    const Files files({{"gfx/2d/charsgrid_med.tga", grid}});
    CharsGridForText out;
    CHECK(!charsGridForText(files, {text::CodePage::kWindows1250, text::CodePage::kWindows1252, nullptr}, out));
    CHECK(out.changed && out.picture != given);
    // Ź (0x8F): Z with á's acute above it, a clear row between, squeezed
    // into the cell from its second row to Z's last.
    const auto zAcute = gridCell(out.picture, 0x8f);
    CHECK(!rowInked(zAcute, 0) && rowInked(zAcute, 1) && rowInked(zAcute, 14) && !rowInked(zAcute, 15));
    bool gap = false;
    for (int y = 2; y < 8; ++y)
        gap = gap || !rowInked(zAcute, y);
    CHECK(gap);
    CHECK(zAcute[1][3] > 0 && zAcute[1][1] == 0);
    // The game's own á and Z as they are; Ł has no glyph, so none is drawn.
    CHECK(gridCell(out.picture, 0xe1) == gridCell(given, 0xe1) && gridCell(out.picture, 'Z') == gridCell(given, 'Z'));
    const auto stroke = gridCell(out.picture, 0xa3);
    CHECK(std::none_of(stroke.begin(), stroke.end(), [](const std::vector<int> &row) {
        return std::any_of(row.begin(), row.end(), [](int a) { return a != 0; });
    }));
    CHECK(out.missing > 0);

    // The game's own letters: nothing changed, the picture as it was.
    CharsGridForText same;
    CHECK(!charsGridForText(files, {}, same));
    CHECK(!same.changed && same.picture == given);
    // No grid, or one of another size, can't be written.
    CHECK(charsGridForText(Files({}), {}, same));
    image::Image small;
    small.w = small.h = 128;
    small.rgba.assign(128 * 128 * 4, 0);
    const std::vector<uint8_t> smallTga = image::encodeTga(small, true);
    CHECK(charsGridForText(Files({{"gfx/2d/charsgrid_med.tga", std::string(smallTga.begin(), smallTga.end())}}), {},
                           same));
}

void testLetters() {
    TranslationFonts fonts;
    const std::string data = fontsOf({{32, 'a', 0xe9, 0x9f}, {32, 'a', 0xe9, 0x9f}, {32, 'a', 0x9f}});
    // The fonts' pictures, blank.
    std::map<std::string, std::string> files = fontFiles({{}, {}, {}});
    files["ext_data/fonts.dat"] = data;
    CHECK(!translationAdapter()->letters(Files(files), false, fonts));
    CHECK(fonts.size() == 4);
    if (fonts.size() == 4) {
        CHECK(fonts.at("tiny")(U'a') && fonts.at("tiny")(U' ') && fonts.at("medium")(0xe9));
        CHECK(!fonts.at("tiny")(U'b'));
        // Byte 0x9f is Windows-1252's Ÿ.
        CHECK(fonts.at("big")(0x178) && !fonts.at("big")(0x9f));
        CHECK(!fonts.at("big")(0xe9));
        // Where all three have it.
        CHECK(fonts.at("text")(U'a') && fonts.at("text")(0x178) && !fonts.at("text")(0xe9));
        // Not in Windows-1252 at all.
        CHECK(!fonts.at("text")(0x142));
    }
    // A Greek pack's: 0xE9 is ι in Windows-1253, which these fonts drew
    // as é, so neither is drawn; nor is Ÿ, at 0x9F in no Greek letter.
    TranslationFonts greek;
    CHECK(!translationAdapter()->forScript(TranslationScript::kGreek)->letters(Files(files), false, greek));
    if (greek.size() == 4)
        CHECK(greek.at("medium")(U'a') && !greek.at("medium")(0x3b9) && !greek.at("medium")(0xe9) &&
              !greek.at("big")(0x178));
    CHECK(translationAdapter()->letters(Files({}), false, fonts));
    CHECK(translationAdapter()->letters(Files({{"ext_data/fonts.dat", data}}), false, fonts));
    CHECK(translationAdapter()->letters(Files({{"ext_data/fonts.dat", "{ { 1, 2, } }"}}), false, fonts));
    std::string four = fontsOf({{32}, {32}, {32}});
    four.replace(four.find("{ 0, 0, -1, }"), 13, "{ 0, 0, -1, 4, }");
    files["ext_data/fonts.dat"] = four;
    CHECK(translationAdapter()->letters(Files(files), false, fonts));
    files["ext_data/fonts.dat"] = fontsOf({{32}, {32}});
    CHECK(translationAdapter()->letters(Files(files), false, fonts));
}

void writeText(const stdfs::path &path, const std::string &text) {
    stdfs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string read(const Archive &files, const std::string &name) {
    std::vector<uint8_t> bytes;
    CHECK(!files.read(name, bytes));
    return {bytes.begin(), bytes.end()};
}

std::string read(const SearchSet &set, const std::string &name) {
    std::vector<uint8_t> bytes;
    CHECK(!set.read(name, bytes));
    return {bytes.begin(), bytes.end()};
}

void writePack(const stdfs::path &folder, const std::string &table, const std::vector<std::vector<std::string>> &rows,
               const std::string &language = "fr") {
    writeText(folder / "reluva.mod.ini", "[mod]\nschema = 1\nid = stvef.test\nname = Test\ntype = translation\n"
                                         "[compatibility]\nengine = idtech3\ngame = stvef\n[translation]\nlanguage = " +
                                             language + "\n");
    std::string lines;
    for (const auto &row : rows)
        lines += row[0] + "\t" + row[1] + "\t\t" + row[2] + "\t" + row[3] + "\n";
    writeText(folder / table, "file\tkey\tcolumn\tenglish\ttranslation\n" + lines);
}

void testTranslateMounted(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "game" / "BaseEF";
    const std::string normal = "\"Test one\"\n\"Test two\"\n";
    writeText(game / "ext_data" / "mp_normaltext.dat", normal);
    writeText(game / "ext_data" / "mp_normaltext_deutsch.dat", "\"Test eins\"\n");
    writeText(game / "ext_data" / "fonts.dat", fontsOf({{32, 'T'}, {32, 'T'}, {32, 'T'}}));
    writeText(game / "gfx" / "2d" / "chars_big.tga", "game picture");
    const auto mount = [&](SearchSet &set) {
        auto files = std::make_unique<DirectoryArchive>();
        CHECK(!files->open(game));
        set.add(std::move(files), 1);
    };

    const stdfs::path pack = tmp / "pack";
    writePack(pack, "mp_normaltext.tsv", {{"ext_data/mp_normaltext.dat", "2", "Test two", "Tęłť deux"}});
    // Its own fonts, read in the game's place, but not a table whole.
    writeText(pack / "ext_data" / "fonts.dat", fontsOf({{32, 'T', 0xe9}, {32, 'T', 0xe9}, {32, 'T', 0xe9}}));
    writeText(pack / "gfx" / "2d" / "chars_big.tga", "pack picture");
    writeText(pack / "gfx" / "2d" / "chars_other.tga", "not the game's");
    writeText(pack / "ext_data" / "mp_ingametext.dat", "\"Test whole\"\n");
    SearchSet set;
    mount(set);
    std::vector<std::string> told;
    CHECK(!translateMounted(set, nullptr, pack, &told));
    CHECK(set.size() == 2 && !told.empty());
    // Letters Windows-1252 hasn't got are '?'.
    CHECK(read(set, "ext_data/mp_normaltext.dat") == "\"Test one\"\n\"T??? deux\"\n");
    CHECK(read(set, "ext_data/mp_normaltext_deutsch.dat") == "\"Test eins\"\n");
    CHECK(read(set, "gfx/2d/chars_big.tga") == "pack picture");
    CHECK(read(set, "ext_data/fonts.dat").find("{ 1, 2, 7, }") != std::string::npos);
    CHECK(!set.has("gfx/2d/chars_other.tga") && !set.has("ext_data/mp_ingametext.dat"));
    const std::vector<const Archive *> archives = set.archives();
    CHECK(archives.size() == 2 && archives[0]->has("ext_data/mp_normaltext.dat") &&
          !archives[0]->has("ext_data/mp_normaltext_deutsch.dat"));

    // Its English as its translation: nothing added.
    const stdfs::path same = tmp / "same";
    writePack(same, "mp_normaltext.tsv", {{"ext_data/mp_normaltext.dat", "2", "Test two", "Test two"}});
    SearchSet plain;
    mount(plain);
    CHECK(!translateMounted(plain, nullptr, same, nullptr));
    CHECK(plain.size() == 1 && read(plain, "ext_data/mp_normaltext.dat") == normal);
    CHECK(!plain.has("scripts/reluva_translation.shader"));
    // No translation: nothing done.
    CHECK(!translateMounted(plain, nullptr, "", nullptr));
    CHECK(plain.size() == 1);
    // A pack that can't be read is an error.
    CHECK(translateMounted(plain, nullptr, tmp / "missing", nullptr));

    // A Cyrillic pack with no fonts of its own: the game's, made for its
    // letters by its font.ttf, laid over with the tables.
    const stdfs::path cyr = tmp / "game-cyr" / "BaseEF";
    for (const auto &[name, text] :
         fontFiles({{{'H', {0, 0, 5}}}, {{'H', {0, 0, 7}}}, {{'H', {0, 0, 9}}, {'T', {10, 0, 9}}}}))
        writeText(cyr / name, text);
    writeText(cyr / "ext_data" / "mp_normaltext.dat", normal);
    writeText(cyr / "gfx" / "2d" / "charsgrid_med.tga", gridPicture({{'H', {1, 14}}}));
    const stdfs::path ru = tmp / "ru";
    writePack(ru, "mp_normaltext.tsv", {{"ext_data/mp_normaltext.dat", "2", "Test two", "Тест Ж"}}, "ru");
    const std::vector<uint8_t> ttf = zheFont();
    writeText(ru / "font.ttf", std::string(ttf.begin(), ttf.end()));
    SearchSet withLetters;
    auto cyrFiles = std::make_unique<DirectoryArchive>();
    CHECK(!cyrFiles->open(cyr));
    withLetters.add(std::move(cyrFiles), 1);
    told.clear();
    CHECK(!translateMounted(withLetters, nullptr, ru, &told));
    CHECK(std::find(told.begin(), told.end(), "The game's fonts written with the pack's letters") != told.end());
    // The fields' grid made for the pack, and a shader repeating it in t,
    // for ui.qvm's rows of bytes past 0x7F.
    CHECK(std::find(told.begin(), told.end(), "The fields' letters written with the pack's") != told.end());
    std::vector<uint8_t> grid;
    CHECK(!withLetters.read("gfx/2d/charsgrid_med.tga", grid) && rowInked(gridCell(grid, 0xc6), 8));
    std::vector<ShaderDef> defs;
    CHECK(!parseShaderFile(read(withLetters, "scripts/reluva_translation.shader"), "translation", defs));
    CHECK(defs.size() == 1 && defs[0].name == "gfx/2d/charsgrid_med" && defs[0].noMipmaps &&
          defs[0].stages.size() == 1 && !defs[0].stages[0].clamp);
    std::vector<uint8_t> big;
    CHECK(!withLetters.read("gfx/2d/chars_big.tga", big) && alphaAt(big, 2, 3) == 255);
    // T kept at its place, Ж (0xC6) given one.
    FontsForText readBack;
    std::map<std::string, std::string> writtenFonts{{"ext_data/fonts.dat", read(withLetters, "ext_data/fonts.dat")}};
    for (const char *picture : kPictures)
        writtenFonts[picture] = read(withLetters, picture);
    CHECK(!fontsForText(Files(writtenFonts), {text::CodePage::kWindows1251, text::CodePage::kWindows1251, nullptr},
                        readBack));
    CHECK(readBack.entries.size() == 3);
    if (readBack.entries.size() == 3)
        CHECK(readBack.entries[2]['T'] == (FontEntry{10, 0, 9}) && readBack.entries[2][0xc6].length > 0);
    // The game's own when the pack brings fonts.dat.
    writeText(ru / "ext_data" / "fonts.dat", fontsOf({{32, 'T'}, {32, 'T'}, {32, 'T'}}));
    SearchSet packFonts;
    auto again = std::make_unique<DirectoryArchive>();
    CHECK(!again->open(cyr));
    packFonts.add(std::move(again), 1);
    CHECK(!translateMounted(packFonts, nullptr, ru, nullptr));
    CHECK(read(packFonts, "ext_data/fonts.dat") == fontsOf({{32, 'T'}, {32, 'T'}, {32, 'T'}}));
    std::ifstream gameBig(cyr / "gfx" / "2d" / "chars_big.tga", std::ios::binary);
    CHECK(read(packFonts, "gfx/2d/chars_big.tga") ==
          std::string(std::istreambuf_iterator<char>(gameBig), std::istreambuf_iterator<char>()));

    // The game's text as the tools read it.
    auto shared = std::make_shared<SearchSet>();
    mount(*shared);
    const auto files = textFiles(shared);
    CHECK(files->list() ==
          (std::vector<std::string>{"ext_data/mp_normaltext.dat", "ext_data/fonts.dat", "gfx/2d/chars_big.tga"}));
    CHECK(read(*files, "ext_data/mp_normaltext.dat") == normal);
    std::vector<uint8_t> bytes;
    CHECK(files->read("ext_data/mp_normaltext_deutsch.dat", bytes));
}

void testEngine(const stdfs::path &tmp) {
    const MetaEngine *engine = findEngine("idtech3");
    CHECK(engine && engine->contentSupport().translations);
    if (!engine)
        return;
    writeText(tmp / "game" / "BaseEF" / "ext_data" / "mp_itemnames.dat", "WEAPON_TEST \"Test phaser\"\n");
    writeText(tmp / "over" / "BaseEF" / "ext_data" / "objectives.dat", "OBJ_TEST \"Test objective\"\n");
    GameTarget target;
    target.engineId = "idtech3";
    target.gameId = "stvef";
    target.path = tmp / "game";
    std::unique_ptr<Archive> files;
    std::shared_ptr<const TranslationAdapter> adapter;
    CHECK(!engine->translationFiles(target, {tmp / "over"}, files, adapter));
    if (files && adapter) {
        const auto text = adapter->text(*files);
        CHECK(text.size() == 2);
        if (text.size() == 2)
            CHECK(text[0].english == "Test phaser" && text[1].english == "Test objective");
    }
    target.gameId = "q3a";
    CHECK(engine->translationFiles(target, {}, files, adapter));
}

} // namespace

static const reluva::test::Suite kSuite("idtech3.unit.translation",
                                        {
                                            {"text", [](const stdfs::path &) { testText(); }},
                                            {"fill", [](const stdfs::path &) { testFill(); }},
                                            {"limit", [](const stdfs::path &) { testLimit(); }},
                                            {"overlong", [](const stdfs::path &) { testOverlong(); }},
                                            {"letters", [](const stdfs::path &) { testLetters(); }},
                                            {"fonts for text", [](const stdfs::path &) { testFontsForText(); }},
                                            {"fields' grid", [](const stdfs::path &) { testCharsGridForText(); }},
                                            {"translate mounted", testTranslateMounted},
                                            {"engine", testEngine},
                                        });
