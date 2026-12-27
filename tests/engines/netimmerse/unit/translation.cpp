// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Alpha Team's text for a translation pack (T29): the entries of its
// *_EN.TXT tables it finds and writes in, its .DDF fonts written with a
// pack's letters, where the game's files are found, and the archives
// rebuilt with them.
//
//   reluva-tests netimmerse.unit.translation

#include "common/archive.h"
#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/netimmerse/alphateam/translation.h"
#include "engines/netimmerse/formats/ddf.h"
#include "engines/netimmerse/formats/pac_archive.h"
#include "graphics/truetype.h"
#include "image/image.h"
#include "tests/support/test.h"
#include "tests/support/truetype_writer.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::netimmerse;
using namespace reluva::netimmerse::alphateam;

namespace stdfs = std::filesystem;

namespace {

std::vector<uint8_t> bytesOf(const std::string &s) {
    return {s.begin(), s.end()};
}

// writeFile, its folders made first.
bool put(const stdfs::path &path, const std::vector<uint8_t> &bytes) {
    stdfs::create_directories(path.parent_path());
    return writeFile(path, bytes);
}

std::string textOf(const std::vector<uint8_t> &b) {
    return {b.begin(), b.end()};
}

// A table as the game's are: CRLF lines, comments, an entry of two lines,
// an entry with no text, a Windows-1252 apostrophe.
const std::string kTable = "####\r\n# Test strings\r\n####\r\n\r\n==Title==\r\nTest title\r\n\r\n==Two==\r\n"
                           "Test one\r\nTest two\r\n\r\n==Empty==\r\n\r\n==Quote==\r\nTest\x92s\r\n";

class Files : public Archive {
public:
    std::map<std::string, std::vector<uint8_t>> files;
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, bytes] : files)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return files.contains(std::string(name)); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto it = files.find(std::string(name));
        if (it == files.end())
            return Error::fail("none");
        out = it->second;
        return Error::success();
    }
    std::string describe() const override { return "test"; }
};

void testText(const stdfs::path &) {
    Files files;
    files.files["etc_en.txt"] = bytesOf(kTable);
    files.files["arial.ddf"] = {};
    const auto adapter = translationAdapter();
    const std::vector<TranslatableText> text = adapter->text(files);
    CHECK(text.size() == 3);
    if (text.size() == 3) {
        CHECK((text[0].key == TranslationKey{"etc_en.txt", "Title", ""}) && text[0].english == "Test title");
        CHECK(text[1].key.key == "Two" && text[1].english == "Test one\nTest two");
        CHECK(text[2].key.key == "Quote" && text[2].english == "Test\u2019s");
        CHECK(text[0].font == kTranslationFont);
    }
    CHECK(adapter->table("etc_en.txt") == "etc.tsv");
    CHECK(adapter->table("units_en.txt") == "units.tsv");
    // Brackets are the game's marks: a made-up line is in guillemets.
    CHECK(adapter->madeUpMarks()[0] == "\u00ab" && adapter->madeUpMarks()[1] == "\u00bb");
}

