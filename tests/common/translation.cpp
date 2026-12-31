// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Translation packs (docs/common/translation.md): the kind of mod, its
// tables, and the check against the game's own text and fonts.
//
//   reluva-tests common.unit.translation

#include "common/translation.h"
#include "common/archive.h"
#include "common/help_translation.h"
#include "common/own_text.h"
#include "common/translation_files.h"
#include "common/mod_catalog.h"
#include "common/mod_directory_archive.h"
#include "common/subtitles.h"
#include "common/text.h"

#include "tests/support/content_fixture.h"

#include <algorithm>
#include <set>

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

// A pack's script from its language (T22): its script subtag first, then
// the language's own.
void testScript(const std::filesystem::path &) {
    for (const auto *tag : {"fr", "pt-br", "de-ch-1901", "en", "sr-latn", "ru-latn", "qps", "ja"})
        CHECK(translationScript(tag) == TranslationScript::kLatin);
    for (const auto *tag : {"ru", "uk", "bg", "be", "mk", "sr", "sr-cyrl-rs", "kk", "qps-cyrl", "az-cyrl"})
        CHECK(translationScript(tag) == TranslationScript::kCyrillic);
    for (const auto *tag : {"el", "el-gr", "qps-grek", "grc-grek"})
        CHECK(translationScript(tag) == TranslationScript::kGreek);
    // The subtag is a whole one: "sr-latnx" isn't Latin's.
    CHECK(translationScript("sr-latnx") == TranslationScript::kCyrillic);
    CHECK(translationCodePage(TranslationScript::kLatin) == text::CodePage::kWindows1252);
    CHECK(translationCodePage(TranslationScript::kCyrillic) == text::CodePage::kWindows1251);
    CHECK(translationCodePage(TranslationScript::kGreek) == text::CodePage::kWindows1253);
    CHECK(std::string(translationScriptName(TranslationScript::kGreek)) == "Greek");
}

