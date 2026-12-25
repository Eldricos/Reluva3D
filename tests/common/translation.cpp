// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Translation packs (docs/common/translation.md): the kind of mod, its
// tables, and the check against the game's own text and fonts.
//
//   reluva-tests common.unit.translation

#include "common/translation.h"
#include "common/archive.h"
#include "common/translation_files.h"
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

// An engine's adapter, made up: a file's lines keyed by their number, a
// translation written over its line; a font of ASCII.
class LineAdapter : public TranslationAdapter {
public:
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        std::vector<uint8_t> bytes;
        if (files.read("lines.txt", bytes))
            return out;
        size_t n = 0;
        for (const std::string &line : linesOf(bytes))
            out.push_back({{"lines.txt", std::to_string(++n), ""}, line, "plain"});
        return out;
    }
    std::string table(std::string_view file) const override { return "from-" + std::string(file) + ".tsv"; }
    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        fills++;
        std::string text;
        size_t n = 0;
        for (const std::string &line : linesOf(bytes)) {
            const auto it = applied.find({std::string(file), std::to_string(++n), ""});
            text += (it == applied.end() ? line : it->second) + "\n";
            if (it != applied.end() && filled)
                ++*filled;
        }
        out.assign(text.begin(), text.end());
        return Error::success();
    }
    std::vector<std::string> packFiles(const Archive &pack, const Archive &game) const override {
        std::vector<std::string> out;
        if (pack.has("font.fnt") && game.has("font.fnt"))
            out.emplace_back("font.fnt");
        return out;
    }
    Error letters(const Archive &, bool, TranslationFonts &out) const override {
        out = {{"plain", [](uint32_t c) { return c < 0x80; }}};
        return Error::success();
    }
    mutable int fills = 0;

private:
    static std::vector<std::string> linesOf(const std::vector<uint8_t> &bytes) {
        std::vector<std::string> out;
        std::string line;
        for (const uint8_t b : bytes)
            if (b == '\n') {
                out.push_back(line);
                line.clear();
            } else {
                line += char(b);
            }
        return out;
    }
};

std::string readText(const Archive &files, const std::string &name) {
    std::vector<uint8_t> bytes;
    CHECK(succeeded(files.read(name, bytes)));
    return {bytes.begin(), bytes.end()};
}

std::unique_ptr<Archive> gameFiles(const std::filesystem::path &folder) {
    auto files = std::make_unique<DirectoryArchive>();
    CHECK(succeeded(files->open(folder)));
    return files;
}

// Any engine's files with a pack over them, its adapter writing the lines
// in: each file once, however often the game reads it, and the pack's
// font for the game's.
void testFiles(const std::filesystem::path &tmp) {
    writeFile(tmp / "game" / "lines.txt", "One\nTwo\nThree\n");
    writeFile(tmp / "game" / "other.txt", "as it is");
    writeFile(tmp / "game" / "font.fnt", "the game's");
    writeFile(tmp / "pack" / "reluva.mod.ini", "[mod]\nschema=1\n");
    writeFile(tmp / "pack" / "font.fnt", "the pack's");
    // Two to show, one out of date and one for a line the game hasn't got.
    writeFile(tmp / "pack" / "lines.tsv", kHeadings + "lines.txt\t1\t\tOne\tUn\nlines.txt\t2\t\tTwo!\tDeux\n"
                                                      "lines.txt\t3\t\tThree\tTroïs\nlines.txt\t9\t\tNine\tNeuf\n");
    const auto adapter = std::make_shared<LineAdapter>();
    auto files = gameFiles(tmp / "game");
    const auto game = adapter->text(*files);
    CHECK(game.size() == 3);
    const auto exported = exportTranslation(*adapter, game, {});
    CHECK(exported.size() == 3 && exported[0].table == "from-lines.txt.tsv" && exported[2].english == "Three" &&
          exported[2].translation.empty());

    std::vector<std::string> log;
    CHECK(succeeded(applyTranslationFolder(adapter, tmp / "pack", "Test (fr)", files, &log)));
    CHECK((log == std::vector<std::string>{
                      "Translation: Test (fr), 2 of the game's 3 lines shown",
                      "Translation: 1 lines out of date, shown in English (the game's text changed since)",
                      "Translation: 1 lines for text the game doesn't have, left out",
                      "Translation: its font.fnt in place of the game's"}));
    CHECK(readText(*files, "LINES.TXT") == "Un\nTwo\nTroïs\n");
    CHECK(readText(*files, "lines.txt") == "Un\nTwo\nTroïs\n");
    CHECK(adapter->fills == 1);
    CHECK(readText(*files, "other.txt") == "as it is" && readText(*files, "font.fnt") == "the pack's");
    CHECK(files->describe().ends_with(", translated"));

    // The launcher's progress: ï isn't in the font.
    TranslationProgress progress;
    CHECK(succeeded(translationProgress(adapter, gameFiles(tmp / "game"), tmp / "pack", progress)));
    CHECK(progress.lines == 3 && progress.translated == 2 && progress.outOfDate == 1 && progress.unknown == 1 &&
          progress.missingLetters == 1);
    // No pack there: an error, the files left as they were.
    auto plain = gameFiles(tmp / "game");
    CHECK(!succeeded(applyTranslationFolder(adapter, tmp / "none", "None", plain, nullptr)));
    CHECK(plain && readText(*plain, "lines.txt") == "One\nTwo\nThree\n");
}

} // namespace

// Every letter accented, the rest as it was, between brackets and a
// third longer.
void testMadeUp(const std::filesystem::path &) {
    CHECK(madeUpTranslation("Monsieur Poirot!") == "[Mőńśíëůř Pőířőť!~~~~~]");
    CHECK(madeUpTranslation("Az, 1:15 (é)") == "[Åż, 1:15 (é)~~~~]");
    CHECK(madeUpTranslation("") == "[~]");
    // A printf conversion kept as it is, and not counted as letters; Windows' %S too.
    CHECK(madeUpTranslation("Load %s, %-3d at 50%%; %S") == "[Łőáď %s, %-3d áť 50%%; %S~~~~~]");
    CHECK(madeUpTranslation("a%") == "[á%~]");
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
                                                                       {"files", testFiles},
                                                                   });