void testFill(const stdfs::path &) {
    const auto adapter = translationAdapter();
    const std::map<TranslationKey, std::string> applied = {
        {{"etc_en.txt", "Title", ""}, "Tëst títle"},
        {{"etc_en.txt", "Two", ""}, "Test un\nTest deux\nTest trois"},
        {{"etc_en.txt", "Quote", ""}, "Test [hidden]"},
        {{"etc_en.txt", "Empty", ""}, "Test nothing"},
    };
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!adapter->fill("etc_en.txt", bytesOf(kTable), applied, out, &filled));
    // Only the entries' lines changed, in Windows-1252, with the file's line ends.
    CHECK(textOf(out) == "####\r\n# Test strings\r\n####\r\n\r\n==Title==\r\nT\xebst t\xedtle\r\n\r\n==Two==\r\n"
                         "Test un\r\nTest deux\r\nTest trois\r\n\r\n==Empty==\r\n\r\n==Quote==\r\nTest\x92s\r\n");
    CHECK(filled == 2);

    // Lines that can't be written: blank, a comment, a key, a '['.
    Files files;
    files.files["etc_en.txt"] = bytesOf(kTable);
    const std::vector<TranslatableText> text = adapter->text(files);
    for (const std::string bad : {"Test\n\nmore", "#Test", "==Test==", "Test [x]"}) {
        const std::map<TranslationKey, std::string> one = {{{"etc_en.txt", "Title", ""}, bad}};
        CHECK(!adapter->fill("etc_en.txt", bytesOf(kTable), one, out, &filled));
        CHECK(textOf(out) == kTable && filled == 0);
        CHECK(adapter->overlong(files, text, one).size() == 1);
    }
    CHECK(adapter->overlong(files, text, {{{"etc_en.txt", "Title", ""}, "Test ok"}}).empty());

    // In Cyrillic, the game is given Windows-1251.
    CHECK(!adapter->forScript(TranslationScript::kCyrillic)
               ->fill("etc_en.txt", bytesOf(kTable), {{{"etc_en.txt", "Title", ""}, "Тест"}}, out, &filled));
    CHECK(textOf(out).find("==Title==\r\n\xd2\xe5\xf1\xf2\r\n") != std::string::npos && filled == 1);

    // Another file passes through.
    CHECK(!adapter->fill("arial.ddf", {1, 2, 3}, applied, out, &filled));
    CHECK((out == std::vector<uint8_t>{1, 2, 3}) && filled == 0);
}

// A font's page as the game's are: 8-bit, a palette of 65 whites of
// rising alpha, rows top first.
std::vector<uint8_t> page(int size, const std::vector<std::array<int, 4>> &boxes) {
    std::vector<uint8_t> out = {0, 1, 1, 0, 0, 65, 0, 32, 0, 0, 0, 0, uint8_t(size), 0, uint8_t(size), 0, 8, 0x20};
    for (int i = 0; i < 65; ++i)
        out.insert(out.end(), {255, 255, 255, uint8_t(std::min(255, i * 4))});
    std::vector<uint8_t> pixels(size_t(size) * size_t(size), 0);
    for (const auto &[x, y, w, h] : boxes)
        for (int k = 0; k < h && y + k < size; ++k)
            for (int i = 0; i < w && x + i < size; ++i)
                pixels[size_t(y + k) * size_t(size) + size_t(x + i)] = 64;
    out.insert(out.end(), pixels.begin(), pixels.end());
    return out;
}

struct TestFont {
    std::vector<uint8_t> font;
    std::vector<uint8_t> pages[2];
};

// Page 0 (rows 10) has H and A, a box each; page 1 (rows 8) has À, é and
// © (of two boxes, a row between), the last a letter of Windows-1251
// too.
// The rest are drawn as nothing.
TestFont testFont(int pageSize = 64, int split = 128) {
    DdfFont f;
    f.name = "Test";
    f.pageWidth = f.pageHeight = pageSize;
    f.first = 33;
    f.last = 255;
    f.pages = 2;
    f.pageAscent = {8, 6};
    f.pageDescent = {2, 2};
    f.glyphs.resize(223);
    for (int c = 33; c <= 255; ++c)
        f.glyphs[size_t(c - 33)].page = c < split ? 0 : 1;
    auto set = [&](int c, int x, int y, int above, int below, int w) {
        DdfFont::Glyph &g = f.glyphs[size_t(c - 33)];
        g.x = x, g.y = y, g.above = above, g.below = below, g.left = 0, g.right = w, g.advance = w + 1;
    };
    set('H', 0, 0, 8, 0, 4);
    set('A', 5, 0, 8, 0, 4);
    set(0xC0, 0, 0, 6, 0, 3);
    set(0xE9, 4, 0, 4, 0, 3);
    set(0xA9, 8, 0, 5, 0, 2);
    TestFont out;
    // The font's bytes as the game's are laid out (formats/ddf.md).
    std::vector<uint8_t> &b = out.font;
    b = {'F', 'N', 'T', '2'};
    b.resize(68, 0);
    std::copy(f.name.begin(), f.name.end(), b.begin() + 4);
    auto put = [&b](int v) {
        b.push_back(uint8_t(v));
        b.push_back(uint8_t(unsigned(v) >> 8));
    };
    for (const int v : {f.pageWidth, f.pageHeight, f.first, f.last, f.pages, 8, 2, 6, 2})
        put(v);
    for (const DdfFont::Glyph &g : f.glyphs)
        for (const int v : {g.x, g.y, g.above, g.below, -g.left, g.right, g.advance, 0, g.page})
            put(v);
    out.pages[0] = page(pageSize, {{0, 0, 4, 8}, {5, 0, 4, 8}});
    out.pages[1] = page(pageSize, {{0, 0, 3, 6}, {4, 0, 3, 4}, {8, 0, 2, 2}, {8, 3, 2, 2}});
    return out;
}

