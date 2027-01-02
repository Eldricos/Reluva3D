// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Harbinger's text for a translation pack (T13), with files made in code:
// the fonts' letters built of their own, the labels, menu lines and credits
// found and written, a pack's files read over the game's, and the game
// showing them.
//
//   reluva-tests stharbinger.unit.translation

#include "engines/stharbinger/formats/archive.h"
#include "engines/stharbinger/formats/font.h"
#include "engines/stharbinger/formats/resources.h"
#include "engines/stharbinger/game/game.h"
#include "engines/stharbinger/translation.h"
#include "graphics/text_letters.h"
#include "graphics/truetype.h"
#include "tests/engines/stharbinger/fixtures.h"
#include "tests/support/test.h"
#include "tests/support/truetype_writer.h"

#include <filesystem>
#include <fstream>
#include <algorithm>
#include <map>
#include <string>

using namespace reluva;
using namespace reluva::stharbinger;
using namespace reluva::stharbinger::testing;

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

// A font from 0x20 to 'e', 4 high and 3 wide, the space 1, blank but for an apostrophe
// (a dot at the top of its middle column), a backquote, E (its left column)
// and e (its bottom two rows).
ByteList makeFont() {
    ByteList out;
    const int count = 'e' - 0x20 + 1;
    out.push_back(uint8_t(count));
    out.push_back(0);
    for (int c = 0x20; c <= 'e'; c++) {
        out.insert(out.end(), {4, uint8_t(c == ' ' ? 1 : 3), 4});
        ByteList rows(4, 0);
        if (c == '\'')
            rows = {0x40, 0, 0, 0};
        else if (c == '`')
            rows = {0x80, 0x40, 0, 0};
        else if (c == 'E')
            rows = {0x80, 0x80, 0x80, 0x80};
        else if (c == 'e')
            rows = {0, 0, 0xe0, 0xe0};
        out.insert(out.end(), rows.begin(), rows.end());
    }
    return out;
}

// A font from 0x20 to 0xC6, 4 high: H 3 wide, Windows-1252's € (0x80) 5
// and Æ (0xC6) 7, every other blank and 3 wide.
ByteList makeWideFont() {
    ByteList out;
    const int count = 0xc6 - 0x20 + 1;
    out.push_back(uint8_t(count));
    out.push_back(0);
    for (int c = 0x20; c <= 0xc6; c++) {
        out.insert(out.end(), {4, uint8_t(c == 0xc6 ? 7 : c == 0x80 ? 5 : 3), 4});
        const uint8_t row = c == 'H' ? 0xe0 : c == 0xc6 ? 0xfe : c == 0x80 ? 0xf8 : 0;
        out.insert(out.end(), {row, row, row, row});
    }
    return out;
}

Font loadedFont(std::string_view otherShapes = {}) {
    Font font;
    MemoryReadStream stream(makeFont());
    CHECK(font.load(stream, otherShapes));
    return font;
}

// A pack's Windows-1251 text in the game's Windows-1252 font (T24): byte
// 0xC6 is Ж, made of the pack's TrueType font, not the font's Æ; 0x88 is
// €, the font's own at its byte, 0x80.
void testPackLetters() {
    auto made = std::make_shared<ttf::Font>();
    const auto box = [](int x1, int advance) {
        return reluva::test::TestGlyph{{{0, 0}, {0, 700}, {x1, 700}, {x1, 0}}, {3}, {}, advance};
    };
    CHECK(!made->load(reluva::test::testFont({box(400, 500), box(200, 300)}, {}, {}, {}, {'H', 0x416}, 800, -200)));
    Font game;
    MemoryReadStream gameStream(makeWideFont());
    CHECK(game.load(gameStream));
    Font cyrillic;
    MemoryReadStream stream(makeWideFont());
    CHECK(cyrillic.load(stream, {}, FontLettering{text::CodePage::kWindows1251, text::CodePage::kWindows1252, made}));
    CHECK(cyrillic.getStringWidth("H") == game.getStringWidth("H"));
    CHECK(cyrillic.getStringWidth("\x88") == game.getStringWidth("\x80") &&
          game.getStringWidth("\x80") != game.getStringWidth("\x88"));
    const int zhe = cyrillic.getStringWidth("\xc6");
    CHECK(zhe > 0 && zhe < game.getStringWidth("\xc6"));
}

