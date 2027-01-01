// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Need for Speeds' text for a translation pack (T31): their text
// tables written back, their .ffn fonts written with a pack's letters,
// NFS III's titles' alphabet and its copy of arial10b, the language an
// install reads, and a made install's files written for a pack.
//
//   reluva-tests nfs.unit.translation

#include "common/stream.h"
#include "common/text.h"
#include "engines/nfs/folders.h"
#include "engines/nfs/formats/ffn.h"
#include "engines/nfs/formats/fsh.h"
#include "engines/nfs/formats/text_table.h"
#include "engines/nfs/formats/viv.h"
#include "engines/nfs/translation.h"
#include "graphics/text_letters.h"
#include "graphics/truetype.h"
#include "tests/support/test.h"
#include "tests/support/truetype_writer.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::nfs;

namespace stdfs = std::filesystem;

namespace {

using Bytes = std::vector<uint8_t>;

void put16(Bytes &b, unsigned v) {
    b.push_back(uint8_t(v));
    b.push_back(uint8_t(v >> 8));
}

void put32(Bytes &b, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        b.push_back(uint8_t(v >> (8 * i)));
}

Bytes bytesOf(const std::string &s) {
    return {s.begin(), s.end()};
}

bool put(const stdfs::path &path, const Bytes &bytes) {
    stdfs::create_directories(path.parent_path());
    return writeFile(path, bytes);
}

// A glyph of a made .ffn: its 4-bit pixels, a row at a time.
struct TestGlyph {
    int width = 0;
    int height = 0;
    int advance = 0;
    int offsetX = 0;
    int offsetY = 0;
    std::vector<uint8_t> pixels;
};

// An .ffn of `glyphs`, laid side by side in its 4-bit atlas, each from a
// column of 8.
Bytes ffn(const std::map<uint8_t, TestGlyph> &glyphs, int lineHeight) {
    int width = 0;
    int height = 1;
    for (const auto &[code, g] : glyphs) {
        width += (g.width + 8) / 8 * 8;
        height = std::max(height, g.height);
    }
    width = std::max(width, 8);
    Bytes b = {'F', 'N', 'T', 'F'};
    put32(b, 0);
    put16(b, 100);
    put16(b, unsigned(glyphs.size()));
    put16(b, 0);
    put16(b, 0);
    put16(b, 0);
    b.push_back(uint8_t(lineHeight));
    b.push_back(0);
    put16(b, 32);
    b.resize(28, 0);
    const auto atlas = uint32_t(32 + 11 * glyphs.size() + 3) / 4 * 4;
    put32(b, atlas);
    int x = 0;
    for (const auto &[code, g] : glyphs) {
        put16(b, code);
        b.push_back(uint8_t(g.width));
        b.push_back(uint8_t(g.height));
        put16(b, unsigned(x));
        put16(b, 0);
        b.push_back(uint8_t(g.advance));
        b.push_back(uint8_t(int8_t(g.offsetX)));
        b.push_back(uint8_t(int8_t(g.offsetY)));
        x += (g.width + 8) / 8 * 8;
    }
    b.resize(atlas, 0);
    b.push_back(0x7a);
    b.insert(b.end(), {0, 0, 0});
    put16(b, unsigned(width));
    put16(b, unsigned(height));
    b.resize(b.size() + 8, 0);
    const size_t pixelsAt = b.size();
    b.resize(pixelsAt + size_t(width) * size_t(height) / 2, 0);
    x = 0;
    for (const auto &[code, g] : glyphs) {
        for (int row = 0; row < g.height; ++row)
            for (int col = 0; col < g.width; ++col) {
                const size_t i = size_t(row) * size_t(width) + size_t(x + col);
                const uint8_t v = g.pixels[size_t(row) * size_t(g.width) + size_t(col)];
                b[pixelsAt + i / 2] |= uint8_t(i % 2 == 0 ? v << 4 : v);
            }
        x += (g.width + 8) / 8 * 8;
    }
    const auto size = uint32_t(b.size());
    for (int i = 0; i < 4; ++i)
        b[4 + size_t(i)] = uint8_t(size >> (8 * i));
    return b;
}

TestGlyph box(int width, int height, int advance, uint8_t value = 15) {
    return {width, height, advance, 0, 2, std::vector<uint8_t>(size_t(width) * size_t(height), value)};
}

// A to Z's and a to z's glyph in the game's fonts, as far as made letters
// need them: a box of level 13 (221) under four rows of a paler edge, the
// commonest level.
TestGlyph letterGlyph() {
    TestGlyph g = box(4, 7, 5, 13);
    std::fill(g.pixels.begin(), g.pixels.begin() + 16, uint8_t(4));
    return g;
}

// The game's fonts: A to Z and a to z (an H among them), a space, and the
// extra glyphs given; the letters `top` rows below the line's top.
Bytes letterFont(std::map<uint8_t, TestGlyph> extra = {}, int top = 2) {
    std::map<uint8_t, TestGlyph> glyphs = std::move(extra);
    for (const uint32_t c : test::asciiLetters()) {
        TestGlyph g = letterGlyph();
        g.offsetY = top;
        glyphs.emplace(uint8_t(c), g);
    }
    glyphs.emplace(' ', TestGlyph{1, 1, 3, 0, 0, {0}});
    return ffn(glyphs, top + 9);
}

std::shared_ptr<ttf::Font> madeFont(const std::vector<uint32_t> &more) {
    std::vector<uint32_t> codes = test::asciiLetters();
    codes.insert(codes.end(), more.begin(), more.end());
    auto made = std::make_shared<ttf::Font>();
    CHECK(!made->load(test::boxFont(codes)));
    return made;
}

std::vector<uint8_t> pictureOf(const Font &font, uint8_t code) {
    const Font::Glyph &g = font.glyphs[code];
    std::vector<uint8_t> out;
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x)
            out.push_back(font.coverage[size_t(g.y + y) * size_t(font.atlasWidth) + size_t(g.x + x)]);
    return out;
}