constexpr uint32_t kZhe = 0x416;

// A box font of ASCII's letters and `more`.
std::shared_ptr<ttf::Font> madeFont(std::vector<uint32_t> more = {kZhe}) {
    std::vector<uint32_t> codes = test::asciiLetters();
    codes.insert(codes.end(), more.begin(), more.end());
    auto made = std::make_shared<ttf::Font>();
    CHECK(!made->load(test::boxFont(codes)));
    return made;
}

void testFonts(const stdfs::path &) {
    const TestFont font = testFont();
    // Windows-1252's text in the font's own letters: nothing to change.
    FontForText out;
    CHECK(!fontForText(font.font, font.pages[0], font.pages[1], FontLettering{}, out));
    CHECK(!out.changed && out.font == font.font && out.page == font.pages[1]);

    // Cyrillic, with a pack's font: Ж (0xC6) made of it; А (0xC0) and й
    // (0xE9), which the font has no Cyrillic to build of and the pack's
    // font hasn't got, drawn as nothing.
    const FontLettering cyrillic{text::CodePage::kWindows1251, text::CodePage::kWindows1252, madeFont()};
    CHECK(!fontForText(font.font, font.pages[0], font.pages[1], cyrillic, out));
    CHECK(out.changed && out.unplaced == 0);
    DdfFont written;
    CHECK(!written.parse(out.font));
    CHECK(written.glyphs.size() == 223 && written.pageAscent == std::vector<int>({8, 6}));
    if (written.glyphs.size() == 223) {
        const DdfFont::Glyph *zhe = written.glyph(0xC6);
        const DdfFont::Glyph *a = written.glyph(0xC0);
        CHECK(zhe->page == 1 && zhe->width() > 0 && zhe->height() > 0 && zhe->height() <= 8);
        CHECK(a->page == 1 && a->width() == 0 && a->advance == 0);
        CHECK(written.glyph(0xE9)->width() == 0);
        // Page 0's are the font's own.
        CHECK(written.glyph('H')->x == 0 && written.glyph('A')->x == 5 && written.glyph('H')->page == 0);
        // Ж's place on the new page has ink, at the palette's levels.
        image::Image img;
        CHECK(!image::decode(out.page, img) && img.w == 64);
        int ink = 0;
        for (int y = zhe->y; y < zhe->y + zhe->height(); ++y)
            for (int x = zhe->x; x < zhe->x + zhe->width(); ++x)
                ink += img.rgba[(size_t(y) * 64 + size_t(x)) * 4 + 3] != 0;
        CHECK(ink > 0);
        // ©, the same letter, kept: copied to its new place row by row.
        const DdfFont::Glyph *copyright = written.glyph(0xA9);
        CHECK(copyright->page == 1 && copyright->width() == 2 && copyright->height() == 5 && copyright->above == 5);
        std::string rows;
        for (int y = copyright->y; y < copyright->y + 5; ++y)
            rows += img.rgba[(size_t(y) * 64 + size_t(copyright->x)) * 4 + 3] != 0 ? '#' : '.';
        CHECK(rows == "##.##");
        CHECK(std::equal(font.pages[1].begin(), font.pages[1].begin() + 18 + 260, out.page.begin()));
    }

    // A page too small for Cyrillic's 64 letters: those left over drawn
    // as nothing, and counted.
    std::vector<uint32_t> alphabet;
    for (uint32_t c = 0x410; c < 0x450; ++c)
        alphabet.push_back(c);
    const TestFont tiny = testFont(16);
    const FontLettering all{text::CodePage::kWindows1251, text::CodePage::kWindows1252, madeFont(alphabet)};
    CHECK(!fontForText(tiny.font, tiny.pages[0], tiny.pages[1], all, out));
    CHECK(out.changed && out.unplaced > 0);
    DdfFont crowded;
    CHECK(!crowded.parse(out.font));
    // Placed a row and a column apart, for the game's filtering not to
    // take in a neighbour.
    std::vector<const DdfFont::Glyph *> placed;
    for (int c = 128; c <= 255; ++c)
        if (const DdfFont::Glyph *g = crowded.glyph(c); g && g->width() > 0)
            placed.push_back(g);
    CHECK(placed.size() > 2);
    for (const DdfFont::Glyph *a : placed)
        for (const DdfFont::Glyph *b : placed)
            if (a != b && !(a->x == b->x && a->y == b->y))
                CHECK(a->x + a->width() < b->x || b->x + b->width() < a->x || a->y + a->height() < b->y ||
                      b->y + b->height() < a->y);
    // The letters to place are the 64 made and ©, kept.
    int empty = 0;
    for (int c = 0xA9; c <= 0xFF; c = c == 0xA9 ? 0xC0 : c + 1)
        empty += crowded.glyph(c) && crowded.glyph(c)->width() == 0 && crowded.glyph(c)->advance == 0;
    CHECK(empty == out.unplaced);

    // A font not split at 128, as the game's are, isn't written.
    const TestFont other = testFont(64, 100);
    CHECK(fontForText(other.font, other.pages[0], other.pages[1], cyrillic, out));
    CHECK(fontForText(font.font, font.pages[0], {1, 2, 3}, cyrillic, out));
}