// Whether any pixel of `screen`'s rows [top, bottom) is `colour`.
bool drawnIn(const Surface &screen, int top, int bottom, uint8_t colour) {
    for (int y = top; y < bottom; y++)
        for (int x = 0; x < screen.w; x++)
            if (*draw::at(screen, x, y) == colour)
                return true;
    return false;
}

void testFontLetters() {
    const Font font = loadedFont();
    // Room above its glyphs: at least three rows.
    CHECK(font.raised() == 3);
    const auto letters = font.letters();
    CHECK(letters != nullptr);
    const BitmapGlyph *e = letters->glyph('E');
    CHECK(e && e->height == 7 && e->pixels[size_t(2 * 3)] == 0 && e->pixels[size_t(3 * 3)] == 1);
    // é and È built of its e and E with its apostrophe and backquote; ñ has no tilde to take.
    CHECK(letters->builds(0xe9) && letters->builds(0xc8));
    CHECK(!letters->has(0xf1));
    // As wide as its letter; a built capital's accent drawn above the line.
    CHECK(font.getStringWidth("\xe9") == 3 && font.getStringWidth("E\xc8") == 6);
    Surface screen;
    draw::create(screen, 10, 12, 0);
    font.drawString(screen, 0, 6, "E", 7, 1);
    CHECK(drawnIn(screen, 6, 10, 7) && !drawnIn(screen, 0, 6, 7));
    draw::create(screen, 10, 12, 0);
    font.drawString(screen, 0, 6, "\xc8", 7, 1);
    CHECK(drawnIn(screen, 0, 6, 7) && drawnIn(screen, 6, 10, 7));
    // inkAbove: the rows of that accent above the line, for the save bar to make room for.
    int top = 0;
    while (top < 6 && !drawnIn(screen, top, top + 1, 7))
        top++;
    CHECK(top < 6 && font.inkAbove("\xc8") == 6 - top &&
          font.inkAbove("E\xc8"
                        "E") == 6 - top);
    CHECK(font.inkAbove("E") == 0 && font.inkAbove("") == 0);
    // A letter not built is drawn as the space: nothing.
    draw::create(screen, 10, 12, 0);
    font.drawString(screen, 0, 6, "\xf1", 7, 1);
    CHECK(!drawnIn(screen, 0, 12, 7) && font.getStringWidth("\xf1") == 1);

    // Glyphs that are other shapes lend no accent, nor count as drawn.
    const Font credits = loadedFont("'`");
    CHECK(!credits.letters()->has(0xe9) && !credits.letters()->has('\'') && credits.letters()->has('E'));
    draw::create(screen, 10, 12, 0);
    credits.drawString(screen, 0, 6, "'", 7, 1);
    CHECK(drawnIn(screen, 6, 7, 7)); // still drawn as the game draws it

    // Fonts that don't read.
    Font bad;
    MemoryReadStream none(ByteList{0, 0});
    CHECK(!bad.load(none) && bad.empty() && !bad.letters());
    ByteList cut = makeFont();
    cut.resize(cut.size() - 2);
    MemoryReadStream shortStream(cut);
    CHECK(!bad.load(shortStream) && bad.empty());
    MemoryReadStream tooMany(ByteList{225, 0});
    CHECK(!bad.load(tooMany));
}

std::map<std::string, ByteList> gameText() {
    return {
        {"ccr.all/com010", ByteList{'O', 'p', 's', 0, 0, 'R', 'i', 'n', 'g', 0}},
        {"ccr.all/com020", bytesOf("Yes")},
        {"text/menu.txt",
         bytesOf(std::string(kNewGameText) + "\r\n" + kDeleteGameText + "\r\n" + kNameSaveText + "\r\n")},
        {"text/credits.txt", bytesOf("Heading\r\nA name\r\n")},
        {"text/reluva.txt", bytesOf(std::string(kQuitText) + "\r\n")},
        {"art/short.fnt", makeFont()},
        {"art/han.fnt", makeFont()},
        {"art/mouse.ani", bytesOf("not text")},
    };
}