// A Latin pack's code page by its language (T34): Windows-1250 for
// Central Europe's, Romanian's and Serbian's in Latin among them.
void testLanguageCodePage(const std::filesystem::path &) {
    using text::CodePage;
    for (const auto *tag : {"cs", "sk", "pl", "hu", "sl", "hr", "bs", "ro", "sr-latn", "hsb", "pl-pl", "qps-ce"})
        CHECK(translationCodePage(tag) == CodePage::kWindows1250);
    for (const auto *tag : {"fr", "de", "sq", "en", "cy", "qps", "qps-cex", "srx"})
        CHECK(translationCodePage(tag) == CodePage::kWindows1252);
    CHECK(translationCodePage("sr") == CodePage::kWindows1251);
    CHECK(translationCodePage("hr-cyrl") == CodePage::kWindows1251);
    CHECK(translationCodePage("qps-grek") == CodePage::kWindows1253);
    CHECK(std::string(translationLettersName("cs")) == "Central European Latin");
    CHECK(std::string(translationLettersName("fr")) == "Latin");
    CHECK(std::string(translationLettersName("ru")) == "Cyrillic");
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
    // A code page: what it hasn't got is missing in every line, a font known or not.
    const auto paged = checkTranslation(pack, game, {}, text::CodePage::kWindows1252);
    CHECK(paged.missingLetters.size() == 1 && paged.missingLetters[0].second == U"żł");
    const auto cyrillic = checkTranslation(pack, game, fonts, text::CodePage::kWindows1251);
    // ç: Calisto has it, Windows-1251 hasn't; the fork's line, in ASCII, has all.
    CHECK(cyrillic.missingLetters.size() == 2);
    if (cyrillic.missingLetters.size() == 2)
        CHECK(cyrillic.missingLetters[0].second == U"ç" && cyrillic.missingLetters[1].second == U"óżł");

    // A table keeps no CR: the game's CR LF is its English still.
    const std::vector<TranslatableText> lines = {{{"text/a.txt", "two", "Line"}, "One\r\nTwo", ""}};
    const auto crlf = checkTranslation({line("two", "One\nTwo", "Un\nDeux")}, lines);
    CHECK(crlf.outOfDate.empty() && crlf.applied.size() == 1);
    CHECK(checkTranslation({line("two", "One\nThree", "Un\nDeux")}, lines).outOfDate.size() == 1);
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
        ++*fills;
        *filledIn = codePage();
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
    // Two spoken lines, where the game has its voices: one with no words on file.
    std::vector<SubtitleLine> subtitles(const Archive &files) const override {
        if (!files.has("voices.txt"))
            return {};
        SubtitleLine said;
        said.sound = "voices/one";
        said.english = "One";
        SubtitleLine unsaid;
        unsaid.sound = "voices/two";
        return {said, unsaid};
    }
    // Shared with its copies (forScript).
    std::shared_ptr<int> fills = std::make_shared<int>(0);
    std::shared_ptr<text::CodePage> filledIn = std::make_shared<text::CodePage>(text::CodePage::kAscii);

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

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<LineAdapter>(*this); }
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
    CHECK(*adapter->fills == 1 && *adapter->filledIn == text::CodePage::kWindows1252);
    CHECK(readText(*files, "other.txt") == "as it is" && readText(*files, "font.fnt") == "the pack's");
    CHECK(files->describe().ends_with(", translated"));

    // A pack its manifest says is Russian: the adapter fills in Windows-1251.
    writeFile(tmp / "ru" / "reluva.mod.ini", "[mod]\nschema = 1\nid = test-ru\ntype = translation\n"
                                             "[compatibility]\nengine = test\ngame = test\n"
                                             "[translation]\nlanguage = ru\n");
    writeFile(tmp / "ru" / "lines.tsv", kHeadings + "lines.txt\t1\t\tOne\tТест\nlines.txt\t2\t\tTwo\tTést\n");
    TranslationPack read;
    CHECK(succeeded(readTranslationFolder(tmp / "ru", read)) && read.language == "ru");
    auto russian = gameFiles(tmp / "game");
    log.clear();
    CHECK(succeeded(applyTranslationFolder(adapter, tmp / "ru", "Test (ru)", russian, &log)));
    CHECK((log == std::vector<std::string>{"Translation: Test (ru), 2 of the game's 3 lines shown",
                                           "Translation: in Cyrillic, given to the game in Windows-1251",
                                           "Translation: 1 lines with letters Windows-1251 hasn't got, shown as ?"}));
    // Its own font is read in its code page; the game's in Windows-1252 (T23).
    const auto gameAgain = gameFiles(tmp / "game");
    CHECK(adapter->forPack(read, *gameAgain)->fontCodePage("font.fnt") == text::CodePage::kWindows1252);
    writeFile(tmp / "ru" / "font.fnt", "the pack's");
    CHECK(succeeded(readTranslationFolder(tmp / "ru", read)));
    const auto forRussian = adapter->forPack(read, *gameAgain);
    CHECK(forRussian->codePage() == text::CodePage::kWindows1251);
    CHECK(forRussian->fontCodePage("FONT.FNT") == text::CodePage::kWindows1251);
    CHECK(forRussian->fontCodePage("lines.txt") == text::CodePage::kWindows1252);
    TranslationPack french;
    CHECK(succeeded(readTranslationFolder(tmp / "pack", french)));
    CHECK(adapter->forPack(french, *gameAgain)->fontCodePage("font.fnt") == text::CodePage::kWindows1252);
    (void)readText(*russian, "lines.txt");
    CHECK(*adapter->filledIn == text::CodePage::kWindows1251 && adapter->script() == TranslationScript::kLatin);
    TranslationProgress inRussian;
    CHECK(succeeded(translationProgress(adapter, gameFiles(tmp / "game"), tmp / "ru", inRussian)));
    // The font is ASCII's, so both lines have letters it lacks.
    CHECK(inRussian.translated == 2 && inRussian.missingLetters == 2);
    // Its subtitles, held up to the game's spoken lines where it has them.
    writeFile(tmp / "ru" / "subtitles.tsv", "sound\tfrom\tto\tspeaker\tenglish\ttranslation\n"
                                            "voices/one.wav\t\t\t\tOne\tТест\nvoices/nine.wav\t\t\t\tNine\tТест\n");
    CHECK(succeeded(translationProgress(adapter, gameFiles(tmp / "game"), tmp / "ru", inRussian)));
    CHECK(inRussian.spoken == 0 && inRussian.subtitled == 0 && inRussian.subtitles == 2);
    writeFile(tmp / "game" / "voices.txt", "");
    CHECK(succeeded(translationProgress(adapter, gameFiles(tmp / "game"), tmp / "ru", inRussian)));
    CHECK(inRussian.spoken == 2 && inRussian.subtitled == 1 && inRussian.subtitles == 2);
    writeFile(tmp / "ru" / "subtitles.tsv", "sound\tfrom\tto\tspeaker\tenglish\ttranslation\n"
                                            "voices/one.wav\t\t\t\tOne\tТест\nvoices/two.wav\t\t\t\t\tТест\n");
    CHECK(succeeded(translationProgress(adapter, gameFiles(tmp / "game"), tmp / "ru", inRussian)));
    CHECK(inRussian.spoken == 2 && inRussian.subtitled == 2);
    std::filesystem::remove(tmp / "game" / "voices.txt");
    // A manifest that can't be read is the pack's fault, not taken as Latin.
    writeFile(tmp / "bad" / "reluva.mod.ini", "[mod]\nschema = 2\n");
    writeFile(tmp / "bad" / "lines.tsv", kHeadings);
    CHECK(!succeeded(readTranslationFolder(tmp / "bad", read)));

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
// third longer: in words of `~` where the English has words, else in one.
void testMadeUp(const std::filesystem::path &) {
    CHECK(madeUpTranslation("Monsieur Poirot!") == "[Mőńśíëůř Pőířőť! ~~~~~]");
    CHECK(madeUpTranslation("Az, 1:15 (é)") == "[Åż, 1:15 (é) ~~~~]");
    CHECK(madeUpTranslation("") == "[~]");
    CHECK(madeUpTranslation("You have won the game, Inspector") == "[Ÿőů hávë ŵőń ťhë ğámë, Ïńśpëčťőř ~~~~~ ~~~~~]");
    // A printf conversion kept as it is, and not counted as letters; Windows' %S too.
    CHECK(madeUpTranslation("Load %s, %-3d at 50%%; %S") == "[Łőáď %s, %-3d áť 50%%; %S ~~~~~]");
    CHECK(madeUpTranslation("a%") == "[á%~]");
    // A help's marks kept too, as its viewer reads them; braces not one of them aren't.
    CHECK(madeUpTranslation("{link 3}Go{/link} {picture 12}") == "[{link 3}Ğő{/link} {picture 12} ~]");
    CHECK(madeUpTranslation("{link}{picture x}") == "[{łíńķ}{píčťůřë x} ~~~~~]");
    std::string all;
    for (char c = 'a'; c <= 'z'; c++)
        all += c;
    for (char c = 'A'; c <= 'Z'; c++)
        all += c;
    CHECK(madeUpTranslation(all) ==
          "[ábčďëfğhíjķłmńőpqřśťůvŵxýżÅBÇĎËFĞHÏJKŁMÑÖPQŘŠŤÜVWXŸŽ" + std::string(17, '~') + "]");
    // In Cyrillic and Greek: each letter one of its code page's, the rest kept.
    CHECK(madeUpTranslation("English", TranslationScript::kCyrillic) == "[Ёнґлісх~~]");
    CHECK(madeUpTranslation("Load %s!", TranslationScript::kGreek) == "[Λόάδ %s! ~~]");
    // In a game's own marks where brackets mean something to it.
    CHECK(madeUpTranslation("English", TranslationScript::kCyrillic, {"\u00ab", "\u00bb"}) == "«Ёнґлісх~~»");
    const std::string cyrillic = madeUpTranslation(all, TranslationScript::kCyrillic);
    const std::string greek = madeUpTranslation(all, TranslationScript::kGreek);
    std::u32string missing;
    (void)text::toCodePage(cyrillic, text::CodePage::kWindows1251, &missing);
    CHECK(missing.empty());
    (void)text::toCodePage(greek, text::CodePage::kWindows1253, &missing);
    CHECK(missing.empty());
    // No Latin letter left, and every one of the 52 different.
    for (const std::string &made : {cyrillic, greek}) {
        std::set<uint32_t> letters;
        for (size_t i = 1; i < made.size();) {
            const uint32_t c = text::nextUtf8(made, i);
            CHECK(c >= 0x80 || c == '~' || c == ']');
            letters.insert(c);
        }
        CHECK(letters.size() == 52 + 2);
    }
    // Central Europe's: every letter Windows-1250's, 52 different, and of
    // those past ASCII more than half not Windows-1252's.
    const std::string central = madeUpTranslation(all, "qps-ce", {"[", "]"});
    CHECK(madeUpTranslation("Load", "cs", {"[", "]"}) == "[Łőąđ~]");
    CHECK(madeUpTranslation("Load", "fr", {"[", "]"}) == madeUpTranslation("Load"));
    CHECK(madeUpTranslation("Load", "ru", {"[", "]"}) == madeUpTranslation("Load", TranslationScript::kCyrillic));
    missing.clear();
    (void)text::toCodePage(central, text::CodePage::kWindows1250, &missing);
    CHECK(missing.empty());
    std::set<uint32_t> letters;
    size_t not1252 = 0;
    for (size_t i = 1; i < central.size();) {
        const uint32_t c = text::nextUtf8(central, i);
        if (letters.insert(c).second && c >= 0x80)
            not1252 += !text::codePageHas(text::CodePage::kWindows1252, c);
    }
    CHECK(letters.size() == 52 + 2);
    CHECK(not1252 > 20);
}

