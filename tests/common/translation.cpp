// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Translation packs (docs/common/translation.md): the kind of mod, its
// tables, and the check against the game's own text and fonts.
//
//   reluva-tests common.unit.translation

#include "common/translation.h"
#include "common/mod_catalog.h"
#include "common/mod_directory_archive.h"

#include "tests/support/content_fixture.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::test;

namespace {

const std::string kHeadings = "file\tkey\tcolumn\tenglish\ttranslation\n";

void testLanguage(const std::filesystem::path &) {
    for (const auto *tag : {"fr", "deu", "pt-br", "sr-latn", "es-419", "de-ch-1901"})
        CHECK(validTranslationLanguage(tag));
    for (const auto *tag :
         {"", "f", "fren", "FR", "pt_br", "pt-", "-fr", "fr-b", "fr-abcdefghi", "1a", "fr-a-b-c-d", "fr--br", "fr br"})
        CHECK(!validTranslationLanguage(tag));
}

void testTable(const std::filesystem::path &) {
    std::vector<TranslationLine> lines;
    const std::string text = "\xef\xbb\xbf"
                             "File\tKey\tColumn\tEnglish\tTranslation\r\n"
                             "# a comment\r\n"
                             "\r\n"
                             "Text\\Dialogue\\Act1.txt\tline 7\tLine\tHello,\\tyou\\nthere\tBonjour \\\\ vous\r\n"
                             "text/items.txt\tknife\t\tA knife\t\n";
    CHECK(succeeded(parseTranslationTable(text, "fr.tsv", lines)));
    CHECK(lines.size() == 2);
    if (lines.size() != 2)
        return;
    CHECK(lines[0].key.file == "text/dialogue/act1.txt" && lines[0].key.key == "line 7" &&
          lines[0].key.column == "Line");
    CHECK(lines[0].english == "Hello,\tyou\nthere" && lines[0].translation == "Bonjour \\ vous");
    CHECK(lines[0].table == "fr.tsv" && lines[0].line == 4 && lines[1].line == 5);
    CHECK(lines[1].key.column.empty() && lines[1].translation.empty());
    // Written out and read back, it's the same.
    std::vector<TranslationLine> again;
    CHECK(succeeded(parseTranslationTable(formatTranslationTable(lines), "fr.tsv", again)));
    CHECK(again.size() == 2 && again[0].key == lines[0].key && again[0].english == lines[0].english &&
          again[0].translation == lines[0].translation && again[1].key == lines[1].key);
    // What isn't a table: nothing kept from it.
    const auto row = [](const std::string &cells) { return kHeadings + cells + "\n"; };
    for (const auto &bad : {std::string(), std::string("# only a comment\n"), std::string("file\tkey\n"),
                            std::string("file\tkey\tcolumn\tenglish\ttext\n"), row("a.txt\tk\tc\te"),
                            row("a.txt\tk\tc\te\tt\textra"), row("\tk\tc\te\tt"), row("a.txt\t\tc\te\tt"),
                            row("a.txt\tk\tc\te\\x\tt"), row("a.txt\tk\tc\te\tt\\"), row("a.txt\tk\tc\te\xc3\tt"),
                            row("a.txt\tk\tc\te\rx\tt"), kHeadings + std::string("a.txt\tk\tc\te\0t", 13) + "\n"}) {
        std::vector<TranslationLine> kept = lines;
        CHECK(!succeeded(parseTranslationTable(bad, "bad.tsv", kept)));
        CHECK(kept == lines);
    }
    std::vector<TranslationLine> big;
    CHECK(!succeeded(parseTranslationTable(std::string(kTranslationTableBytes + 1, '#'), "big.tsv", big)));
}

void testPack(const std::filesystem::path &tmp) {
    const auto root = tmp / "pack";
    writeFile(root / "reluva.mod.ini", "[mod]\nschema=1\n");
    writeFile(root / "readme.txt", "not a table");
    writeFile(root / "b.tsv", kHeadings + "text/a.txt\tk2\tLine\tTwo\tDeux\n");
    writeFile(root / "Sub" / "A.TSV", kHeadings + "text/a.txt\tk1\tLine\tOne\tUn\n");
    ModDirectoryArchive pack;
    CHECK(succeeded(pack.open(root)));
    std::vector<TranslationLine> lines;
    CHECK(succeeded(readTranslationPack(pack, lines)));
    // In the order of the tables' names, whatever the folder lists first.
    CHECK(lines.size() == 2 && lines[0].key.key == "k2" && lines[1].key.key == "k1" && lines[1].table == "Sub/A.TSV");
    // The same text in two lines: which is meant can't be told.
    writeFile(root / "c.tsv", kHeadings + "TEXT/A.TXT\tk1\tLine\tOne\tUne\n");
    ModDirectoryArchive twice;
    CHECK(succeeded(twice.open(root)));
    std::vector<TranslationLine> kept = lines;
    const Error duplicate = readTranslationPack(twice, kept);
    CHECK(!succeeded(duplicate) && kept == lines);
    CHECK(duplicate.message.find("c.tsv, line 2") != std::string::npos &&
          duplicate.message.find("Sub/A.TSV, line 2") != std::string::npos);
    // A broken table, or none at all.
    writeFile(root / "c.tsv", kHeadings + "a.txt\tk\n");
    ModDirectoryArchive broken;
    CHECK(succeeded(broken.open(root)));
    CHECK(!succeeded(readTranslationPack(broken, kept)));
    const auto empty = tmp / "empty";
    writeFile(empty / "readme.txt", "no tables");
    ModDirectoryArchive none;
    CHECK(succeeded(none.open(empty)));
    CHECK(!succeeded(readTranslationPack(none, kept)));
}

TranslationLine line(const std::string &key, const std::string &english, const std::string &translation) {
    return {{"text/a.txt", key, "Line"}, english, translation, "fr.tsv", 0};
}

void testCheck(const std::filesystem::path &) {
    const std::vector<TranslatableText> game = {
        {{"text/a.txt", "hello", "Line"}, "Hello", "calisto"},   {{"text/a.txt", "bye", "Line"}, "Goodbye", "calisto"},
        {{"text/a.txt", "knife", "Line"}, "A knife", "arial"},   {{"text/a.txt", "fork", "Line"}, "A fork", ""},
        {{"text/a.txt", "spoon", "Line"}, "A spoon", "calisto"},
    };
    const std::vector<TranslationLine> pack = {
        line("hello", "Hello", "Bonjour, ça va\n?"),
        line("bye", "Good bye", "Au revoir"),    // the game's English has changed since
        line("knife", "A knife", "Nóż łyżka ż"), // in letters Arial here hasn't
        line("fork", "A fork", "Une fourchette"),
        line("spoon", "A spoon", ""),
        line("cup", "A cup", "Une tasse"), // not the game's
    };
    // Calisto here has ASCII and Latin-1; Arial only ASCII.
    const TranslationFonts fonts = {
        {"calisto", [](uint32_t c) { return c < 0x100; }},
        {"arial", [](uint32_t c) { return c < 0x80; }},
    };
    const auto check = checkTranslation(pack, game, fonts);
    using Key = TranslationKey;
    const auto key = [](const std::string &k) { return Key{"text/a.txt", k, "Line"}; };
    CHECK(check.applied.size() == 3 && check.applied.at(key("hello")) == "Bonjour, ça va\n?" &&
          check.applied.at(key("knife")) == "Nóż łyżka ż" && check.applied.at(key("fork")) == "Une fourchette");
    CHECK(check.outOfDate == std::vector<Key>{key("bye")});
    CHECK(check.unknown == std::vector<Key>{key("cup")});
    CHECK((check.untranslated == std::vector<Key>{key("bye"), key("spoon")}));
    // Each missing letter once, in the order it's first used; the line end isn't one.
    CHECK(check.missingLetters.size() == 1);
    if (check.missingLetters.size() == 1)
        CHECK(check.missingLetters[0].first == key("knife") && check.missingLetters[0].second == U"óżł");
    // No fonts given: nothing said about letters.
    CHECK(checkTranslation(pack, game).missingLetters.empty());
}

void testManifest(const std::filesystem::path &tmp) {
    const auto root = tmp / "mods";
    const auto manifest = [&](const std::string &text) {
        writeFile(root / "French" / "reluva.mod.ini", "[mod]\nschema=1\nid=french\n" + text);
    };
    writeFile(root / "Overlay" / "reluva.mod.ini", "[mod]\nschema=1\nid=overlay\n");
    manifest("type=translation\n[compatibility]\nengine=awe\ngame=motoe\n[translation]\nlanguage=PT-BR\n");
    std::vector<ModInfo> mods;
    CHECK(succeeded(discoverMods(root, mods)));
    const auto french = std::find_if(mods.begin(), mods.end(), [](const ModInfo &m) { return m.id == "french"; });
    CHECK(french != mods.end());
    if (french == mods.end())
        return;
    CHECK(french->kind == ContentKind::kTranslation && french->translationLanguage == "pt-br");
    // In a game's catalogue it's no trouble; enabled as a mod it is.
    CHECK(succeeded(validateMods(mods, {"overlay"}, "awe", "motoe")));
    CHECK(!succeeded(validateMods(mods, {"overlay", "french"}, "awe", "motoe")));
    // A translation names its game and language; nothing else names a language.
    for (const auto *bad : {"type=translation\n[compatibility]\nengine=awe\n[translation]\nlanguage=fr\n",
                            "type=translation\n[compatibility]\nengine=awe\ngame=motoe\n",
                            "type=translation\n[compatibility]\nengine=awe\ngame=motoe\n[translation]\nlanguage=f\n",
                            "[compatibility]\nengine=awe\ngame=motoe\n[translation]\nlanguage=fr\n"}) {
        manifest(bad);
        std::vector<ModInfo> refused;
        CHECK(!succeeded(discoverMods(root, refused)));
    }
}

} // namespace

// Every letter accented, the rest as it was, between brackets and a
// third longer.
void testMadeUp(const std::filesystem::path &) {
    CHECK(madeUpTranslation("Monsieur Poirot!") == "[Mőńśíëůř Pőířőť!~~~~~]");
    CHECK(madeUpTranslation("Az, 1:15 (é)") == "[Åż, 1:15 (é)~~~~]");
    CHECK(madeUpTranslation("") == "[~]");
    std::string all;
    for (char c = 'a'; c <= 'z'; c++)
        all += c;
    for (char c = 'A'; c <= 'Z'; c++)
        all += c;
    CHECK(madeUpTranslation(all) ==
          "[ábčďëfğhíjķłmńőpqřśťůvŵxýżÅBÇĎËFĞHÏJKŁMÑÖPQŘŠŤÜVWXŸŽ" + std::string(17, '~') + "]");
}

static const reluva::test::Suite kSuite("common.unit.translation", {
                                                                       {"language", testLanguage},
                                                                       {"table", testTable},
                                                                       {"pack", testPack},
                                                                       {"check", testCheck},
                                                                       {"manifest", testManifest},
                                                                       {"made up", testMadeUp},
                                                                   });