const TranslatableText *find(const std::vector<TranslatableText> &text, const std::string &file,
                             const std::string &key) {
    for (const TranslatableText &line : text)
        if (line.key.file == file && line.key.key == key)
            return &line;
    return nullptr;
}

void testText() {
    const auto adapter = translationAdapter();
    const Files files(gameText());
    const std::vector<TranslatableText> text = adapter->text(files);
    // Labels by choice, an empty one left out; the rest by their English.
    CHECK(text.size() == 9);
    const TranslatableText *ops = find(text, "ccr.all/com010", "choice 0");
    CHECK(ops && ops->english == "Ops" && ops->font == "SHORT.FNT");
    CHECK(!find(text, "ccr.all/com010", "choice 1"));
    CHECK(find(text, "ccr.all/com010", "choice 2") && find(text, "ccr.all/com010", "choice 2")->english == "Ring");
    CHECK(find(text, "ccr.all/com020", "choice 0"));
    const TranslatableText *heading = find(text, "text/credits.txt", "Heading");
    CHECK(heading && heading->english == "Heading" && heading->font == "HAN.FNT");
    CHECK(find(text, "text/menu.txt", kNameSaveText) &&
          find(text, "text/menu.txt", kNameSaveText)->font == "SHORT.FNT");
    CHECK(find(text, "text/reluva.txt", kQuitText));

    CHECK(adapter->table("ccr.all/com010") == "labels.tsv");
    CHECK(adapter->table("text/menu.txt") == "menu.tsv");
    CHECK(adapter->table("text/credits.txt") == "credits.tsv");
    CHECK(adapter->table("text/reluva.txt") == "reluva.tsv");
    CHECK(adapter->table("art/short.fnt") == "other.tsv");

    // The fonts a pack may bring: those the game has.
    const Files pack({{"art/short.fnt", makeFont()}, {"art/other.fnt", makeFont()}, {"labels.tsv", {}}});
    CHECK(adapter->packFiles(pack, files) == std::vector<std::string>{"art/short.fnt"});
    const Files noCredits({{"art/short.fnt", makeFont()}});
    CHECK(adapter->packFiles(Files({{"art/han.fnt", makeFont()}}), noCredits).empty());

    // Each font's letters: its own, and those built.
    TranslationFonts fonts;
    CHECK(!adapter->letters(files, false, fonts));
    CHECK(fonts.size() == 2 && fonts.count("SHORT.FNT") && fonts.count("HAN.FNT"));
    CHECK(fonts["SHORT.FNT"](0xe9) && !fonts["SHORT.FNT"](0xf1) && !fonts["SHORT.FNT"](0x0107));
    // han.fnt's ` is another shape: no grave is built of it.
    CHECK(fonts["SHORT.FNT"](0xc8) && !fonts["HAN.FNT"](0xc8) && fonts["HAN.FNT"](0xe9));
    std::map<std::string, ByteList> fontless = gameText();
    fontless.erase("art/han.fnt");
    CHECK(adapter->letters(Files(fontless), false, fonts));
    // The same fonts as bitmaps, for letters made to their measure (T23):
    // 1 ink, 0 clear, drawn white on black.
    TranslationBitmapFonts bitmaps;
    CHECK(!adapter->bitmapFonts(files, bitmaps));
    CHECK(bitmaps.size() == 2 && bitmaps.count("SHORT.FNT") && bitmaps.count("HAN.FNT"));
    const TranslationBitmapFont &shortFont = bitmaps["SHORT.FNT"];
    CHECK(shortFont.letters && shortFont.letters->clear() == 0 && shortFont.colours.size() == 2);
    const BitmapGlyph *e = shortFont.letters ? shortFont.letters->glyph('E') : nullptr;
    CHECK(e && std::count(e->pixels.begin(), e->pixels.end(), 1) == 4);
    CHECK(adapter->bitmapFonts(Files(fontless), bitmaps));
}

