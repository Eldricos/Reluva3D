// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Birth of the Federation's unit tests: mods' and translations' files loose
// over stbof.res, lexicon.dic's entries taken and written back, the fonts'
// added letters, and a pack's lexicon.dic written over the game's.

#include "common/zip.h"
#include "engines/botf/formats/font.h"
#include "engines/botf/formats/lexicon.h"
#include "engines/botf/game_files.h"
#include "engines/botf/translation.h"

#include "tests/engines/botf/unit/helpers.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::botf;
using namespace reluva::botf::test;

namespace {

namespace stdfs = std::filesystem;

std::string asText(const Bytes &b) {
    return std::string(b.begin(), b.end());
}

void testLooseMembers(const stdfs::path &dir) {
    const stdfs::path game = dir / "game";
    const stdfs::path mod = dir / "mod";
    writeFile(game / "stbof.res", reluva::test::buildZip({{"a.tga", {'g', 'a'}, {}}, {"b.tga", {'g', 'b'}, {}}}));
    writeFile(mod / "A.TGA", {'m', 'a'});
    writeFile(mod / "new.tga", {'m', 'n'});
    writeFile(mod / "sub" / "b.tga", {'m', 'b'});
    const GameFiles files(game, {{mod, {}}});
    ZipArchive zip;
    CHECK(!zip.open(game / "stbof.res"));
    StbofArchive archive(zip, files);
    std::vector<stdfs::path> told;
    archive.watch([&](const stdfs::path &p) { told.push_back(p); });
    Bytes out;
    // The mod's loose member in place of the archive's, whatever its case;
    // one in a folder of the mod isn't a member.
    CHECK(!archive.read("a.tga", out) && asText(out) == "ma");
    CHECK(!archive.read("b.tga", out) && asText(out) == "gb");
    CHECK(!archive.read("new.tga", out) && asText(out) == "mn" && archive.has("NEW.TGA"));
    CHECK(told.size() == 2);
    CHECK(!files.findMember("sub/b.tga") && !files.findMember("sub\\b.tga") && !files.findMember("stbof.res"));
    // Hidden by a per-resource choice: the archive's again.
    const GameFiles hiding(game, {{mod, {"a.tga"}}});
    StbofArchive hidden(zip, hiding);
    CHECK(!hidden.read("a.tga", out) && asText(out) == "ga");
}

void testLexicon() {
    const auto adapter = translationAdapter();
    MemoryArchive files;
    files.files["lexicon.dic"] = makeLexicon({"Accept", "", "\xC9tat"});
    const std::vector<TranslatableText> text = adapter->text(files);
    CHECK(text.size() == 2);
    CHECK(text[0].key.file == "lexicon.dic" && text[0].key.key == "0" && text[0].english == "Accept");
    CHECK(text[1].key.key == "2" && text[1].english == "\xC3\x89tat" && text[1].font == kScreensFont);
    CHECK(adapter->table("lexicon.dic") == "lexicon.tsv");

    // A line written back in the code page, the others as they were, the
    // table laid out as the game's.
    Bytes out;
    size_t filled = 0;
    CHECK(!adapter->fill("lexicon.dic", files.files["lexicon.dic"], {{{"lexicon.dic", "0", ""}, "Accept\xC3\xA9"}}, out,
                         &filled));
    CHECK(filled == 1);
    CHECK(out == makeLexicon({"Accept\xE9", "", "\xC9tat"}));
    Lexicon lexicon;
    CHECK(!lexicon.load(out) && lexicon.size() == 3 && lexicon[0] == "Accept\xC3\xA9");
    // In Windows-1251, as the engine reads a Cyrillic pack's.
    CHECK(!lexicon.load(makeLexicon({"\xC4\xE0"}), text::CodePage::kWindows1251) && lexicon[0] == "\xD0\x94\xD0\xB0");
    CHECK(adapter->fill("lexicon.dic", Bytes(3, 0), {}, out, &filled));
}

void testAddedLetters() {
    Font font;
    CHECK(!font.load(makeFont(8)));
    const auto own = font.letters();
    CHECK(own->has('A') && own->has(' ') && !own->has(0x416));
    CHECK(own->glyph(' ')->width == font.spaceAdvance() - 1);
    CHECK(font.hasSmallLetters());

    // A letter added: drawn, measured and kept as typed; one it has is left.
    const BitmapGlyph zhe{3, font.glyphHeight(), std::vector<uint8_t>(size_t(3 * font.glyphHeight()), 255)};
    const Font::Glyph before = *font.glyph(U'A');
    font.addLetters({{U'Ж', zhe}, {U'A', zhe}});
    const Font::Glyph *added = font.glyph(U'Ж');
    CHECK(added && added->w == 3 && added->advance == 4 && added->h == font.glyphHeight());
    CHECK(font.glyph(U'A')->x == before.x && font.glyph(U'A')->w == before.w);
    CHECK(font.measure("\xD0\x96") == 4);
    Surface s;
    s.create(20, 10, PixelFormat::kRGBA32);
    CHECK(font.draw(s, 0, 0, "\xD0\x96") == 4);
    CHECK(s.row(1)[3] != 0 && s.row(1)[size_t(2) * 4 + 3] != 0 && s.row(1)[size_t(3) * 4 + 3] == 0);
}

// A layout of one text box: its widget `w` by `h`, the text's room the same.
Bytes textBoxLayout(uint32_t id, uint32_t w, uint32_t h) {
    Bytes f;
    put32(f, 2);
    putWidget(f, 1, 1, 0, 0, 800, 600, "none");
    putWindowCounts(f, {{14, 1}});
    putWidget(f, 14, id, 10, 10, w, h, "none");
    for (const uint32_t v : {0U, 0U, w, h})
        put32(f, v);
    putFont(f, 255, 255, 255, "human16.fnt");
    return f;
}

void testOverlong() {
    const auto adapter = translationAdapter();
    MemoryArchive files;
    files.files["human16.fnt"] = makeFont(16);
    Font font;
    CHECK(!font.load(files.files["human16.fnt"]));
    // Options' title, one line: as wide as its box fits, a letter more doesn't.
    std::string fits;
    while (font.measure(fits + "A") <= 60)
        fits += "A";
    files.files["options.wdf"] = textBoxLayout(8122, uint32_t(font.measure(fits)), 20);
    const TranslationKey title{"lexicon.dic", std::to_string(lex::kVolumeControl), ""};
    CHECK(adapter->overlong(files, {}, {{title, fits}}).empty());
    const auto wide = adapter->overlong(files, {}, {{title, fits + "A"}});
    CHECK(wide.size() == 1 && wide[0].key == title &&
          wide[0].detail.find(" pixels wide in options.wdf's box 8122, which has ") != std::string::npos);
    // A letter Windows-1252 hasn't got is measured as the '?' fill gives
    // the game, not as a letter the font lacks (its space): here a font
    // whose space, its third byte, is narrower than its '?'.
    Bytes narrow = files.files["human16.fnt"];
    narrow[2] = 2;
    Font narrowFont;
    CHECK(!narrowFont.load(narrow));
    const int question = narrowFont.measure("AA?");
    CHECK(narrowFont.measure("AA ") < question);
    files.files["human16.fnt"] = narrow;
    files.files["options.wdf"] = textBoxLayout(8122, uint32_t(question - 1), 20);
    CHECK(adapter->overlong(files, {}, {{title, "AA "}}).empty());
    const auto lost = adapter->overlong(files, {}, {{title, "AA\xC5\x82"}});
    CHECK(lost.size() == 1 && lost[0].detail.starts_with(std::to_string(question) + " pixels wide"));
    files.files["options.wdf"] = textBoxLayout(8122, uint32_t(question), 20);
    CHECK(adapter->overlong(files, {}, {{title, "AA\xC5\x82"}}).empty());
    files.files["human16.fnt"] = makeFont(16);
    // The empire's description wraps, cut at its box's height: two rows of 16
    // with the 2 between them, so a third line is too many.
    const uint32_t rows2 = uint32_t(1 + font.glyphHeight() + font.lineHeight() + 2);
    // A word fits with the space after it (Font::wrap).
    files.files["emppick.wdf"] = textBoxLayout(9112, uint32_t(font.measure("AAA AAA ")), rows2);
    const TranslationKey description{"lexicon.dic", "270", ""};
    CHECK(adapter->overlong(files, {}, {{description, "AAA AAA AAA AAA"}}).empty());
    const auto tall = adapter->overlong(files, {}, {{description, "AAA AAA AAA AAA AAA"}});
    CHECK(tall.size() == 1 && tall[0].detail.find("3 lines in emppick.wdf's box 9112, which holds 2") == 0);
    // A level after its number; a level not in the lexicon's table isn't told.
    files.files["gmesetup.wdf"] = textBoxLayout(9224, uint32_t(font.measure("1 AA")), 20);
    const TranslationKey beginning{"lexicon.dic", std::to_string(lex::kBeginning), ""};
    CHECK(adapter->overlong(files, {}, {{beginning, "AA"}}).empty());
    CHECK(adapter->overlong(files, {}, {{beginning, "AAA"}}).size() == 1);
    CHECK(adapter->overlong(files, {}, {{{"lexicon.dic", "5", ""}, std::string(80, 'A')}}).empty());

    // Save Game's description: "Ferengi 0 Medium Ring Galaxy" at its
    // widest, against its field's width and the save's 50 letters; each
    // entry the pack gave it told, the English ones not.
    const std::vector<TranslatableText> english = {{{"lexicon.dic", std::to_string(lex::kFerengi), ""}, "AAAAAAA", {}},
                                                   {{"lexicon.dic", std::to_string(lex::kMedium), ""}, "AAAAAA", {}},
                                                   {{"lexicon.dic", std::to_string(lex::kRing), ""}, "AAAA", {}},
                                                   {{"lexicon.dic", std::to_string(lex::kGalaxy), ""}, "AAAAAA", {}}};
    const TranslationKey ferengi{"lexicon.dic", std::to_string(lex::kFerengi), ""};
    const std::string shown = "AAAAAAA 0 AAAAAA AAAA AAAAAA";
    files.files["loadsave.wdf"] = textBoxLayout(9530, uint32_t(font.measure(shown)), 20);
    CHECK(adapter->overlong(files, english, {{ferengi, "AAAAAAA"}}).empty());
    const auto saved = adapter->overlong(files, english, {{ferengi, "AAAAAAAA"}});
    CHECK(saved.size() == 1 && saved[0].key == ferengi &&
          saved[0].detail == std::to_string(font.measure(shown + "A")) +
                                 " pixels wide in a saved game's description, which has " +
                                 std::to_string(font.measure(shown)) + ", as \"AAAAAAAA 0 AAAAAA AAAA AAAAAA\"");
    files.files["loadsave.wdf"] = textBoxLayout(9530, 10000, 20);
    // 50 letters fit: 29 of the empire's and 21 of the rest.
    CHECK(adapter->overlong(files, english, {{ferengi, std::string(29, 'A')}}).empty());
    const auto letters = adapter->overlong(files, english, {{ferengi, std::string(30, 'A')}});
    CHECK(letters.size() == 1 &&
          letters[0].detail.starts_with("51 letters in a saved game's description, which keeps 50"));
    // Its words measured as given too: a letter Windows-1252 hasn't got as '?'.
    files.files["human16.fnt"] = narrow;
    const std::string asked = "AAAAAA? 0 AAAAAA AAAA AAAAAA";
    files.files["loadsave.wdf"] = textBoxLayout(9530, uint32_t(narrowFont.measure(asked) - 1), 20);
    const auto lostSaved = adapter->overlong(files, english, {{ferengi, "AAAAAA\xC5\x82"}});
    CHECK(lostSaved.size() == 1 && lostSaved[0].detail.starts_with(std::to_string(narrowFont.measure(asked)) +
                                                                   " pixels wide in a saved game's description"));
}

void testTranslateFiles(const stdfs::path &dir) {
    const stdfs::path game = dir / "game";
    writeFile(game / "stbof.res", reluva::test::buildZip({{"lexicon.dic", makeLexicon({"Accept", "Cancel"}), {}},
                                                          {"human15.fnt", makeFont(16), {}}}));
    const stdfs::path pack = dir / "pack";
    const std::string ini = "[mod]\nschema = 1\nid = botf-fr\nname = French\nversion = 1\ntype = translation\n\n"
                            "[compatibility]\nengine = botf\ngame = botf\n\n[translation]\nlanguage = fr\n";
    writeFile(pack / "reluva.mod.ini", Bytes(ini.begin(), ini.end()));
    const std::string table = "file\tkey\tcolumn\tenglish\ttranslation\n"
                              "lexicon.dic\t0\t\tAccept\tAccepter\n"
                              "lexicon.dic\t1\t\tCancel\t\n";
    writeFile(pack / "lexicon.tsv", Bytes(table.begin(), table.end()));

    // Without a pack: nothing written, no layer.
    std::vector<ContentFolderLayer> layers;
    TranslatedLetters letters;
    const stdfs::path folder = dir / "translated";
    CHECK(!translateFiles(game, layers, nullptr, {}, folder, letters));
    CHECK(layers.empty() && !letters.translated && !stdfs::exists(folder));

    std::vector<std::string> log;
    CHECK(!translateFiles(game, layers, nullptr, pack, folder, letters, &log));
    CHECK(letters.translated && letters.codePage == text::CodePage::kWindows1252 && !letters.made);
    CHECK(layers.size() == 1 && layers[0].folder == folder && !log.empty());
    const GameFiles files(game, layers);
    ZipArchive zip;
    CHECK(!zip.open(game / "stbof.res"));
    const StbofArchive archive(zip, files);
    Bytes bytes;
    Lexicon lexicon;
    CHECK(!archive.read("lexicon.dic", bytes) && !lexicon.load(bytes));
    CHECK(lexicon.size() == 2 && lexicon[0] == "Accepter" && lexicon[1] == "Cancel");
}

} // namespace

static const reluva::test::Suite kSuite("botf.unit.translation",
                                        {
                                            {"loose members", testLooseMembers},
                                            {"lexicon", [](const stdfs::path &) { testLexicon(); }},
                                            {"added letters", [](const stdfs::path &) { testAddedLetters(); }},
                                            {"too long", [](const stdfs::path &) { testOverlong(); }},
                                            {"translate files", testTranslateFiles},
                                        });