void testTextTable() {
    // NFS II SE's: each string's place kept.
    TextTable placed;
    placed.strings = {"Test one", "", "Test \xe9"};
    placed.places = {{18, 10, 20, 1, 2, 0}, {36, 320, 400, 0, 0, 2}, {16, 600, 5, 3, 4, 5}};
    Bytes bytes = writeTextTable(placed);
    TextTable back;
    CHECK(!parseTextTable(bytes, back));
    CHECK(back.strings == placed.strings && back.places.size() == 3);
    if (back.places.size() == 3) {
        CHECK(back.places[1].fontSize == 36 && back.places[1].x == 320 && back.places[1].y == 400);
        CHECK(back.places[1].style == 2 && back.places[2].colour == 3 && back.places[2].pickedColour == 4);
    }
    // Written again, the same bytes.
    CHECK(writeTextTable(back) == bytes);

    // NFS III's: strings alone.
    TextTable plain;
    plain.strings = {"Test", "Test two", ""};
    bytes = writeTextTable(plain);
    CHECK(!parseTextTable(bytes, back) && back.strings == plain.strings && back.places.empty());
    CHECK(writeTextTable(back) == bytes);
}

void testFontWriting() {
    const Bytes font = ffn({{'A', box(2, 2, 3)}, {'B', TestGlyph{1, 1, 2, 0, 1, {8}}}}, 9);
    Font before;
    CHECK(!parseFont(font, before));

    // 'A' given a new picture, 'C' added; 'B' kept where it was.
    std::map<uint8_t, FontGlyphPicture> pictures;
    pictures['A'] = {3, 2, {255, 0, 128, 0, 255, 0}, 4, 1, -1};
    pictures['C'] = {2, 1, {17, 34}, 3, 0, 2};
    Bytes out;
    CHECK(!writeFontGlyphs(font, pictures, out));
    Font after;
    CHECK(!parseFont(out, after));
    CHECK(after.lineHeight == 9 && after.has('A') && after.has('B') && after.has('C'));
    CHECK(after.glyphs['B'].x == before.glyphs['B'].x && after.glyphs['B'].y == before.glyphs['B'].y);
    CHECK(pictureOf(after, 'B') == pictureOf(before, 'B'));
    // 4 bits a pixel, rounded: 128 is 8 of 15.
    CHECK(pictureOf(after, 'A') == (std::vector<uint8_t>{255, 0, 136, 0, 255, 0}));
    CHECK(pictureOf(after, 'C') == (std::vector<uint8_t>{17, 34}));
    CHECK(after.glyphs['A'].advance == 4 && after.glyphs['A'].offsetX == 1 && after.glyphs['A'].offsetY == -1);
    CHECK(after.glyphs['C'].advance == 3 && after.glyphs['C'].offsetY == 2);
    // Below the old atlas, each from a column of 8.
    CHECK(after.glyphs['A'].y >= before.atlasHeight && after.glyphs['C'].y >= before.atlasHeight);
    CHECK(after.glyphs['A'].x % 8 == 0 && after.glyphs['C'].x % 8 == 0 && after.glyphs['A'].x != after.glyphs['C'].x);
    // The header's size as the retail fonts': the header, the records and
    // the atlas, not the bytes between (arial10b's is 11 short of its
    // file); the atlas's place on 4 bytes.
    const uint32_t size = uint32_t(out[4]) | uint32_t(out[5]) << 8 | uint32_t(out[6]) << 16 | uint32_t(out[7]) << 24;
    const uint32_t atlas =
        uint32_t(out[28]) | uint32_t(out[29]) << 8 | uint32_t(out[30]) << 16 | uint32_t(out[31]) << 24;
    const unsigned count = unsigned(out[10]) | unsigned(out[11]) << 8;
    CHECK(count == 3 && size == 32 + 11 * count + (out.size() - atlas));
    CHECK(atlas % 4 == 0 && out[atlas] == 0x7a);

    // A picture of no width: none drawn, its advance kept.
    pictures.clear();
    pictures['B'] = {0, 0, {}, 0, 0, 0};
    CHECK(!writeFontGlyphs(font, pictures, out) && !parseFont(out, after));
    CHECK(!after.has('B') && after.glyphs['B'].advance == 0 && after.has('A'));

    // No more than 255 codes: past that the program reads 16-bit ones.
    std::map<uint8_t, TestGlyph> full;
    for (int c = 1; c < 256; ++c)
        full.emplace(uint8_t(c), box(1, 1, 2));
    pictures.clear();
    pictures[0] = {1, 1, {255}, 2, 0, 0};
    CHECK(writeFontGlyphs(ffn(full, 9), pictures, out));
}

void testTitleAlphabet() {
    // Each letter at its capital's byte, the space first, by byte.
    TitleAlphabet a = titleAlphabet({"Test", "c\xe9"}, text::CodePage::kWindows1252);
    CHECK(a.letters == " CEST\xc9" && a.left.empty());
    // Not letters: none of the alphabet.
    a = titleAlphabet({"1-2 !"}, text::CodePage::kWindows1252);
    CHECK(a.letters == " " && a.left.empty());
    // Greek's ς at the byte the program puts it at, 0xD2, no letter of
    // Windows-1253's.
    a = titleAlphabet({"\xf2"}, text::CodePage::kWindows1253);
    CHECK(a.letters == " \xd2");

    // Past 45 letters, the least used left out: 32 Cyrillic capitals used
    // three times, A to M twice, N to Z once.
    std::string s;
    for (unsigned c = 0xc0; c <= 0xdf; ++c)
        s += std::string(3, char(c));
    for (char c = 'A'; c <= 'Z'; ++c)
        s += std::string(c <= 'M' ? 2 : 1, c);
    a = titleAlphabet({s}, text::CodePage::kWindows1251);
    CHECK(a.letters.size() == kTitleLetters && a.letters[0] == ' ' && a.letters[1] == 'A' && a.letters[13] == 'M');
    CHECK(a.letters[14] == '\xc0' && a.letters.back() == '\xdf');
    CHECK(a.left == "NOPQRSTUVWXYZ");
}