void testHelp(const std::filesystem::path &) {
    const std::string picture = std::string(1, winhelp::kPictureMark) + "7" + winhelp::kPictureMark;
    const std::string link = std::string(1, winhelp::kLinkMark) + "2" + winhelp::kLinkMark;
    std::vector<winhelp::Topic> topics = {
        {"Rules", "Roll the dice.\n\n" + picture + "\n\nSee " + link + "Scoring" + winhelp::kLinkEnd + "."},
        {"", "Plain"},
    };
    winhelp::Navigation navigation;
    navigation.contents = {{1, "Basics", -1}, {2, "", 0}};
    navigation.keywords = {{"apple", {0}}, {"banana", {1}}};
    // A paragraph of a picture alone, a topic without a title and a
    // heading without words aren't lines; a link's mark is shown readably.
    const std::vector<HelpLine> lines = helpLines(topics, navigation);
    std::vector<std::string> keys;
    for (const HelpLine &line : lines)
        keys.push_back(line.key);
    CHECK((keys == std::vector<std::string>{"topic 1 title", "topic 1 paragraph 1", "topic 1 paragraph 3",
                                            "topic 2 paragraph 1", "contents 1", "keyword 1", "keyword 2"}));
    CHECK(lines.size() == 7 && lines[2].english == "See {link 2}Scoring{/link}.");

    // Fit: the same marks, in any order, each link closed and none in another.
    CHECK(helpWordsFit("See {link 2}Scoring{/link}.", "{link 2}Punkte{/link} sehen."));
    CHECK(helpWordsFit("{picture 7} a\tb", "{picture 7} c\td"));
    CHECK(!helpWordsFit("See {link 2}Scoring{/link}.", "Punkte sehen."));
    CHECK(!helpWordsFit("See {link 2}Scoring{/link}.", "{link 3}Punkte{/link}"));
    CHECK(!helpWordsFit("See {link 2}Scoring{/link}.", "{link 2}Punkte"));
    CHECK(!helpWordsFit("See {link 2}Scoring{/link}.", "{link 2}{link 2}x{/link}{/link}"));
    CHECK(!helpWordsFit("{link 2}a{/link} {link 3}b{/link}", "{link 2}{link 3}b{/link}"));
    CHECK(!helpWordsFit("{picture 7}", "{picture 7}{picture 7}"));

    // The file: its English under a heading, a pack's words under another,
    // only those that fit; a cell's line ends and tabs escaped.
    std::string english = "# english\n";
    for (const HelpLine &line : lines)
        english += line.key + "\t" + escapeTableCell(line.english) + "\n";
    CHECK(!helpTranslated(english));
    CHECK(readHelpWords(english).size() == 7 && readHelpWords(english).at("topic 1 paragraph 3") == lines[2].english);
    const std::map<TranslationKey, std::string> applied = {
        {{std::string(kHelpTextFile), "topic 1 title", ""}, "Regeln"},
        {{std::string(kHelpTextFile), "topic 1 paragraph 1", ""}, "Würfeln.\nNoch einmal."},
        {{std::string(kHelpTextFile), "topic 1 paragraph 3", ""}, "Punkte sehen."},
        {{std::string(kHelpTextFile), "contents 1", ""}, "Grundlagen"},
        {{std::string(kHelpTextFile), "keyword 1", ""}, "zebra"},
        {{"other.txt", "topic 2 paragraph 1", ""}, "Nicht hier"},
    };
    size_t filled = 0;
    const std::string translated = writeHelpWords(english, applied, &filled);
    CHECK(filled == 4);
    CHECK(helpTranslated(translated));
    const HelpWords words = readHelpWords(translated);
    CHECK(words.size() == 4 && words.at("topic 1 paragraph 1") == "Würfeln.\nNoch einmal." &&
          !words.contains("topic 1 paragraph 3"));

    // In the topics: the marks back as the viewer reads them, the index
    // in its words' order.
    HelpWords linked = words;
    linked["topic 1 paragraph 3"] = "{link 2}Punkte{/link} sehen.";
    translateHelp(topics, navigation, linked);
    CHECK(topics[0].title == "Regeln");
    CHECK(topics[0].text ==
          "Würfeln.\nNoch einmal.\n\n" + picture + "\n\n" + link + "Punkte" + winhelp::kLinkEnd + " sehen.");
    CHECK(topics[1].text == "Plain" && topics[1].title.empty());
    CHECK(navigation.contents[0].label == "Grundlagen" && navigation.contents[1].label.empty());
    CHECK(navigation.keywords.size() == 2 && navigation.keywords[0].label == "banana" &&
          navigation.keywords[1].label == "zebra" && navigation.keywords[1].topics == std::vector<int>{0});
    // Without words, nothing changes.
    const auto before = topics;
    translateHelp(topics, navigation, {});
    CHECK(topics[0].text == before[0].text);
}

