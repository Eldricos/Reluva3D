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
                                            {"translate files", testTranslateFiles},
                                        });