void testGlyphCache() {
    const auto from = [](unsigned first) {
        std::string out;
        for (unsigned c = first; c <= 0xff; ++c)
            out += char(c);
        return out;
    };
    // The cached font alone: glyphs 7 wide (the advance and a pixel), 35 to
    // a row ended 4 short of 255, each 22 tall (its 20 rows 2 below the
    // line's top). Rows from 128 to 216 fit; the sixth's foot (260) passes
    // 256, from the 176th glyph, 0xCF.
    std::map<uint8_t, TestGlyph> tall;
    for (unsigned c = 0x20; c <= 0xff; ++c)
        tall.emplace(uint8_t(c), box(1, 20, 6));
    CHECK(glyphCache({}, "", ffn(tall, 21)).cached == from(0xcf));
    CHECK(glyphCache({}, "", ffn(tall, 21)).titles.empty());
    // Short glyphs: room for all, whatever the line's height.
    std::map<uint8_t, TestGlyph> narrow;
    for (unsigned c = 0x20; c <= 0xff; ++c)
        narrow.emplace(uint8_t(c), box(1, 1, 6));
    CHECK(glyphCache({}, "", ffn(narrow, 60)).cached.empty());
    CHECK(glyphCache({}, "", {1, 2, 3}).cached.empty());

    // The titles' letters, 42 tall, one row: carried into the cached
    // font's first, so its rows move down 20 more and lose from the 141st.
    std::map<uint8_t, TestGlyph> titleGlyphs;
    for (unsigned c = 0x21; c <= 0x7e; ++c)
        titleGlyphs.emplace(uint8_t(c), box(1, 40, 20));
    const Bytes titles = ffn(titleGlyphs, 42);
    CHECK(glyphCache(titles, " AB", ffn(tall, 21)).cached == from(0xac));
    CHECK(glyphCache(titles, " AB", ffn(tall, 21)).titles.empty());
    // 21 wide, 11 to a row after the space: the 35 letters A to c need a
    // fourth row, from 126, which the cached font's first is copied over.
    std::string many = " ";
    for (char c = 'A'; c <= 'c'; ++c)
        many += c;
    CHECK(glyphCache(titles, many, ffn(narrow, 21)).titles == "bc");
    // The last row's height is that of its letters after its first: the
    // short A last, the cached font's room as without titles.
    CHECK(glyphCache(titles, "BCA", ffn(tall, 21)).cached == from(0xac));
    CHECK(glyphCache(titles, "BCDEFGHIJKLA", ffn(tall, 21)).cached == from(0xcf));
}

void testFitTitleAlphabet() {
    // 42-tall letters but A, 4 tall: the space first, as letters not in
    // the alphabet are drawn as it, then the tallest, A last; past three
    // rows the least used left out until they fit.
    std::map<uint8_t, TestGlyph> glyphs;
    for (unsigned c = 0x21; c <= 0x7e; ++c)
        glyphs.emplace(uint8_t(c), box(1, c == 'A' ? 2 : 40, 20));
    const Bytes titles = ffn(glyphs, 42);
    std::map<uint8_t, TestGlyph> narrow;
    for (unsigned c = 0x20; c <= 0xff; ++c)
        narrow.emplace(uint8_t(c), box(1, 1, 6));
    const Bytes cached = ffn(narrow, 21);
    TitleAlphabet a;
    a.letters = " ";
    for (char c = 'A'; c <= 'c'; ++c) {
        a.letters += c;
        a.byUse += c;
    }
    fitTitleAlphabet(a, titles, cached);
    CHECK(glyphCache(titles, a.letters, cached).titles.empty());
    CHECK(a.letters.size() == 34 && a.letters.starts_with(" B") && a.letters.back() == 'A');
    CHECK(a.left == "bc" && a.byUse.size() == 33);
    // One that fits: only put tallest first.
    TitleAlphabet fits;
    fits.letters = " AB";
    fits.byUse = "AB";
    fitTitleAlphabet(fits, titles, cached);
    CHECK(fits.letters == " BA" && fits.left.empty());
}

void testFontForText() {
    // Ö (0xD6), which Windows-1251 has as Ц, and Ж (0xC6) not the font's.
    const Bytes font = letterFont({{0xd6, box(4, 7, 6, 9)}});
    Font own;
    CHECK(!parseFont(font, own));

    // Its own letters for Windows-1252's text: nothing to change.
    Bytes out;
    CHECK(!fontForText(font, FontLettering{}, out) && out == font);

    // Cyrillic with a pack's font of Ж and Б: both made, in the ink the
    // font's own letters most have past half; Ц, which the pack's font
    // hasn't got, kept as Ö.
    const FontLettering cyrillic{text::CodePage::kWindows1251, text::CodePage::kWindows1252, madeFont({0x411, 0x416})};
    CHECK(!fontForText(font, cyrillic, out) && out != font);
    Font written;
    CHECK(!parseFont(out, written));
    CHECK(written.has(0xc6) && written.glyphs[0xc6].width > 0 && written.has(0xc1));
    const std::vector<uint8_t> zhe = pictureOf(written, 0xc6);
    CHECK(std::all_of(zhe.begin(), zhe.end(), [](uint8_t v) { return v == 0 || v == 221; }));
    CHECK(std::count(zhe.begin(), zhe.end(), 221) > 0);
    CHECK(pictureOf(written, 0xd6) == pictureOf(own, 0xd6) && written.glyphs[0xd6].advance == 6);
    CHECK(pictureOf(written, 'A') == pictureOf(own, 'A'));

    // The bytes the text draws, for the copied font: past 0x7F, the
    // others left empty, Б and Ö among them.
    const std::string drawn = "\xc6";
    CHECK(!fontForText(font, cyrillic, out, false, &drawn) && !parseFont(out, written));
    CHECK(written.has(0xc6) && !written.has(0xc1) && !written.has(0xd6) && written.glyphs[0xd6].advance == 0);
    CHECK(written.has('A'));

    // Greek's ς (0xF2) less 0x20 is 0xD2, no letter of Windows-1253's:
    // drawn there as Σ (0xD3), though the pack's font has no ς.
    const FontLettering greek{text::CodePage::kWindows1253, text::CodePage::kWindows1252, madeFont({0x3a3})};
    CHECK(!fontForText(letterFont(), greek, out) && !parseFont(out, written));
    CHECK(written.has(0xd2) && written.has(0xd3) && !written.has(0xf2));
    CHECK(pictureOf(written, 0xd2) == pictureOf(written, 0xd3));

    // The titles' font: і (0xB3), which the program leaves small, as І
    // (0xB2), though the pack's font has no і; outside it, none.
    const FontLettering i{text::CodePage::kWindows1251, text::CodePage::kWindows1252, madeFont({0x406})};
    Bytes titles;
    CHECK(!fontForText(letterFont(), i, titles, true) && !parseFont(titles, written));
    const std::vector<uint8_t> capital = pictureOf(written, 0xb2);
    CHECK(!capital.empty() && written.has(0xb3) && pictureOf(written, 0xb3) == capital);
    CHECK(!fontForText(letterFont(), i, out) && !parseFont(out, written));
    CHECK(written.has(0xb2) && !written.has(0xb3));
}