std::vector<uint8_t> pacOf(const std::vector<PacMember> &members) {
    std::vector<uint8_t> out;
    CHECK(!writePac(members, out));
    return out;
}

std::string member(const stdfs::path &archive, const std::string &name) {
    PacArchive pac;
    std::vector<uint8_t> out;
    CHECK(!pac.open(archive) && !pac.read(name, out));
    return textOf(out);
}

std::string tableOf(const std::string &text) {
    return "==Title==\r\n" + text + "\r\n";
}

stdfs::path makeInstall(const stdfs::path &dir) {
    stdfs::create_directories(dir);
    const TestFont font = testFont();
    CHECK(
        put(dir / "Locale_en.pac", pacOf({{"ETC_EN.TXT", bytesOf(tableOf("Test title")), 0}, {"VOICE.WAV", {1}, 0}})));
    CHECK(put(dir / "Etc.pac", pacOf({{"ARIAL.DDF", font.font, 0},
                                      {"ARIAL_0.TGA", font.pages[0], 0},
                                      {"ARIAL_1.TGA", font.pages[1], 0},
                                      {"LOGO.TGA", {2}, 0}})));
    return dir;
}

std::string read(const Archive &files, const std::string &name) {
    std::vector<uint8_t> out;
    CHECK(!files.read(name, out));
    return textOf(out);
}

void testTextFiles(const stdfs::path &tmp) {
    const stdfs::path dir = makeInstall(tmp / "game");
    // The tables and fonts, and nothing else of the archives.
    auto files = textFiles(dir, {});
    std::vector<std::string> names = files->list();
    CHECK((names == std::vector<std::string>{"arial.ddf", "arial_0.tga", "arial_1.tga", "etc_en.txt"}));
    CHECK(read(*files, "etc_en.txt") == tableOf("Test title"));

    // A mod's member, in a folder named as its archive; one loose at a
    // layer above; a whole archive above that; one loose in the game's
    // folder above them all.
    CHECK(put(tmp / "a" / "Locale_en.pac" / "etc_en.txt", bytesOf(tableOf("Test a"))));
    CHECK(read(*textFiles(dir, {{tmp / "a", {}}}), "etc_en.txt") == tableOf("Test a"));
    CHECK(put(tmp / "b" / "ETC_EN.TXT", bytesOf(tableOf("Test b"))));
    CHECK(read(*textFiles(dir, {{tmp / "a", {}}, {tmp / "b", {}}}), "etc_en.txt") == tableOf("Test b"));
    // A member a layer hides is read from below.
    CHECK(read(*textFiles(dir, {{tmp / "a", {}}, {tmp / "b", {"etc_en.txt"}}}), "etc_en.txt") == tableOf("Test a"));
    stdfs::create_directories(tmp / "c");
    CHECK(put(tmp / "c" / "Locale_en.pac", pacOf({{"ETC_EN.TXT", bytesOf(tableOf("Test c")), 0}})));
    CHECK(read(*textFiles(dir, {{tmp / "b", {}}, {tmp / "c", {}}}), "etc_en.txt") == tableOf("Test c"));
    CHECK(put(dir / "Etc_en.txt", bytesOf(tableOf("Test loose"))));
    CHECK(read(*textFiles(dir, {{tmp / "c", {}}}), "etc_en.txt") == tableOf("Test loose"));
    stdfs::remove(dir / "Etc_en.txt");
}

