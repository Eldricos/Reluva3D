// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Elite Force's text for a translation pack (T19), with tables and fonts
// made in code: each kind of table's strings found as the game's readers
// take them, a translation written in their place, a table kept under its
// reader's limit, the fonts' letters, and the files laid over a mounted
// game.
//
//   reluva-tests idtech3.unit.translation

#include "engines/idtech3/eliteforce/translation.h"
#include "engines/registry.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

using namespace reluva;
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

void testLetters() {
    TranslationFonts fonts;
    const std::string data = fontsOf({{32, 'a', 0xe9, 0x9f}, {32, 'a', 0xe9, 0x9f}, {32, 'a', 0x9f}});
    CHECK(!translationAdapter()->letters(Files({{"ext_data/fonts.dat", data}}), false, fonts));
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
    CHECK(!translationAdapter()
               ->forScript(TranslationScript::kGreek)
               ->letters(Files({{"ext_data/fonts.dat", data}}), false, greek));
    if (greek.size() == 4)
        CHECK(greek.at("medium")(U'a') && !greek.at("medium")(0x3b9) && !greek.at("medium")(0xe9) &&
              !greek.at("big")(0x178));
    CHECK(translationAdapter()->letters(Files({}), false, fonts));
    CHECK(translationAdapter()->letters(Files({{"ext_data/fonts.dat", "{ { 1, 2, } }"}}), false, fonts));
    std::string four = fontsOf({{32}, {32}, {32}});
    four.replace(four.find("{ 0, 0, -1, }"), 13, "{ 0, 0, -1, 4, }");
    CHECK(translationAdapter()->letters(Files({{"ext_data/fonts.dat", four}}), false, fonts));
    CHECK(translationAdapter()->letters(Files({{"ext_data/fonts.dat", fontsOf({{32}, {32}})}}), false, fonts));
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

void writePack(const stdfs::path &folder, const std::string &table, const std::vector<std::vector<std::string>> &rows) {
    writeText(folder / "reluva.mod.ini",
              "[mod]\nschema = 1\nid = stvef.fr\nname = Test\ntype = translation\n"
              "[compatibility]\nengine = idtech3\ngame = stvef\n[translation]\nlanguage = fr\n");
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
    // No translation: nothing done.
    CHECK(!translateMounted(plain, nullptr, "", nullptr));
    CHECK(plain.size() == 1);
    // A pack that can't be read is an error.
    CHECK(translateMounted(plain, nullptr, tmp / "missing", nullptr));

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
                                            {"translate mounted", testTranslateMounted},
                                            {"engine", testEngine},
                                        });