void testGameLanguage(const stdfs::path &tmp) {
    const stdfs::path dir = tmp / "language";
    stdfs::create_directories(dir);
    CHECK(gameLanguage(dir) == "eng");
    CHECK(put(dir / "INSTALL.WIN", bytesOf("german\r\nc:\\nfs3\r\n")));
    CHECK(gameLanguage(dir) == "ger");
    // NFS II SE's: the word after three characters.
    CHECK(put(dir / "INSTALL.WIN", bytesOf("4nnswedish\r\n")));
    CHECK(gameLanguage(dir) == "swe");
    CHECK(put(dir / "INSTALL.WIN", bytesOf("klingon\r\n")));
    CHECK(gameLanguage(dir) == "eng");
}

// A car's text as the game's: a 47-byte header, the count at 45, then
// offsets and strings.
Bytes carText(const std::vector<std::string> &strings) {
    Bytes b(47, 0x11);
    b[45] = uint8_t(strings.size());
    b[46] = 0;
    const size_t table = b.size();
    b.resize(table + 4 * strings.size(), 0);
    for (size_t i = 0; i < strings.size(); ++i) {
        const auto at = uint32_t(b.size());
        for (int k = 0; k < 4; ++k)
            b[table + 4 * i + size_t(k)] = uint8_t(at >> (8 * k));
        b.insert(b.end(), strings[i].begin(), strings[i].end());
        b.push_back(0);
    }
    return b;
}

void writePack(const stdfs::path &folder, const std::string &game) {
    CHECK(put(folder / "reluva.mod.ini",
              bytesOf("[mod]\nschema = 1\nid = nfs.test\nname = Test\ntype = translation\n[compatibility]\n"
                      "engine = nfs\ngame = " +
                      game + "\n[translation]\nlanguage = qps-cyrl\n")));
    std::vector<uint32_t> cyrillic;
    for (uint32_t c = 0x410; c < 0x450; ++c)
        cyrillic.push_back(c);
    std::vector<uint32_t> codes = test::asciiLetters();
    codes.insert(codes.end(), cyrillic.begin(), cyrillic.end());
    CHECK(put(folder / "font.ttf", test::boxFont(codes)));
}

void testTranslateFiles(const stdfs::path &tmp) {
    // An NFS III install: its table, a menu, a car and two fonts.
    const stdfs::path dir = tmp / "nfs3";
    CHECK(put(dir / "install.win", bytesOf("german\r\n")));
    TextTable table;
    table.strings = {"Test zero", "Test main"};
    // Two bytes past the strings, which a table written again hasn't.
    Bytes ownTable = writeTextTable(table);
    ownTable.insert(ownTable.end(), {0, 0});
    CHECK(put(dir / "FeData" / "text" / "text.eng", ownTable));
    CHECK(put(dir / "FeData" / "menus" / "test.mnu", bytesOf("[menu]\r\ntext=kTextTest\r\ntext=Test line\r\nx=1\r\n")));
    const Bytes car = carText({"Test car", ""});
    const Bytes model = {1, 2, 3};
    Bytes viv;
    CHECK(!writeViv({{"fedata.eng", car}, {"car.fce", model}}, viv));
    CHECK(put(dir / "GameData" / "CarModel" / "test" / "car.viv", viv));
    // arial10b with a glyph of its own at 0xBB, which the text doesn't draw.
    CHECK(put(dir / "FeData" / "text" / "arial10b.ffn", letterFont({{0xbb, letterGlyph()}})));
    CHECK(put(dir / "FeData" / "text" / "sci20.ffn", letterFont()));

    const stdfs::path pack = tmp / "pack";
    writePack(pack, "nfs3");
    CHECK(put(pack / "text.tsv",
              bytesOf("file\tkey\tcolumn\tenglish\ttranslation\nfedata/text/text.eng\t1\t\tTest main\tТест\n")));
    CHECK(put(pack / "menus.tsv",
              bytesOf("file\tkey\tcolumn\tenglish\ttranslation\nfedata/menus/test.mnu\t2\t\tTest line\tТест\n")));
    CHECK(put(pack / "cars.tsv", bytesOf("file\tkey\tcolumn\tenglish\ttranslation\n"
                                         "gamedata/carmodel/test/car.viv/fedata.eng\t0\t\tTest car\tТест\n")));

    GameFolders folders{dir, {}, {}, {}, {}, {}};
    std::vector<std::string> told;
    const stdfs::path written = tmp / "written";
    CHECK(!translateFiles(folders, nullptr, pack, written, &told));
    CHECK(folders.layers.size() == 1 && folders.layers[0].folder == written);
    const std::string test = "\xd2\xe5\xf1\xf2";
    // The table as the game's language's, its English kept.
    Bytes bytes;
    CHECK(readFile(written / "fedata" / "text" / "text.ger", bytes) && !parseTextTable(bytes, table));
    CHECK(table.strings == (std::vector<std::string>{"Test zero", test}));
    CHECK(!stdfs::exists(written / "fedata" / "text" / "text.eng"));
    // The menu by its name, its key left.
    CHECK(readFile(written / "fedata" / "menus" / "test.mnu", bytes));
    CHECK(std::string(bytes.begin(), bytes.end()) == "[menu]\r\ntext=kTextTest\r\ntext=" + test + "\r\nx=1\r\n");
    // The car's archive, its text in the language's member, the model
    // as it was.
    VivArchive archive;
    CHECK(!archive.open(written / "gamedata" / "carmodel" / "test" / "car.viv"));
    Bytes member;
    CHECK(!archive.read("fedata.ger", member) && member == carText({test, ""}));
    CHECK(!archive.read("fedata.eng", member) && member == car);
    CHECK(!archive.read("car.fce", member) && member == model);
    // Both fonts with Т (0xD2), the titles' alphabet of the front end's
    // capitals. arial10b, with only the bytes the text draws past 0x7F
    // and the letters a player types, has the capitals too (Е, С) and
    // the other Cyrillic letters (Б), but no other byte (», 0xBB).
    for (const char *name : {"arial10b.ffn", "sci20.ffn"}) {
        Font font;
        CHECK(readFile(written / "fedata" / "text" / name, bytes) && !parseFont(bytes, font) && font.has(0xd2));
    }
    Font cached;
    CHECK(readFile(written / "fedata" / "text" / "arial10b.ffn", bytes) && !parseFont(bytes, cached));
    CHECK(cached.has(0xe5) && cached.has(0xc5) && cached.has(0xd1) && cached.has(0xc1) && !cached.has(0xbb));
    CHECK(folders.titleAlphabet.find('\xd2') != std::string::npos && folders.titleAlphabet[0] == ' ');
    CHECK(std::find(told.begin(), told.end(), "2 of the game's fonts written with the pack's letters") != told.end());

    // Its English as its translation: nothing written, the table's own
    // bytes kept though written again they'd differ.
    const stdfs::path english = tmp / "english";
    writePack(english, "nfs3");
    CHECK(put(english / "text.tsv",
              bytesOf("file\tkey\tcolumn\tenglish\ttranslation\nfedata/text/text.eng\t1\t\tTest main\tTest main\n")));
    GameFolders same{dir, {}, {}, {}, {}, {}};
    CHECK(!translateFiles(same, nullptr, english, tmp / "english-files", nullptr));
    CHECK(same.layers.empty() && same.titleAlphabet.empty());

    // No translation: nothing done.
    GameFolders plain{dir, {}, {}, {}, {}, {}};
    CHECK(!translateFiles(plain, nullptr, "", tmp / "none", nullptr));
    CHECK(plain.layers.empty() && plain.titleAlphabet.empty() && !stdfs::exists(tmp / "none"));
}