void testFill() {
    const auto adapter = translationAdapter();
    const std::map<std::string, ByteList> game = gameText();
    std::map<TranslationKey, std::string> applied = {
        {{"ccr.all/com010", "choice 1", ""}, "never shown"},        {{"ccr.all/com020", "choice 0", ""}, "Oui"},
        {{"text/menu.txt", kNewGameText, ""}, "Nouvelle partie ?"}, {{"text/credits.txt", "A name", ""}, "Un nom"},
        {{"text/credits.txt", "Heading", ""}, "Heading"},
    };
    applied[{"ccr.all/com010", "choice 2", ""}] = std::string("Anneau\t\xc3\xa9\n\0x", 12);
    ByteList out;
    size_t filled = 0;
    CHECK(!adapter->fill("ccr.all/com010", game.at("ccr.all/com010"), applied, out, &filled));
    // Its NULs kept, the empty label too; tabs and line ends as spaces, a NUL left out.
    CHECK(out == bytesOf(std::string("Ops\0\0Anneau \xe9 x\0", 16)));
    CHECK(filled == 1);
    // A last label without its NUL stays so.
    CHECK(!adapter->fill("ccr.all/com020", game.at("ccr.all/com020"), applied, out, &filled));
    CHECK(textOf(out) == "Oui" && filled == 1);
    // A text file: the English, a tab and what's shown, where translated.
    CHECK(!adapter->fill("text/menu.txt", game.at("text/menu.txt"), applied, out, &filled));
    CHECK(textOf(out) ==
          std::string(kNewGameText) + "\tNouvelle partie ?\r\n" + kDeleteGameText + "\r\n" + kNameSaveText + "\r\n");
    CHECK(filled == 1);
    CHECK(!adapter->fill("text/credits.txt", game.at("text/credits.txt"), applied, out, &filled));
    // One translated as its English: written as the game's.
    CHECK(textOf(out) == "Heading\r\nA name\tUn nom\r\n" && filled == 2);
    CHECK(!adapter->fill("art/mouse.ani", game.at("art/mouse.ani"), applied, out, &filled));
    CHECK(textOf(out) == "not text" && filled == 0);
    // A Cyrillic pack's label, in Windows-1251.
    applied[{"ccr.all/com020", "choice 0", ""}] = "Да";
    CHECK(!adapter->forScript(TranslationScript::kCyrillic)
               ->fill("ccr.all/com020", game.at("ccr.all/com020"), applied, out, &filled));
    CHECK(textOf(out) == "\xc4\xe0" && filled == 1);

    std::map<std::string, std::string> shown;
    readShownLines("Heading\r\nA name\tUn nom\r\nB\tbe\n", shown);
    CHECK(shown.size() == 2 && shown["A name"] == "Un nom" && shown["B"] == "be");
}

