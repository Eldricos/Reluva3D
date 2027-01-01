// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Generations' text for a translation pack (T10): the
// subtitles, scans, ending texts and credits it finds and writes in, the
// letters its fonts build, and what is too long for where it's drawn.
//
//   reluva-tests stgenerations.unit.translation

#include "common/archive.h"
#include "common/bytes.h"
#include "common/stream.h"
#include "engines/registry.h"
#include "engines/stgenerations/formats/combatdata.h"
#include "engines/stgenerations/formats/credits.h"
#include "engines/stgenerations/formats/font.h"
#include "engines/stgenerations/translation.h"
#include "graphics/text_letters.h"
#include "graphics/truetype.h"
#include "tests/engines/stgenerations/support.h"
#include "tests/support/truetype_writer.h"

#include <algorithm>
#include <cstring>
#include <tuple>

using namespace reluva;
using namespace reluva::stgenerations;
using stgtest::TempDir;

namespace {

struct Glyph {
    uint16_t code;
    uint8_t width;
    uint8_t height;
    std::vector<uint8_t> pixels;
};

// A .FNT font (formats/font.h): transparent colour 0.
std::vector<uint8_t> fontFile(uint8_t height, const std::vector<Glyph> &glyphs) {
    MemoryWriteStream body;
    for (const Glyph &g : glyphs) {
        body.writeUint16LE(g.code);
        body.writeUint16LE((uint16_t)(g.width * g.height + 2));
        body.writeByte(g.width);
        body.writeByte(g.height);
        body.write(g.pixels.data(), (uint32_t)g.pixels.size());
    }
    MemoryWriteStream file;
    file.writeUint32BE(tagBE('F', 'O', 'N', 'T'));
    file.writeUint32LE(8 + body.size());
    file.writeUint16LE((uint16_t)glyphs.size());
    file.writeByte(0);
    file.writeByte(height);
    file.writeUint32LE(0);
    file.write(body.data().data(), body.size());
    return file.data();
}

// A glyph `width` wide and 6 high, inked (colour 7) on the rows from `top`.
Glyph block(uint16_t code, uint8_t width, int top) {
    Glyph g{code, width, 6, std::vector<uint8_t>(width * 6, 0)};
    for (int y = top; y < 6; y++)
        for (int x = 0; x < width; x++)
            g.pixels[y * width + x] = 7;
    return g;
}

// An apostrophe: one dot in its top row, the acute an é is built with.
Glyph apostrophe() {
    Glyph g{'\'', 2, 6, std::vector<uint8_t>(12, 0)};
    g.pixels[1] = 7;
    return g;
}

// e, E, ' and an A shorter than the line: 3 rows of 6.
std::vector<uint8_t> testFont(uint8_t letterWidth = 3) {
    return fontFile(
        6, {block('e', letterWidth, 2), block('E', letterWidth, 0), apostrophe(), {'A', 2, 3, {7, 7, 7, 7, 7, 7}}});
}

Font loadFont(const std::vector<uint8_t> &bytes) {
    Font font;
    MemoryReadStream stream(bytes);
    CHECK(font.load(stream));
    return font;
}

// A pack's Windows-1251 text in the game's Windows-1252 font (T24): byte
// 0xC6 is Ж, which the font hasn't got, so it's made of the pack's
// TrueType font, not drawn as the font's Æ; the game's own text as before.
void testPackLetters() {
    const std::vector<uint8_t> bytes = fontFile(6, {block('H', 4, 0), {0xc6, 9, 6, std::vector<uint8_t>(54, 7)}});
    const auto box = [](int x1, int advance) {
        return test::TestGlyph{{{0, 0}, {0, 700}, {x1, 700}, {x1, 0}}, {3}, {}, advance};
    };
    auto made = std::make_shared<ttf::Font>();
    CHECK(!made->load(test::testFont({box(400, 500), box(200, 300)}, {}, {}, {}, {'H', 0x416}, 800, -200)));
    Font cyrillic;
    MemoryReadStream stream(bytes);
    CHECK(cyrillic.load(stream, FontLettering{text::CodePage::kWindows1251, text::CodePage::kWindows1252, made}));
    CHECK(cyrillic.getCharWidth('H') == 4);
    const int zhe = cyrillic.getCharWidth(0xc6);
    CHECK(zhe > 0 && zhe < 9);
    CHECK(cyrillic.getCharWidth(0xdf) == 0); // Я: neither font has it
    CHECK(loadFont(bytes).getCharWidth(0xc6) == 9);
}

// A font's letters, built of its own glyphs; a copy's too.
void testFontLetters() {
    Font font = loadFont(testFont());
    CHECK(!font.hasGlyph(0xE9));
    CHECK(font.letters()->has(0xE9) && font.letters()->builds(0xE9));
    CHECK(font.getCharWidth(0xE9) == 3);
    CHECK(font.getCharWidth(0xC9) == 3); // É, its accent over E's top
    CHECK(font.getCharWidth(0xF1) == 0); // ñ: no tilde to build it with
    CHECK(font.getCharWidth(0x81) == 0); // a byte cp1252 has no letter for
    // A shorter glyph draws as before; the rows under it stay clear.
    Canvas s;
    s.create(8, 6, Canvas::kClut8);
    s.fillRect(Rect(0, 0, 8, 6), 9);
    font.drawString(s, "A", 0, 0);
    CHECK(s.getPixel(0, 2) == 7u && s.getPixel(0, 3) == 9u);
    // é: e's ink, and the apostrophe's dot over it.
    font.drawString(s, "\xe9", 3, 0);
    CHECK(s.getPixel(3, 2) == 7u && s.getPixel(3, 5) == 7u);
    int accent = 0;
    for (int y = 0; y < 2; y++)
        for (int x = 3; x < 6; x++)
            accent += s.getPixel(x, y) == 7u;
    CHECK(accent == 1);

    // A copy keeps its letters when the font it was copied from is gone.
    Font copy = font;
    font = Font();
    CHECK(copy.getCharWidth(0xE9) == 3);
    CHECK(copy.letters()->has(0xE9));

    // A font with only capitals builds é of its E, as it draws e.
    Font capitals = loadFont(fontFile(6, {block('E', 4, 0), apostrophe()}));
    CHECK(capitals.getCharWidth('e') == 4);
    CHECK(capitals.getCharWidth(0xE9) == 4);
}

// A .MET font's letters, from its strip's light pixels.
void testMetLetters() {
    MetFont font;
    font.cells['e' - 32] = {0, 0, 3, 6};
    font.cells['\'' - 32] = {4, 0, 2, 6};
    CombatImage strip;
    strip.w = 8;
    strip.h = 6;
    strip.pixels.assign(48, 0xFF000000u); // dark, index 0
    strip.indices.assign(48, 0);
    auto ink = [&](int x, int y) {
        strip.pixels[y * 8 + x] = 0xFFE0E0E0u;
        strip.indices[y * 8 + x] = 5;
    };
    for (int y = 2; y < 6; y++)
        for (int x = 0; x < 3; x++)
            ink(x, y);
    ink(5, 0);
    const MetLetters letters = metLetters(font, strip);
    CHECK(letters.letters && letters.clear != 5);
    CHECK(letters.colours[5] == 0xFFE0E0E0u);
    CHECK(letters.letters->has('e') && !letters.letters->builds('e'));
    const BitmapGlyph *e = letters.letters->glyph(0xE9);
    CHECK(e && letters.letters->builds(0xE9));
    if (e) {
        CHECK(e->width == 3 && e->height == 6);
        CHECK(std::count(e->pixels.begin(), e->pixels.end(), 5) == 13); // e's 12 and the accent's 1
    }
    CHECK(!letters.letters->has(0xF1));
    // The dark is never drawn.
    CHECK(!metInk(0xFF000000u) && metInk(0xFFE0E0E0u) && !metInk(0x00FFFFFFu));
}

struct Record {
    std::string heading;
    std::string name;
    uint32_t style;
};

// A program laid out as sgens.exe is where the credits are: a section
// holding the table at 0x5401CC and its strings.
std::vector<uint8_t> program(const std::vector<Record> &records, uint32_t headersSize = 0x400) {
    std::vector<uint8_t> d(0x1400, 0);
    auto put16 = [&](size_t o, uint32_t v) {
        d[o] = (uint8_t)v;
        d[o + 1] = (uint8_t)(v >> 8);
    };
    auto put32 = [&](size_t o, uint32_t v) {
        put16(o, v & 0xFFFF);
        put16(o + 2, v >> 16);
    };
    d[0] = 'M';
    d[1] = 'Z';
    put32(0x3C, 0x80);
    put32(0x80, 0x4550);
    put16(0x86, 1);   // sections
    put16(0x94, 224); // optional header's size
    const size_t opt = 0x98;
    put16(opt, 0x10B);
    put32(opt + 28, 0x400000);
    put32(opt + 32, 0x1000);
    put32(opt + 36, 0x200);
    put32(opt + 56, 0x141000);
    put32(opt + 60, headersSize);
    const size_t section = opt + 224;
    std::memcpy(&d[section], ".data\0\0\0", 8);
    put32(section + 8, 0x1000);
    put32(section + 12, 0x140000);
    put32(section + 16, 0x1000);
    put32(section + 20, 0x400);
    // The table, and the strings after it.
    size_t table = 0x400 + 0x1CC;
    size_t strings = 0x400 + 0x600;
    auto string = [&](const std::string &s) -> uint32_t {
        if (s.empty())
            return 0;
        const uint32_t va = 0x540000 + (uint32_t)(strings - 0x400);
        std::memcpy(&d[strings], s.data(), s.size());
        strings += s.size() + 1;
        return va;
    };
    for (const Record &r : records) {
        put32(table, string(r.heading));
        put32(table + 4, string(r.name));
        put32(table + 8, r.style);
        table += 12;
    }
    put32(table + 8, 9); // the table's end
    return d;
}

std::vector<Record> credits() {
    return {{"Producer", "SIMON", 3}, {"Artists", "ANN", 1}, {"", "GAP", 0}, {"", "BOB", 1}};
}

// The credits' table read, and written with other strings in a section of
// their own.
void testCredits() {
    std::vector<CreditRecord> read;
    CHECK(readCredits(program(credits()), read));
    CHECK(read.size() == 4);
    CHECK(read[0].heading == "Producer" && read[0].name == "SIMON" && read[0].style == 3);
    CHECK(read[3].heading.empty() && read[3].name == "BOB");
    // Another program: its first heading isn't the Producer.
    CHECK(!readCredits(program({{"Director", "X", 3}}), read));
    CHECK(!readCredits(std::vector<uint8_t>(64, 0), read));

    std::vector<uint8_t> written;
    CHECK(!writeCredits(program(credits()),
                        {{{0, CreditField::kHeading}, "Producteur"},
                         {{3, CreditField::kName}, "BOB L\xc9ON"},
                         {{9, CreditField::kName}, "past the end"}},
                        written));
    CHECK(readCredits(written, read));
    CHECK(read.size() == 4);
    CHECK(read[0].heading == "Producteur" && read[0].name == "SIMON");
    CHECK(read[1].heading == "Artists" && read[1].name == "ANN");
    CHECK(read[3].name == "BOB L\xc9ON");
    CHECK(written[0x86] == 2);
    CHECK(written.size() > program(credits()).size());
    // Past the last record (the table's end): nothing written.
    CHECK(!writeCredits(program(credits()), {{{4, CreditField::kName}, "end"}}, written));
    CHECK(written == program(credits()));
    // Nothing to write: the program as it was.
    CHECK(!writeCredits(program(credits()), {}, written));
    CHECK(written == program(credits()));
    // No room in its headers for another section.
    CHECK(writeCredits(program(credits(), 0x1A0 + 20), {{{0, CreditField::kHeading}, "P"}}, written));
}

// A game's files: a subtitle of each kind, a list of sounds that isn't
// one, the scans, the story's, an ending text, the credits and the fonts.
void writeGame(const TempDir &dir) {
    dir.writeFile("STELLAR.DAT/SOUND/VOICES/A.TXT", "PICARD: \"ONE\r\n  TWO.\"\r\n");
    dir.writeFile("STELLAR.DAT/SOUND/VOICES/A.WAV", "RIFF");
    dir.writeFile("STELLAR.DAT/SOUND/VOICES/LIST.TXT", "A.WAV\r\n");
    dir.writeFile("COMBAT.DAT/B.TXT", "WORF: \"FIRE.\"\r\n");
    dir.writeFile("COMBAT.DAT/B.WAV", "RIFF");
    dir.writeFile("VERID1.DAT/VERID1/SOUNDS/C.TXT", "RIKER: \"GO.\"\r\n");
    dir.writeFile("VERID1.DAT/VERID1/SOUNDS/C.WAV", "RIFF");
    dir.writeFile("VERID1.DAT/VERID1/SOUNDS/QUIET.TXT", "\r\n");
    dir.writeFile("VERID1.DAT/VERID1/SOUNDS/QUIET.WAV", "RIFF");
    dir.writeFile("STELLAR.DAT/DESIGN/UNIVERSE.INI", "[Universe]\r\nNumSuns=1\r\n\r\n[Amargosa]\r\n"
                                                     "TextureGraphic=View\\a.bmp\r\n"
                                                     "ShortScan=AMARGOSA:~A star.\r\n"
                                                     "shortscan=Second copy\r\n"
                                                     "longscan = Far away.  \r\n"
                                                     "; ShortScan=a comment\r\n"
                                                     "[amargosa]\r\nSoranScan=Merged section\r\n"
                                                     "[Fleet1]\r\nDeadScanText=\r\n");
    dir.writeFile("STELLAR.DAT/DESIGN/STATES.INI", "[Start]\r\nSetText Short SpaceStation STATION:~Damaged.\r\n"
                                                   "GotoSun Amargosa\r\n"
                                                   "  settext Long Fleet3 Fleet logs.\r\n"
                                                   "SetText Short SpaceStation STATION:~Damaged.\r\n"
                                                   "SetText Short\r\n");
    dir.writeFile("OPTIONS.DAT/TEXT1.TXT", "Creditbk.bmp\r\nGOver1.wav\r\ncredits.fnt\r\n"
                                           "          Hello there.  \r\n\r\n"
                                           "                                        Bye.\r\n");
    dir.writeFile("OPTIONS.DAT/TEXTX.TXT", "Not an ending.\r\n");
    dir.writeFile("SGENS.EXE", program(credits()));
    dir.writeFile("COMMON.DAT/FONTS/ACTION.FNT", fontFile(6, {block('A', 10, 0), block('e', 3, 2), apostrophe()}));
    dir.writeFile("STELLAR.DAT/FONTS/STELLAR.FNT", fontFile(6, {block('A', 8, 0)}));
    dir.writeFile("OPTIONS.DAT/CREDITS.FNT", fontFile(6, {block('A', 10, 0), block(' ', 10, 6)}));
    dir.writeFile("COMBAT.DAT/FONTSCAN.MET", std::vector<uint8_t>(768, 0));
    // An 8 by 2 Sun raster, light grey on black.
    MemoryWriteStream ras;
    for (uint32_t v : {0x59A66A95u, 8u, 2u, 8u, 16u, 1u, 1u, 6u})
        ras.writeUint32BE(v);
    for (uint8_t v : {0, 224, 0, 224, 0, 224})
        ras.writeByte(v);
    for (int i = 0; i < 16; i++)
        ras.writeByte(i % 2);
    dir.writeFile("COMBAT.DAT/SCANNER.RAS", ras.data());
}

const TranslatableText *find(const std::vector<TranslatableText> &text, const std::string &file, const std::string &key,
                             const std::string &column = "") {
    for (const TranslatableText &line : text)
        if (line.key == TranslationKey{file, key, column})
            return &line;
    return nullptr;
}

std::string english(const std::vector<TranslatableText> &text, const std::string &file, const std::string &key,
                    const std::string &column = "") {
    const TranslatableText *line = find(text, file, key, column);
    return line ? line->english : "(none)";
}

std::string filled(const Archive &files, const std::string &file, const std::map<TranslationKey, std::string> &applied,
                   size_t *count = nullptr) {
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> out;
    CHECK(!files.read(file, bytes));
    CHECK(!translationAdapter()->fill(file, bytes, applied, out, count));
    return {out.begin(), out.end()};
}

constexpr const char *kSub = "stellar.dat/sound/voices/a.txt";
constexpr const char *kUniverse = "stellar.dat/design/universe.ini";
constexpr const char *kStates = "stellar.dat/design/states.ini";
constexpr const char *kScreen = "options.dat/text1.txt";

// Each line the game shows, by what names it, in the font it's drawn in.
void testText() {
    TempDir dir;
    writeGame(dir);
    DirectoryArchive files;
    CHECK(!files.open(dir.path()));
    const auto text = translationAdapter()->text(files);
    CHECK(text.size() == 16);
    // Subtitles: beside their sounds, joined as the game shows them.
    CHECK(english(text, kSub, "subtitle") == "PICARD: \"ONE TWO.\"");
    CHECK(find(text, kSub, "subtitle")->font == "STELLAR.FNT");
    CHECK(find(text, "combat.dat/b.txt", "subtitle")->font == "FONTSCAN.MET");
    CHECK(find(text, "verid1.dat/verid1/sounds/c.txt", "subtitle")->font == "ACTION.FNT");
    CHECK(!find(text, "stellar.dat/sound/voices/list.txt", "subtitle"));
    CHECK(!find(text, "verid1.dat/verid1/sounds/quiet.txt", "subtitle"));
    CHECK(!find(text, "options.dat/textx.txt", "subtitle"));
    // Scans: the first of a key in a section, sections of one name one.
    CHECK(english(text, kUniverse, "Amargosa", "ShortScan") == "AMARGOSA:~A star.");
    CHECK(english(text, kUniverse, "Amargosa", "LongScan") == "Far away.");
    CHECK(english(text, kUniverse, "amargosa", "SoranScan") == "Merged section");
    CHECK(!find(text, kUniverse, "Fleet1", "DeadScanText"));
    CHECK(!find(text, kUniverse, "Amargosa", "TextureGraphic"));
    CHECK(find(text, kUniverse, "Amargosa", "ShortScan")->font == "STELLAR.FNT, scans");
    CHECK(find(text, kStates, "SetText Long Fleet3")->font == "STELLAR.FNT, scans");
    // The story's SetText: its text, a second of the same numbered.
    CHECK(english(text, kStates, "SetText Short SpaceStation") == "STATION:~Damaged.");
    CHECK(english(text, kStates, "SetText Short SpaceStation #2") == "STATION:~Damaged.");
    CHECK(english(text, kStates, "SetText Long Fleet3") == "Fleet logs.");
    // An ending text: its lines after the three of its picture, music and font.
    CHECK(english(text, kScreen, "line 4") == "Hello there.");
    CHECK(english(text, kScreen, "line 6") == "Bye.");
    CHECK(!find(text, kScreen, "line 3") && !find(text, kScreen, "line 5"));
    CHECK(find(text, kScreen, "line 4")->font == "CREDITS.FNT");
    // The credits, by record: a blank line's record has none.
    CHECK(english(text, "sgens.exe", "record 1", "heading") == "Producer");
    CHECK(english(text, "sgens.exe", "record 1", "name") == "SIMON");
    CHECK(english(text, "sgens.exe", "record 4", "name") == "BOB");
    CHECK(!find(text, "sgens.exe", "record 4", "heading") && !find(text, "sgens.exe", "record 3", "heading"));
    // A blank line's record is drawn blank, whatever it holds.
    CHECK(!find(text, "sgens.exe", "record 3", "name"));
    CHECK(find(text, "sgens.exe", "record 2", "name")->font == "CREDITS.FNT");

    const auto adapter = translationAdapter();
    CHECK(adapter->table(kSub) == "subtitles-stellar.tsv");
    CHECK(adapter->table("verid1.dat/verid1/sounds/c.txt") == "subtitles-verid1.tsv");
    CHECK(adapter->table(kUniverse) == "scans.tsv" && adapter->table(kStates) == "scans.tsv");
    CHECK(adapter->table(kScreen) == "screens.tsv" && adapter->table("sgens.exe") == "credits.tsv");
}

// A pack's lines written where the game reads them, the rest as it was.
void testFill() {
    TempDir dir;
    writeGame(dir);
    DirectoryArchive files;
    CHECK(!files.open(dir.path()));
    size_t count = 0;
    // A subtitle in Windows-1252, on one line.
    CHECK(filled(files, kSub, {{{kSub, "subtitle", ""}, "\xc3\x89t\xc3\xa9\tici\nl\xc3\xa0"}}, &count) ==
          "\xc9t\xe9 ici l\xe0\r\n");
    CHECK(count == 1);
    CHECK(filled(files, kSub, {}, &count) == "PICARD: \"ONE\r\n  TWO.\"\r\n" && count == 0);
    // Scans: the value alone.
    CHECK(filled(files, kUniverse,
                 {{{kUniverse, "Amargosa", "ShortScan"}, "AMARGOSA :~Une \xc3\xa9toile."},
                  {{kUniverse, "Amargosa", "LongScan"}, "Loin."}},
                 &count) == "[Universe]\r\nNumSuns=1\r\n\r\n[Amargosa]\r\nTextureGraphic=View\\a.bmp\r\n"
                            "ShortScan=AMARGOSA :~Une \xe9toile.\r\nshortscan=Second copy\r\n"
                            "longscan = Loin.  \r\n; ShortScan=a comment\r\n"
                            "[amargosa]\r\nSoranScan=Merged section\r\n[Fleet1]\r\nDeadScanText=\r\n");
    CHECK(count == 2);
    // The story's: the second SetText's text, its command kept.
    CHECK(filled(files, kStates, {{{kStates, "SetText Short SpaceStation #2", ""}, "STATION :~Endommag\xc3\xa9."}}) ==
          "[Start]\r\nSetText Short SpaceStation STATION:~Damaged.\r\nGotoSun Amargosa\r\n"
          "  settext Long Fleet3 Fleet logs.\r\nSetText Short SpaceStation STATION :~Endommag\xe9.\r\n"
          "SetText Short\r\n");
    // An ending text's line centred as the English was: three letters
    // longer, a space less; six longer, three less.
    CHECK(filled(files, kScreen,
                 {{{kScreen, "line 4", ""}, "Bonjour \xc3\xa0 tous."}, {{kScreen, "line 6", ""}, "Au revoir."}}) ==
          "Creditbk.bmp\r\nGOver1.wav\r\ncredits.fnt\r\n         Bonjour \xe0 tous.\r\n\r\n" + std::string(37, ' ') +
              "Au revoir.\r\n");
    // A letter Windows-1252 hasn't got is a '?'.
    CHECK(filled(files, kSub, {{{kSub, "subtitle", ""}, "\xc5\x82"}}) == "?\r\n");
    // The credits, in the program.
    const std::string exe = filled(files, "sgens.exe", {{{"sgens.exe", "record 1", "heading"}, "Producteur"}}, &count);
    std::vector<CreditRecord> records;
    CHECK(readCredits({exe.begin(), exe.end()}, records));
    CHECK(records.size() == 4 && records[0].heading == "Producteur" && records[0].name == "SIMON");
    CHECK(count == 1);
}

// `n` words of `letters` A's, a space apart.
std::string scanWords(int n, int letters) {
    std::string out;
    for (int i = 0; i < n; i++)
        out += (i ? " " : "") + std::string(size_t(letters), 'A');
    return out;
}

// The fonts' letters, a font a pack brings, and lines too long.
void testFontsAndLength() {
    TempDir dir;
    writeGame(dir);
    DirectoryArchive files;
    CHECK(!files.open(dir.path()));
    const auto adapter = translationAdapter();
    TranslationFonts fonts;
    CHECK(!adapter->letters(files, true, fonts));
    CHECK(fonts.size() == 5);
    CHECK(fonts.count("ACTION.FNT") && fonts.count("STELLAR.FNT") && fonts.count("CREDITS.FNT") &&
          fonts.count("FONTSCAN.MET"));
    CHECK(fonts["ACTION.FNT"](0xE9) && fonts["ACTION.FNT"]('e') && !fonts["ACTION.FNT"](0xF1));
    CHECK(!fonts["ACTION.FNT"](0x142)); // not in Windows-1252
    CHECK(!fonts["STELLAR.FNT"](0xE9));
    // The scanner's paragraph break is no letter its font must have.
    CHECK(fonts["STELLAR.FNT, scans"]('~') && !fonts["STELLAR.FNT"]('~'));
    CHECK(fonts["STELLAR.FNT, scans"]('A') && !fonts["STELLAR.FNT, scans"]('B'));
    // The same fonts as bitmaps, for letters made to their measure (T23),
    // in the screen's palette, so with no colours of their own; the scans'
    // the scanner's font.
    TranslationBitmapFonts bitmaps;
    CHECK(!adapter->bitmapFonts(files, bitmaps));
    CHECK(bitmaps.size() == 5 && bitmaps.count("ACTION.FNT") && bitmaps.count("STELLAR.FNT") &&
          bitmaps.count("CREDITS.FNT") && bitmaps.count("FONTSCAN.MET") && bitmaps.count("STELLAR.FNT, scans"));
    for (const auto &[name, font] : bitmaps)
        CHECK(font.letters && font.colours.empty());
    CHECK(bitmaps["ACTION.FNT"].letters && bitmaps["ACTION.FNT"].letters->glyph('e') &&
          !bitmaps["STELLAR.FNT"].letters->glyph(0xE9));

    const auto text = adapter->text(files);
    const std::string verid = "verid1.dat/verid1/sounds/c.txt";
    std::map<TranslationKey, std::string> applied = {
        {{verid, "subtitle", ""}, std::string(63, 'A')},               // 630 pixels of 630
        {{kSub, "subtitle", ""}, std::string(80, 'A')},                // 640 of 632
        {{"combat.dat/b.txt", "subtitle", ""}, std::string(111, 'A')}, // 111 letters of 110
        {{kScreen, "line 6", ""}, std::string(60, 'A')},               // 600, and 12 spaces before it
        {{kScreen, "line 4", ""}, std::string(60, 'A')},               // 600, centred from 10 spaces to none
        // The scanner wraps and scrolls: only a word wider than its 153
        // pixels is cut, 19 letters fitting and 20 not.
        {{kUniverse, "Amargosa", "ShortScan"}, scanWords(25, 19) + "~" + scanWords(3, 19)},
        {{kStates, "SetText Long Fleet3", ""}, scanWords(2, 19) + " " + std::string(20, 'A')},
    };
    const auto overlong = adapter->overlong(files, text, applied);
    auto flagged = [&](const TranslationKey &key) {
        return std::any_of(overlong.begin(), overlong.end(),
                           [&](const TranslationOverflow &o) { return o.key == key; });
    };
    CHECK(overlong.size() == 4);
    CHECK(!flagged({kUniverse, "Amargosa", "ShortScan"}));
    CHECK(flagged({kStates, "SetText Long Fleet3", ""}));
    CHECK(!flagged({verid, "subtitle", ""}));
    CHECK(flagged({kSub, "subtitle", ""}));
    CHECK(flagged({"combat.dat/b.txt", "subtitle", ""}));
    CHECK(flagged({kScreen, "line 6", ""}));
    CHECK(!flagged({kScreen, "line 4", ""}));
    for (const TranslationOverflow &o : overlong)
        if (o.key.file == kSub)
            CHECK(o.detail == "640 pixels wide, the line holds 632");
        else if (o.key.file == kStates)
            CHECK(o.detail == "a row 160 pixels wide, cut at the scanner's box, which is 153");
    applied[{verid, "subtitle", ""}] = std::string(64, 'A');
    CHECK(adapter->overlong(files, text, applied).size() == 5);
    // Combat's line holds 110 letters, every one of them.
    applied[{"combat.dat/b.txt", "subtitle", ""}] = std::string(110, 'A');
    CHECK(adapter->overlong(files, text, applied).size() == 4);

    // A pack's fonts by the game's names; nothing else of it.
    TempDir pack;
    pack.writeFile("common.dat/fonts/action.fnt", testFont());
    pack.writeFile("COMBAT.DAT/SCANNER.RAS", "x");
    pack.writeFile("options.dat/other.fnt", "x");
    pack.writeFile("stellar.dat/sound/voices/a.txt", "x");
    DirectoryArchive packFiles;
    CHECK(!packFiles.open(pack.path()));
    CHECK((adapter->packFiles(packFiles, files) ==
           std::vector<std::string>{"combat.dat/scanner.ras", "common.dat/fonts/action.fnt"}));

    // A font that can't be read: no letters checked.
    TempDir broken;
    writeGame(broken);
    broken.writeFile("OPTIONS.DAT/CREDITS.FNT", "not a font");
    DirectoryArchive brokenFiles;
    CHECK(!brokenFiles.open(broken.path()));
    CHECK(adapter->letters(brokenFiles, true, fonts));
    CHECK(adapter->bitmapFonts(brokenFiles, bitmaps));
}

// The release's files, a folder over them; the engine's hook.
void testReleaseFiles() {
    TempDir game;
    game.writeFile("SGENS.EXE", program(credits()));
    TempDir over;
    over.writeFile("STELLAR.DAT/DESIGN/UNIVERSE.INI", "[Amargosa]\r\nShortScan=A.\r\n");
    std::unique_ptr<Archive> files;
    CHECK(!releaseFiles(game.path(), {}, {}, {over.path()}, files));
    CHECK(files && files->has("SGENS.EXE") && files->has(kUniverse));
    const auto text = translationAdapter()->text(*files);
    CHECK(english(text, kUniverse, "Amargosa", "ShortScan") == "A.");
    CHECK(english(text, "sgens.exe", "record 1", "heading") == "Producer");
    CHECK(releaseFiles(game.path(), {}, {}, {game.path() / "missing"}, files));

    const MetaEngine *engine = findEngine("stgenerations");
    CHECK(engine && engine->contentSupport().translations);
}

} // namespace

static const reluva::test::Suite
    kSuite("stgenerations.unit.translation",
           {
               {"font letters", [](const std::filesystem::path &) { testFontLetters(); }},
               {"pack letters", [](const std::filesystem::path &) { testPackLetters(); }},
               {"met letters", [](const std::filesystem::path &) { testMetLetters(); }},
               {"credits", [](const std::filesystem::path &) { testCredits(); }},
               {"text", [](const std::filesystem::path &) { testText(); }},
               {"fill", [](const std::filesystem::path &) { testFill(); }},
               {"fonts and length", [](const std::filesystem::path &) { testFontsAndLength(); }},
               {"release files", [](const std::filesystem::path &) { testReleaseFiles(); }},
           });