void testFullerFont(const stdfs::path &tmp) {
    // NFS II SE's: swiss36 has a few of swiss36a's capitals, the same.
    const stdfs::path dir = tmp / "nfs2se";
    TextTable table;
    table.strings = {"Test"};
    table.places = {{36, 10, 10, 0, 0, 0}};
    const stdfs::path text = dir / "FeData" / "pc" / "text";
    CHECK(put(text / "TEXT.ENG", writeTextTable(table)));
    CHECK(put(text / "SWISS36A.FFN", letterFont()));
    std::map<uint8_t, TestGlyph> few;
    for (const char c : std::string("TES"))
        few.emplace(uint8_t(c), letterGlyph());
    CHECK(put(text / "SWISS36.FFN", ffn(few, 11)));
    const stdfs::path pack = tmp / "pack2";
    writePack(pack, "nfs2se");
    CHECK(put(pack / "text.tsv",
              bytesOf("file\tkey\tcolumn\tenglish\ttranslation\nfedata/pc/text/text.eng\t0\t\tTest\tТест\n")));
    GameFolders folders{dir, {}, {}, {}, {}, {}};
    const stdfs::path written = tmp / "written2";
    CHECK(!translateFiles(folders, nullptr, pack, written, nullptr));
    // swiss36 written as swiss36a is, with the pack's letters.
    Bytes small;
    Bytes full;
    CHECK(readFile(written / "fedata" / "pc" / "text" / "swiss36.ffn", small));
    CHECK(readFile(written / "fedata" / "pc" / "text" / "swiss36a.ffn", full));
    CHECK(!small.empty() && small == full);
    Font font;
    CHECK(!parseFont(small, font) && font.has(0xd2) && font.has('A'));
    // No titles' alphabet: NFS III's alone.
    CHECK(folders.titleAlphabet.empty());
}

// arial10b's copy with rows so tall that the text's letters fit, but with
// every letter a player could type besides its я (0xFF) wouldn't: only
// the text's kept, and told.
void testCachedFontRoom(const stdfs::path &tmp) {
    const stdfs::path dir = tmp / "nfs3-tall";
    TextTable table;
    table.strings = {"Test main"};
    CHECK(put(dir / "FeData" / "text" / "text.eng", writeTextTable(table)));
    CHECK(put(dir / "FeData" / "text" / "arial10b.ffn", letterFont({}, 30)));
    const stdfs::path pack = tmp / "pack-tall";
    writePack(pack, "nfs3");
    CHECK(put(pack / "text.tsv",
              bytesOf("file\tkey\tcolumn\tenglish\ttranslation\nfedata/text/text.eng\t0\t\tTest main\tТест я\n")));
    GameFolders folders{dir, {}, {}, {}, {}, {}};
    std::vector<std::string> told;
    const stdfs::path written = tmp / "written-tall";
    CHECK(!translateFiles(folders, nullptr, pack, written, &told));
    Bytes bytes;
    Font cached;
    CHECK(readFile(written / "fedata" / "text" / "arial10b.ffn", bytes) && !parseFont(bytes, cached));
    CHECK(cached.has(0xd2) && cached.has(0xff) && !cached.has(0xc1));
    CHECK(std::find(told.begin(), told.end(),
                    "The font fedata/text/arial10b.ffn hasn't room for the letters a player can type besides the "
                    "text's: only the text's kept") != told.end());
}

// A letter picture as HUD.FSH's are, of `ink` ('#' the ink, '+' its
// edge): 4 and 7, an outline of 8 on every pixel beside them, 255 clear;
// `above` its rows above the line it stands on, the outline's among them.
Bytes racePicture(const std::vector<std::string> &ink, int above) {
    const int w = int(ink[0].size()) + 2;
    const int h = int(ink.size()) + 2;
    const auto at = [&ink](int x, int y) {
        return x < 0 || y < 0 || y >= int(ink.size()) || x >= int(ink[0].size()) ? '.' : ink[size_t(y)][size_t(x)];
    };
    Bytes b = {0x7b, 0, 0, 0};
    put16(b, unsigned(w));
    put16(b, unsigned(h));
    put16(b, unsigned(w + 1));
    put16(b, unsigned(above));
    put16(b, 0);
    put16(b, unsigned(-above) & 0xffff);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const char c = at(x - 1, y - 1);
            bool beside = false;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    beside |= at(x - 1 + dx, y - 1 + dy) != '.';
            b.push_back(c == '#' ? 4 : c == '+' ? 7 : beside ? 8 : 255);
        }
    while (b.size() % 4)
        b.push_back(0);
    return b;
}