void testOverlong() {
    const auto adapter = translationAdapter();
    const Files files(gameText());
    const std::vector<TranslatableText> text = adapter->text(files);
    // The font's letters are 3 wide, its space 1: the confirmation holds 358
    // pixels, the description bar 326, the credits 380.
    const std::map<TranslationKey, std::string> applied = {
        {{"ccr.all/com010", "choice 0", ""}, std::string(24, 'a')},
        {{"ccr.all/com010", "choice 2", ""}, std::string(25, 'a')},
        {{"text/menu.txt", kNewGameText, ""}, std::string(120, 'a')},
        {{"text/menu.txt", kNameSaveText, ""}, std::string(108, 'a') + "  "},
        {{"text/menu.txt", kDeleteGameText, ""}, std::string(119, 'a') + " "},
        {{"text/reluva.txt", kQuitText, ""}, std::string(119, 'a') + " "},
        {{"text/credits.txt", "Heading", ""}, std::string(127, 'a')},
        {{"text/credits.txt", "A name", ""}, std::string(126, 'a') + "  "},
    };
    const std::vector<TranslationOverflow> over = adapter->overlong(files, text, applied);
    std::map<std::string, std::string> found;
    for (const TranslationOverflow &o : over)
        found[o.key.file + ": " + o.key.key] = o.detail;
    CHECK(found.size() == 3);
    CHECK(found["ccr.all/com010: choice 2"] == "25 letters, the menu shows 24");
    CHECK(found[std::string("text/menu.txt: ") + kNewGameText] == "360 pixels wide, the line holds 358");
    CHECK(found["text/credits.txt: Heading"] == "381 pixels wide, the line holds 380");
    // Each line just as wide as its place fits; the name prompt, in the bar, a pixel more does not.
    const std::map<TranslationKey, std::string> bar = {{{"text/menu.txt", kNameSaveText, ""}, std::string(109, 'a')}};
    const std::vector<TranslationOverflow> barOver = adapter->overlong(files, text, bar);
    CHECK(barOver.size() == 1 && barOver[0].detail == "327 pixels wide, the line holds 326");
}

// The reply menu beside the hotspot a scene's CONVERSE holds its dialogue
// at: the right side's room to 619, the left's to the hotspot's x less 10.
void testMenuRoom() {
    const auto adapter = translationAdapter();
    std::map<std::string, ByteList> game = gameText();
    game["ccr.all/com030"] = bytesOf("Here");
    game["ccr.all/com050"] = bytesOf(std::string(20, 'a'));
    // door, 40 to 570: 49 right of it, 30 left. wall, 600 to 639 and then
    // by SETRECT 60 to 630: 50 to its left, the less. moved only by a variable.
    const ScriptBuilder script = ScriptBuilder()
                                     .cmd(kCmdHotspot, {sym(0), num(40), num(0), num(530), num(10)})
                                     .cmd(kCmdHotspot, {sym(1), num(600), num(0), num(39), num(10)})
                                     .cmd(kCmdSetRect, {sym(1), num(60), num(0), num(570), num(10)})
                                     .cmd(kCmdSetRect, {sym(2), var(0), num(0), num(570), num(10)})
                                     .cmd(kCmdConverse, {sym(0), sym(0)})
                                     .cmd(kCmdConverse, {sym(1), sym(1)})
                                     .cmd(kCmdConverse, {sym(2), sym(2)})
                                     .cmd(kCmdConverse, {sym(3), sym(0)});
    game["cc.all/0"] = script.build();
    game["cd.all/0"] = nameList({"com010", "com020", "com030", "com050"}, "test.ccg");
    game["ch.all/0"] = nameList({"door", "wall", "moved"}, "test.ccg");
    const Files files(game);
    const std::vector<TranslatableText> text = adapter->text(files);
    // The font's letters are 3 wide, its space 1.
    const std::map<TranslationKey, std::string> applied = {
        {{"ccr.all/com010", "choice 0", ""}, std::string(16, 'a') + " "},
        {{"ccr.all/com010", "choice 2", ""}, std::string(16, 'a') + "  "},
        {{"ccr.all/com020", "choice 0", ""}, std::string(16, 'a') + "  "},
        {{"ccr.all/com030", "choice 0", ""}, std::string(24, 'a')},
        // Held to its English's 60, not the door's 49.
        {{"ccr.all/com050", "choice 0", ""}, std::string(20, 'a') + " "},
    };
    std::map<std::string, std::string> found;
    for (const TranslationOverflow &o : adapter->overlong(files, text, applied))
        found[o.key.file + ": " + o.key.key] = o.detail;
    CHECK(found.size() == 2);
    CHECK(found["ccr.all/com010: choice 2"] == "50 pixels wide, the menu holds 49 beside hotspot door in TEST");
    CHECK(found["ccr.all/com050: choice 0"] == "61 pixels wide, the menu holds 60 beside hotspot door in TEST");
    const std::map<TranslationKey, std::string> wider = {
        {{"ccr.all/com020", "choice 0", ""}, std::string(17, 'a')},
        {{"ccr.all/com050", "choice 0", ""}, std::string(20, 'a')},
    };
    const std::vector<TranslationOverflow> over = adapter->overlong(files, text, wider);
    CHECK(over.size() == 1 && over[0].key.file == "ccr.all/com020" &&
          over[0].detail == "51 pixels wide, the menu holds 50 beside hotspot wall in TEST");
}