void testOwnText(const std::filesystem::path &) {
    const std::vector<std::string_view> lines = {"Save", "Load", "Cancel"};
    CHECK(ownTextFile(lines) == "Save\r\nLoad\r\nCancel\r\n");
    const std::map<TranslationKey, std::string> applied = {
        {{std::string(kOwnTextFile), "Save", ""}, "Speichern"},
        {{std::string(kOwnTextFile), "Load", ""}, "Two\nlines"},
        {{std::string(kOwnTextFile), "Cancel", ""}, "Tab\there"},
        {{"other.txt", "Save", ""}, "Nicht"},
    };
    size_t filled = 0;
    const std::string file = fillOwnText(lines, applied, &filled);
    CHECK(filled == 1);
    CHECK(file == "Save\tSpeichern\r\nLoad\r\nCancel\r\n");
    const auto own = readOwnText(file);
    CHECK(own.size() == 1 && own.at("Save") == "Speichern");
    CHECK(readOwnText("A\tB\nC\tD\te").at("C") == "D\te");
    CHECK(ownTextFits("Speichern") && !ownTextFits("a\rb") && !ownTextFits("a\tb"));
}

static const reluva::test::Suite kSuite("common.unit.translation", {
                                                                       {"language", testLanguage},
                                                                       {"script", testScript},
                                                                       {"language code page", testLanguageCodePage},
                                                                       {"table", testTable},
                                                                       {"pack", testPack},
                                                                       {"check", testCheck},
                                                                       {"manifest", testManifest},
                                                                       {"made up", testMadeUp},
                                                                       {"files", testFiles},
                                                                       {"help", testHelp},
                                                                       {"own text", testOwnText},
                                                                   });