// An SHPI bank of the shapes, each a name and its blocks.
Bytes shapeBank(const std::vector<std::pair<std::string, Bytes>> &shapes) {
    Bytes b = {'S', 'H', 'P', 'I'};
    put32(b, 0);
    put32(b, uint32_t(shapes.size()));
    b.insert(b.end(), {'G', 'I', 'M', 'X'});
    uint32_t offset = 16 + 8 * uint32_t(shapes.size());
    for (const auto &[name, blocks] : shapes) {
        b.insert(b.end(), name.begin(), name.end());
        put32(b, offset);
        offset += uint32_t(blocks.size());
    }
    for (const auto &[name, blocks] : shapes)
        b.insert(b.end(), blocks.begin(), blocks.end());
    for (int i = 0; i < 4; ++i)
        b[4 + size_t(i)] = uint8_t(b.size() >> (8 * i));
    return b;
}

const std::vector<std::string> kA = {"..##..", ".#++#.", "##..##", "######", "##..##"};
const std::vector<std::string> kC = {".####", "##...", "##...", "##...", ".####"};
const std::vector<std::string> kN = {"#..#", "##.#", "#.##", "#..#"}; // drawn 4 rows high
const std::vector<std::string> kH = {"##..##", "##..##", "######", "##..##", "##..##"};