void writeText(const stdfs::path &file, const std::string &text) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

// A pack in `folder` of these rows: file, key, English, translation.
void writePack(const stdfs::path &folder, const std::vector<std::vector<std::string>> &rows) {
    writeText(folder / "reluva.mod.ini",
              "[mod]\nschema = 1\nid = ds9.fr\nname = Test\ntype = translation\n"
              "[compatibility]\nengine = stharbinger\ngame = ds9harbinger\n[translation]\nlanguage = fr\n");
    std::map<std::string, std::string> tables;
    for (const auto &row : rows) {
        const std::string table = row[0].starts_with("ccr.all/") ? "labels.tsv"
                                  : row[0] == "text/menu.txt"    ? "menu.tsv"
                                  : row[0] == "text/credits.txt" ? "credits.tsv"
                                                                 : "reluva.tsv";
        tables[table] += row[0] + "\t" + row[1] + "\t\t" + row[2] + "\t" + row[3] + "\n";
    }
    for (const auto &[table, lines] : tables)
        writeText(folder / table, "file\tkey\tcolumn\tenglish\ttranslation\n" + lines);
}

// A game of two dialogues' labels, a font and credits.
stdfs::path makeGame(const stdfs::path &dir) {
    writeArchive(dir, "CCR", {ByteList{'O', 'p', 's', 0}, ByteList{'Y', 'e', 's', 0, 'N', 'o', 0}});
    putFile(dir / "ART" / "SHORT.FNT", makeFont());
    putFile(dir / "DEEP.EXE", makeExe({"*Heading", "A name", "*A name", ""}));
    return dir;
}