void writePack(const stdfs::path &folder, const std::string &translation, const std::string &language) {
    CHECK(put(folder / "reluva.mod.ini",
              bytesOf("[mod]\nschema = 1\nid = at.test\nname = Test\ntype = translation\n[compatibility]\n"
                      "engine = netimmerse\ngame = legoalphateam\n[translation]\nlanguage = " +
                      language + "\n")));
    CHECK(put(folder / "etc.tsv", bytesOf("file\tkey\tcolumn\tenglish\ttranslation\netc_en.txt\tTitle\t\tTest "
                                          "title\t" +
                                          translation + "\n")));
}

void testTranslateFiles(const stdfs::path &tmp) {
    const stdfs::path dir = makeInstall(tmp / "game");
    const stdfs::path pack = tmp / "pack";
    writePack(pack, "Тест", "qps-cyrl");
    const std::vector<uint8_t> ttf = test::boxFont([] {
        std::vector<uint32_t> codes = test::asciiLetters();
        for (uint32_t c = 0x410; c < 0x450; ++c)
            codes.push_back(c);
        return codes;
    }());
    CHECK(put(pack / "font.ttf", ttf));
    std::vector<ContentFolderLayer> layers;
    std::vector<std::string> told;
    CHECK(!translateFiles(dir, nullptr, pack, tmp / "translation", layers, &told));
    CHECK(layers.size() == 2);
    if (layers.size() == 2) {
        // The archives rebuilt with them, read as the game reads them.
        const auto files = textFiles(dir, layers);
        CHECK(read(*files, "etc_en.txt") == tableOf("\xd2\xe5\xf1\xf2"));
        DdfFont written;
        std::vector<uint8_t> bytes;
        CHECK(!files->read("arial.ddf", bytes) && !written.parse(bytes) && written.glyph(0xD2)->width() > 0);
        const auto locale = fs::findFile(layers[0].folder, "Locale_en.pac");
        const auto etc = fs::findFile(layers[1].folder, "Etc.pac");
        CHECK(locale || fs::findFile(layers[1].folder, "Locale_en.pac"));
        CHECK(etc || fs::findFile(layers[0].folder, "Etc.pac"));
        // The rest of the archives as they were.
        for (const ContentFolderLayer &layer : layers) {
            if (const auto l = fs::findFile(layer.folder, "Locale_en.pac"))
                CHECK(member(*l, "VOICE.WAV") == "\x01");
            if (const auto e = fs::findFile(layer.folder, "Etc.pac"))
                CHECK(member(*e, "LOGO.TGA") == "\x02");
        }
    }
    CHECK(std::find(told.begin(), told.end(), "1 of the game's fonts written with the pack's letters") != told.end());

    // Its English as its translation, in Windows-1252: nothing written.
    const stdfs::path same = tmp / "same";
    writePack(same, "Test title", "fr");
    std::vector<ContentFolderLayer> plain;
    CHECK(!translateFiles(dir, nullptr, same, tmp / "same-files", plain, nullptr));
    CHECK(plain.empty());
    // No translation: nothing done.
    CHECK(!translateFiles(dir, nullptr, "", tmp / "none", plain, nullptr));
    CHECK(plain.empty() && !stdfs::exists(tmp / "none"));
}

} // namespace

static const reluva::test::Suite kSuite("netimmerse.unit.translation", {
                                                                           {"text", testText},
                                                                           {"fill", testFill},
                                                                           {"fonts", testFonts},
                                                                           {"text files", testTextFiles},
                                                                           {"translate files", testTranslateFiles},
                                                                       });