// A HUD.FSH of a palette, a gauges picture, and A, C, H, N, and Ñ (209)
// as a tilde over the N; `more` more pictures of H named for those bytes
// (made letters are measured by the H, of a–z, A–Z and 0–9).
Bytes raceHud(const std::vector<uint8_t> &more = {}) {
    std::vector<std::pair<std::string, Bytes>> shapes;
    // The palette's last colour see-through, as the retail file's.
    Bytes palette = {0x2a, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    for (int i = 0; i < 256; ++i)
        palette.insert(palette.end(), {uint8_t(i), uint8_t(i), uint8_t(i), uint8_t(i == 255 ? 0 : 255)});
    shapes.emplace_back("!pal", palette);
    shapes.emplace_back("hud0", racePicture({"##"}, 1));
    shapes.emplace_back("f065", racePicture(kA, 6));
    shapes.emplace_back("f067", racePicture(kC, 6));
    shapes.emplace_back("f072", racePicture(kH, 6));
    shapes.emplace_back("f078", racePicture(kN, 5));
    std::vector<std::string> tilde = {".##.#", "#.##.", ".....", ".....", "#..#", "##.#", "#.##", "#..#"};
    shapes.emplace_back("f209", racePicture(tilde, 9));
    for (const uint8_t code : more)
        shapes.emplace_back(text::format("f%03u", unsigned(code)), racePicture(kH, 6));
    return shapeBank(shapes);
}

const Shape *shapeNamed(const ShapeBank &bank, const std::string &name) {
    const auto it =
        std::find_if(bank.shapes.begin(), bank.shapes.end(), [&](const Shape &s) { return s.name == name; });
    return it == bank.shapes.end() ? nullptr : &*it;
}

void testRaceLetters() {
    // The byte each byte is drawn with (0x4675f0).
    CHECK(raceMessagePicture('a') == 'A' && raceMessagePicture('z') == 'Z' && raceMessagePicture('5') == '5');
    CHECK(raceMessagePicture('[') == '(' && raceMessagePicture('{') == '(' && raceMessagePicture(']') == ')' &&
          raceMessagePicture('}') == ')' && raceMessagePicture('|') == 'I');
    CHECK(raceMessagePicture('`') == 0x91 && raceMessagePicture('^') == 0x91);
    for (const uint8_t small : {0xe1, 0xe4, 0xe7, 0xe9, 0xed, 0xf1, 0xf3, 0xf6, 0xfa, 0xfc})
        CHECK(raceMessagePicture(small) == small - 0x20);
    for (const uint8_t kept : {0xe0, 0xe2, 0xe8, 0xff, 0xdf, 0xc1, 0x8a})
        CHECK(raceMessagePicture(kept) == kept);

    const Bytes hud = raceHud();
    Bytes out;
    std::string missing;
    // The game's own letters, of its own text: its pictures as they are,
    // the code page's other letters added as they can be built (Ã).
    CHECK(!raceLettersForText(hud, {}, "ACH A", "", out, &missing) && missing.empty());
    {
        ShapeBank before;
        ShapeBank after;
        CHECK(!parseShapeBank(hud, before) && !parseShapeBank(out, after));
        for (const Shape &was : before.shapes) {
            const Shape *is = shapeNamed(after, was.name);
            CHECK(is && is->pixels == was.pixels && is->centerX == was.centerX && is->centerY == was.centerY);
        }
        // ã too, as Ã at its own byte, which the program draws as it is.
        CHECK(after.shapes.size() == before.shapes.size() + 2 && shapeNamed(after, "f195") &&
              shapeNamed(after, "f227"));
    }

    // Ã (0xC3) built of the file's own: its A and Ñ's tilde, Ñ less its N.
    ShapeBank read;
    ShapeBank own;
    CHECK(!parseShapeBank(hud, own));
    CHECK(!raceLettersForText(hud, {}, "\xc3", "", out, &missing) && missing.empty());
    CHECK(!parseShapeBank(out, read));
    const Shape *tilde = shapeNamed(read, "f195");
    const Shape *a = shapeNamed(own, "f065");
    CHECK(tilde && a && tilde->width == a->width && tilde->height == a->height + 4 &&
          tilde->centerY == a->centerY + 4 && tilde->y == -tilde->centerY && tilde->bankPalette);
    // The others as they were: the gauges picture, the palette, the letters.
    for (const char *name : {"hud0", "!pal", "f065", "f067", "f072", "f078", "f209"}) {
        const Shape *was = shapeNamed(own, name);
        const Shape *is = shapeNamed(read, name);
        CHECK(was && is && was->pixels == is->pixels && was->palette == is->palette && was->centerX == is->centerX);
    }

    // Cyrillic С (0xD1) without font.ttf: no picture, Ñ's at its byte,
    // another letter, taken out; ж (0xE6), which the code page's other
    // letters would have, has none either.
    const FontLettering cyrillic{text::CodePage::kWindows1251, text::CodePage::kWindows1252, nullptr};
    CHECK(!raceLettersForText(hud, cyrillic, "\xd1", "", out, &missing) && missing == "\xd1");
    CHECK(!parseShapeBank(out, read) && !shapeNamed(read, "f209") && !shapeNamed(read, "f230") &&
          shapeNamed(read, "f065"));

    // Made of font.ttf, outlined as the file's: Ж at its byte and, as
    // the code page's other letters, ж as Ж at its own (0xE6).
    const FontLettering made{text::CodePage::kWindows1251, text::CodePage::kWindows1252, madeFont({0x416, 0x436})};
    CHECK(!raceLettersForText(hud, made, "\xc6", "", out, &missing) && missing.empty());
    CHECK(!parseShapeBank(out, read));
    const Shape *zhe = shapeNamed(read, "f198");
    const Shape *small = shapeNamed(read, "f230");
    CHECK(zhe && small && zhe->pixels == small->pixels);
    if (zhe) {
        CHECK(zhe->y == -zhe->centerY && zhe->x == 0 && zhe->centerX == zhe->width + 1);
        // Its ink 4, the outline 8 beside it everywhere, 255 elsewhere.
        bool outlined = true;
        for (int y = 0; y < zhe->height; ++y)
            for (int x = 0; x < zhe->width; ++x) {
                const uint8_t v = zhe->pixels[size_t(y) * size_t(zhe->width) + size_t(x)];
                bool beside = false;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int px = x + dx;
                        const int py = y + dy;
                        if (px >= 0 && py >= 0 && px < zhe->width && py < zhe->height) {
                            const uint8_t n = zhe->pixels[size_t(py) * size_t(zhe->width) + size_t(px)];
                            beside |= n == 4 || n == 7;
                        }
                    }
                outlined &= v == 4 || v == 7 || v == (beside ? 8 : 255);
            }
        CHECK(outlined);
    }

    // The program's room: 99 pictures. With 97 of its own, the text's Ж
    // and Б take it, and of the code page's other letters, С has Ñ's place
    // and ж none; with 98, Б has none.
    const FontLettering room{text::CodePage::kWindows1251, text::CodePage::kWindows1252,
                             madeFont({0x411, 0x416, 0x421, 0x431, 0x436, 0x441})};
    std::vector<uint8_t> more;
    for (unsigned code = 0x21; code < 0x80; ++code)
        if (code != 'A' && code != 'C' && code != 'H' && code != 'N')
            more.push_back(uint8_t(code));
    more.push_back(0x82);
    const auto pictures = [](const Bytes &bank) {
        ShapeBank b;
        CHECK(!parseShapeBank(bank, b));
        std::set<std::string> names;
        for (const Shape &s : b.shapes)
            if (s.name[0] == 'f' && std::stoi(s.name.substr(1)) >= 0x20)
                names.insert(s.name);
        return names;
    };
    const Bytes room97 = raceHud(more);
    CHECK(pictures(room97).size() == 97);
    CHECK(!raceLettersForText(room97, room, "\xc6\xc1", "", out, &missing) && missing.empty());
    std::set<std::string> names = pictures(out);
    CHECK(names.size() == size_t(kRacePictures) && names.contains("f198") && names.contains("f193") &&
          !names.contains("f230"));
    more.push_back(0x84);
    const Bytes room98 = raceHud(more);
    CHECK(!raceLettersForText(room98, room, "\xc6\xc1", "", out, &missing) && missing == "\xc1");
    names = pictures(out);
    CHECK(names.size() == size_t(kRacePictures) && names.contains("f198") && !names.contains("f193"));

    // Ñ's picture, of another letter than С, taken out: its room Б's.
    const FontLettering noEs{text::CodePage::kWindows1251, text::CodePage::kWindows1252, madeFont({0x411, 0x416})};
    CHECK(!raceLettersForText(room98, noEs, "\xd1\xc6\xc1", "", out, &missing) && missing == "\xd1");
    names = pictures(out);
    CHECK(names.size() == size_t(kRacePictures) && names.contains("f198") && names.contains("f193") &&
          !names.contains("f209"));

    // Greek's ό (0xFC) is drawn with ά's picture (0xDC): the first of the
    // text's has it, the other none.
    const FontLettering greek{text::CodePage::kWindows1253, text::CodePage::kWindows1252, madeFont({0x386, 0x38c})};
    CHECK(!raceLettersForText(hud, greek, "\xdc\xfc", "", out, &missing) && missing == "\xfc");
    CHECK(!raceLettersForText(hud, greek, "\xfc\xdc", "", out, &missing) && missing == "\xdc");

    // The code page's other letters as room is: those the pack uses most
    // first, a capital and its small letter one. With room for one, of Б
    // and Ж, Ж, used three times as ж and Ж to Б's once.
    CHECK(!raceLettersForText(room98, room, "", "\xe1\xe6\xe6\xc6", out, &missing) && missing.empty());
    names = pictures(out);
    CHECK(names.size() == size_t(kRacePictures) && names.contains("f198") && !names.contains("f193"));
}