void testTranslateFiles(const stdfs::path &tmp) {
    const stdfs::path dir = makeGame(tmp / "game");
    {
        Resources resources;
        resources.addGamePath(dir.string());
        const std::unique_ptr<Archive> files = textFiles(resources);
        const std::vector<std::string> names = files->list();
        CHECK(names.size() == 6);
        CHECK(files->has("ccr.all/com010") && files->has("CCR.ALL/COM020") && !files->has("ccr.all/com030"));
        CHECK(files->has("art/short.fnt") && !files->has("art/han.fnt") && !files->has("art/mouse.ani"));
        ByteList bytes;
        CHECK(!files->read("ccr.all/com020", bytes) && bytes == ByteList({'Y', 'e', 's', 0, 'N', 'o', 0}));
        // The credits once each, a heading without its *, no blank line.
        CHECK(!files->read("text/credits.txt", bytes) && textOf(bytes) == "Heading\r\nA name\r\n");
        CHECK(!files->read("text/menu.txt", bytes) && textOf(bytes).starts_with(std::string(kNewGameText) + "\r\n"));
        CHECK(files->read("art/han.fnt", bytes));
    }

    // A pack: CCR.ALL and its LST made again, the menu's lines, read over the game's.
    const stdfs::path pack = tmp / "pack";
    writePack(pack, {{"ccr.all/com020", "choice 1", "No", "Non merci"},
                     {"text/menu.txt", kNewGameText, kNewGameText, "Nouvelle partie ?"}});
    Resources resources;
    resources.addGamePath(dir.string());
    const stdfs::path folder = tmp / "translation";
    writeText(folder / "stale.txt", "left from before");
    std::vector<std::string> told;
    CHECK(!translateFiles(resources, nullptr, pack, folder, &told));
    CHECK(!stdfs::exists(folder / "stale.txt"));
    CHECK(stdfs::exists(folder / "CCR.ALL") && stdfs::exists(folder / "CCR.LST"));
    CHECK(stdfs::exists(folder / "TEXT" / "MENU.TXT") && !stdfs::exists(folder / "TEXT" / "RELUVA.TXT"));
    CHECK(!stdfs::exists(folder / "TEXT" / "CREDITS.TXT") && !stdfs::exists(folder / "ART"));
    const auto ccr = LstArchive::open(resources.getSearchSet(), "CCR");
    CHECK(ccr && ccr->size() == 2);
    if (ccr && ccr->size() == 2) {
        const auto first = ccr->getEntry(0);
        const auto second = ccr->getEntry(1);
        CHECK(ByteList(first->data(), first->data() + first->size()) == ByteList({'O', 'p', 's', 0}));
        CHECK(textOf(ByteList(second->data(), second->data() + second->size())) == std::string("Yes\0Non merci\0", 14));
    }
    std::map<std::string, std::string> shown;
    const auto menu = resources.openFile(kMenuTextFile);
    CHECK(menu != nullptr);
    if (menu) {
        const ByteList bytes = menu->readAll();
        readShownLines(textOf(bytes), shown);
    }
    CHECK(shown.size() == 1 && shown[kNewGameText] == "Nouvelle partie ?");
    CHECK(!told.empty());

    // Its English as its translation: nothing written, nothing read over the game's.
    const stdfs::path same = tmp / "same";
    writePack(same, {{"ccr.all/com020", "choice 1", "No", "No"},
                     {"text/menu.txt", kNewGameText, kNewGameText, kNewGameText}});
    Resources plain;
    plain.addGamePath(dir.string());
    const stdfs::path sameFolder = tmp / "same-files";
    CHECK(!translateFiles(plain, nullptr, same, sameFolder, nullptr));
    CHECK(stdfs::is_empty(sameFolder) && !plain.hasFile(kMenuTextFile));
    // No translation: nothing done.
    const stdfs::path noneFolder = tmp / "none";
    CHECK(!translateFiles(plain, nullptr, "", noneFolder, nullptr));
    CHECK(!stdfs::exists(noneFolder));
}

void testGameShows(const stdfs::path &tmp) {
    const stdfs::path dir = makeGame(tmp / "game");
    ScriptBuilder s0;
    s0.cmd(kCmdScene, {sym(0)}).cmd(kCmdReturn);
    writeArchive(dir, "CC", {s0.build()});
    const stdfs::path pack = tmp / "pack";
    writePack(pack, {{"text/menu.txt", kNewGameText, kNewGameText, "Nouvelle partie ?"},
                     {"text/reluva.txt", kQuitText, kQuitText, "Quitter ?"},
                     {"text/credits.txt", "Heading", "Heading", "Titre"}});
    NullSystem system;
    Platform platform(system, nullptr, {});
    Options options = optionsFor(dir);
    options.translation = pack;
    options.translationFolder = tmp / "translation";
    Harbinger engine(&platform, options);
    engine.initResources();
    CHECK(stdfs::exists(tmp / "translation" / "TEXT" / "MENU.TXT"));
    Game game(&engine);
    CHECK(game.say(kNewGameText) == "Nouvelle partie ?" && game.say(kQuitText) == "Quitter ?");
    CHECK(game.say(kLoadGameText) == kLoadGameText);
    CHECK(game.say("Heading") == "Titre");
}

} // namespace

static const reluva::test::Suite kSuite("stharbinger.unit.translation",
                                        {
                                            {"font letters", [](const stdfs::path &) { testFontLetters(); }},
                                            {"pack letters", [](const stdfs::path &) { testPackLetters(); }},
                                            {"text", [](const stdfs::path &) { testText(); }},
                                            {"fill", [](const stdfs::path &) { testFill(); }},
                                            {"overlong", [](const stdfs::path &) { testOverlong(); }},
                                            {"menu room", [](const stdfs::path &) { testMenuRoom(); }},
                                            {"translate files", testTranslateFiles},
                                            {"game shows", testGameShows},
                                        });