// NFS II SE's race messages: textsim's lines in capitals, as the program
// draws them, and HUD.FSH written with the pictures they need.
void testRaceMessages(const stdfs::path &tmp) {
    const stdfs::path dir = tmp / "nfs2se-race";
    TextTable menus;
    menus.strings = {"Test"};
    menus.places = {{36, 10, 10, 0, 0, 0}};
    CHECK(put(dir / "FeData" / "pc" / "text" / "TEXT.ENG", writeTextTable(menus)));
    TextTable race;
    race.strings = {"POS", "LAP"};
    const stdfs::path hud = dir / "GameData" / "DashHud" / "PC";
    CHECK(put(hud / "TEXTSIM.ENG", writeTextTable(race)));
    const Bytes own = raceHud();
    CHECK(put(hud / "HUD.FSH", own));
    const stdfs::path pack = tmp / "pack-race";
    writePack(pack, "nfs2se");
    CHECK(put(pack / "text.tsv", bytesOf("file\tkey\tcolumn\tenglish\ttranslation\n"
                                         "gamedata/dashhud/pc/textsim.eng\t0\t\tPOS\tпос\n")));
    GameFolders folders{dir, {}, {}, {}, {}, {}};
    std::vector<std::string> told;
    const stdfs::path written = tmp / "written-race";
    CHECK(!translateFiles(folders, nullptr, pack, written, &told));
    // In capitals, which the program has pictures for: ПОС.
    Bytes bytes;
    CHECK(readFile(written / "gamedata" / "dashhud" / "pc" / "textsim.eng", bytes) && !parseTextTable(bytes, race));
    CHECK(race.strings == (std::vector<std::string>{"\xcf\xce\xd1", "LAP"}));
    // П and О made of font.ttf, С in Ñ's place; the file's A as it was.
    ShapeBank read;
    ShapeBank was;
    CHECK(readFile(written / "gamedata" / "dashhud" / "pc" / "hud.fsh", bytes) && !parseShapeBank(bytes, read) &&
          !parseShapeBank(own, was));
    CHECK(shapeNamed(read, "f207") && shapeNamed(read, "f206") && shapeNamed(read, "f209") &&
          shapeNamed(read, "f209")->pixels != shapeNamed(was, "f209")->pixels);
    CHECK(shapeNamed(read, "f065") && shapeNamed(read, "f065")->pixels == shapeNamed(was, "f065")->pixels);
    CHECK(std::find(told.begin(), told.end(), "HUD.FSH written with the pack's letters for the race's messages") !=
          told.end());

    // A pack that brings its own HUD.FSH: that one, as it is.
    Bytes theirs = raceHud({0x7e});
    CHECK(put(pack / "gamedata" / "dashhud" / "pc" / "hud.fsh", theirs));
    GameFolders own2{dir, {}, {}, {}, {}, {}};
    told.clear();
    CHECK(!translateFiles(own2, nullptr, pack, tmp / "written-race2", &told));
    CHECK(readFile(tmp / "written-race2" / "gamedata" / "dashhud" / "pc" / "hud.fsh", bytes) && bytes == theirs);
}

// NFS II SE's front-end lines against the screen's edge from their place,
// in their size's font, and its race messages against the screen's width.
void testScreenEdges(const stdfs::path &tmp) {
    const stdfs::path dir = tmp / "nfs2se-edges";
    TextTable menus;
    menus.strings = {"A", "A", "A", "A", "A", "A"};
    menus.places = {
        {18, 600, 50, 0, 0, 0}, // from the left: 40 to the edge
        {18, 30, 50, 0, 0, 1},  // to the right: 30
        {18, 620, 50, 0, 0, 5}, // centred, over a shadow: 20 each side
        {18, 30, 50, 0, 0, 4},  // to the right, over a shadow: 30
        {18, 0, 0, 0, 0, 0},    // placed by the code: not measured
        {24, 600, 50, 0, 0, 0}, // no font of its size: not measured
    };
    CHECK(put(dir / "FeData" / "pc" / "text" / "TEXT.ENG", writeTextTable(menus)));
    CHECK(put(dir / "FeData" / "pc" / "text" / "SWISS18.FFN", ffn({{'A', box(8, 7, 10)}, {' ', box(1, 1, 5, 0)}}, 9)));
    TextTable race;
    race.strings = {"POS", "LAP"};
    const stdfs::path hud = dir / "GameData" / "DashHud" / "PC";
    CHECK(put(hud / "TEXTSIM.ENG", writeTextTable(race)));
    CHECK(put(hud / "HUD.FSH", raceHud()));
    GameFolders folders{dir, {}, {}, {}, {}, {}};
    const std::unique_ptr<Archive> files = textFiles(folders);
    const auto key = [](const std::string &file, int i) { return TranslationKey{file, std::to_string(i), ""}; };
    const std::string table = "fedata/pc/text/text.eng";
    const std::string sim = "gamedata/dashhud/pc/textsim.eng";
    // A Z has no picture, so moves the pen 10: 64 fill the screen's 640.
    const std::map<TranslationKey, std::string> applied = {
        {key(table, 0), "AAAAA"},
        {key(table, 1), "AAA"},
        {key(table, 2), "AAAA A"},
        {key(table, 3), "AAAA"},
        {key(table, 4), std::string(80, 'A')},
        {key(table, 5), std::string(80, 'A')},
        {key(sim, 0), std::string(65, 'Z')},
        {key(sim, 1), std::string(64, 'Z')},
    };
    std::set<TranslationKey> over;
    for (const TranslationOverflow &o : translationAdapter()->overlong(*files, {}, applied))
        over.insert(o.key);
    CHECK(over == (std::set<TranslationKey>{key(table, 0), key(table, 2), key(table, 3), key(sim, 0)}));
}

} // namespace

static const reluva::test::Suite kSuite("nfs.unit.translation",
                                        {
                                            {"text table", [](const stdfs::path &) { testTextTable(); }},
                                            {"font writing", [](const stdfs::path &) { testFontWriting(); }},
                                            {"titles' alphabet", [](const stdfs::path &) { testTitleAlphabet(); }},
                                            {"glyph cache", [](const stdfs::path &) { testGlyphCache(); }},
                                            {"fit title alphabet", [](const stdfs::path &) { testFitTitleAlphabet(); }},
                                            {"font for text", [](const stdfs::path &) { testFontForText(); }},
                                            {"game language", testGameLanguage},
                                            {"translate files", testTranslateFiles},
                                            {"fuller font", testFullerFont},
                                            {"cached font's room", testCachedFontRoom},
                                            {"race letters", [](const stdfs::path &) { testRaceLetters(); }},
                                            {"race messages", testRaceMessages},
                                            {"screen edges", testScreenEdges},
                                        });
