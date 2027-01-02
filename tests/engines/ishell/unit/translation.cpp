// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Crystal Key's translation (T48): what its documents' fields show, by
// its English, written back into the documents a translation's folder
// lays over MEDIADB, with byte escapes in the pack's code page; a field
// measured; the text drawn and typed in the code page, and the saved
// games' names listed in it.

#include "engines/ishell/controls.h"
#include "engines/ishell/formats/document.h"
#include "engines/ishell/game/runtime.h"
#include "engines/ishell/saves.h"
#include "engines/ishell/translation.h"

#include "tests/engines/ishell/archive.h"
#include "tests/support/test.h"

#include <cstring>
#include <fstream>
#include <iterator>

using namespace reluva;
using namespace reluva::ishell;

namespace {

namespace stdfs = std::filesystem;

class TestHost : public Host {
public:
    void present(const Surface & /*screen*/) override {}
    double now() override { return time; }
    void wait(int milliseconds) override { time += milliseconds; }
    bool leaving() override { return false; }

    double time = 0;
};

void write(const stdfs::path &file, const std::string &text) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

std::string read(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A field of one line, 100 pixels wide, its text `text` as a document writes it.
std::string field(const char *name, const std::string &text) {
    return std::string("object ") + name +
           " is cField\nwith\nFontName is \"Helvetica\"; FontSize is 12; Width is 100; Height is 20; Text is " + text +
           ";\nend;\n";
}

// Two documents: a field shown in both, a free slot, a slot's number, and a prompt a command writes.
void writeGame(const stdfs::path &game) {
    const std::string main =
        "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Elements is [oField, oSlot, oNumber];\n"
        "Events is [cMouseDownEvent with Commands is [cFieldTextCommand with Target is oField; "
        "Value is \"Insert the CD\"; end]; end];\nend;\n" +
        field("oField", "\"Hello \\\"you\\\"\"") + field("oSlot", "\"<Empty>\"") + field("oNumber", "\"1:\"");
    const std::string second =
        "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Elements is [oField];\nend;\n" +
        field("oField", "\"Hello \\\"you\\\"\"");
    ishell::test::writeArchive(game / "Content", {{"MAIN.K", main}, {"SECOND.K", second}});
}

void writePack(const stdfs::path &pack, const char *language, const std::string &rows) {
    write(pack / "reluva.mod.ini",
          std::string("[mod]\nschema = 1\nid = crystalkey-") + language +
              "\nname = Crystal Key\nversion = 1\ntype = translation\n\n"
              "[compatibility]\nengine = ishell\ngame = crystalkey\n\n[translation]\nlanguage = " +
              language + "\n");
    write(pack / "fields.tsv", "file\tkey\tcolumn\tenglish\ttranslation\n" + rows);
}

// A document's field's Text, as parsed.
std::string fieldText(const std::string &document, const char *name) {
    Document parsed;
    if (parseDocument(document, parsed))
        return "(unread)";
    const auto object = parsed.find(name);
    return object ? object->text("Text") : "(none)";
}

void testText(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    std::unique_ptr<Archive> files;
    CHECK(!textFiles(tmp / "game", {}, files));
    if (!files)
        return;
    CHECK(files->has(kFieldsFile) && files->has("Content/Main.k"));
    // Each text once, in the documents' order; the free slot and the number left out.
    const std::vector<TranslatableText> text = translationAdapter()->text(*files);
    CHECK(text.size() == 2);
    if (text.size() != 2)
        return;
    CHECK(text[0].english == "Insert the CD" && text[1].english == "Hello \"you\"");
    CHECK(text[0].key.file == kFieldsFile && text[0].key.key == text[0].english);
    // The command's prompt is drawn in the field it names.
    CHECK(text[0].font == "Arial" && text[1].font == "Arial");
    CHECK(translationAdapter()->table(kFieldsFile) == "fields.tsv");
}

void testTranslateFiles(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "game";
    writeGame(game);
    const stdfs::path pack = tmp / "pack";
    writePack(pack, "fr", "reluva/fields.txt\tHello \"you\"\t\tHello \"you\"\tSalut «toi» \\\\é\n");
    std::vector<ContentFolderLayer> layers;
    TranslatedLetters letters;
    const stdfs::path folder = tmp / "translation";
    CHECK(!translateFiles(game, layers, nullptr, pack, folder, letters));
    CHECK(layers.size() == 1 && layers[0].folder == folder);
    CHECK(letters.codePage == text::CodePage::kWindows1252 && !letters.font);
    // Each document showing it, its string in the code page, its quotes and bytes escaped.
    const std::string main = read(folder / "Content" / "MAIN.K");
    CHECK(main.find("Text is \"Salut \\$ABtoi\\$BB \\\\\\$E9\";") != std::string::npos);
    CHECK(fieldText(main, "oField") == "Salut \xABtoi\xBB \\\xE9");
    CHECK(fieldText(read(folder / "Content" / "SECOND.K"), "oField") == "Salut \xABtoi\xBB \\\xE9");
    // What it doesn't translate is as it was.
    CHECK(fieldText(main, "oSlot") == "<Empty>" && main.find("Value is \"Insert the CD\"") != std::string::npos);

    // The runtime reads them over MEDIADB's.
    TestHost host;
    Runtime runtime(host);
    CHECK(!runtime.open(game, {}, layers));
    runtime.start("Content/Second.k");
    for (int n = 0; n < 5; n++) {
        host.time += 10;
        runtime.idle();
    }
    const Element *root = runtime.root();
    CHECK(root && root->children.size() == 1 && root->children[0]->text == "Salut \xABtoi\xBB \\\xE9");

    // In Cyrillic, the bytes of Windows-1251.
    writePack(pack, "ru", "reluva/fields.txt\tInsert the CD\t\tInsert the CD\tВставьте диск\n");
    std::vector<ContentFolderLayer> cyrillic;
    CHECK(!translateFiles(game, cyrillic, nullptr, pack, folder, letters));
    CHECK(letters.codePage == text::CodePage::kWindows1251);
    CHECK(read(folder / "Content" / "MAIN.K").find("Value is \"\\$C2\\$F1\\$F2") != std::string::npos);
    CHECK(!stdfs::exists(folder / "Content" / "SECOND.K"));

    // A pack that changes nothing adds no layer; without one, nothing is done.
    writePack(pack, "fr", "reluva/fields.txt\tInsert the CD\t\tInsert the CD\tInsert the CD\n");
    std::vector<ContentFolderLayer> same;
    CHECK(!translateFiles(game, same, nullptr, pack, folder, letters));
    CHECK(same.empty());
    std::vector<ContentFolderLayer> none;
    CHECK(!translateFiles(game, none, nullptr, {}, tmp / "unused", letters));
    CHECK(none.empty() && !stdfs::exists(tmp / "unused"));
}

void testOverlong(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    std::unique_ptr<Archive> files;
    CHECK(!textFiles(tmp / "game", {}, files));
    if (!files)
        return;
    const auto adapter = translationAdapter();
    const TranslationKey key{kFieldsFile, "Hello \"you\"", ""};
    // One line of 100 pixels holds a few words, not a dozen.
    CHECK(adapter->overlong(*files, adapter->text(*files), {{key, "Salut"}}).empty());
    const auto over =
        adapter->overlong(*files, adapter->text(*files), {{key, "Salut, toi, comment vas-tu ce matin, et tes amis?"}});
    CHECK(over.size() == 1 && over[0].key == key && over[0].detail.find("oField holds 1") != std::string::npos);
    // A line over is enough.
    const auto two = adapter->overlong(*files, adapter->text(*files), {{key, "Salut, toi, comment vas-tu"}});
    CHECK(two.size() == 1 && two[0].detail.rfind("2 lines", 0) == 0);
}

// A prompt of 60 pixels with a name box drawn over it from 20 down, as the
// restore and save dialogs have: the rows under the box aren't seen, unless
// the box is transparent.
void testOverlongCovered(const stdfs::path &tmp) {
    const auto measured = [&](const char *transparent, const std::string &translation) {
        const std::string main = "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; "
                                 "Elements is [oPrompt, oName];\nend;\n"
                                 "object oPrompt is cField\nwith\nFontName is \"Helvetica\"; FontSize is 12; "
                                 "X is 0; Y is 0; Width is 100; Height is 60; Text is \"Hello\";\nend;\n"
                                 "object oName is cField\nwith\nX is 0; Y is 20; Width is 100; Height is 18; "
                                 "Transparent is " +
                                 std::string(transparent) + ";\nend;\n";
        const stdfs::path game = tmp / transparent;
        ishell::test::writeArchive(game / "Content", {{"MAIN.K", main}});
        std::unique_ptr<Archive> files;
        CHECK(!textFiles(game, {}, files));
        if (!files)
            return std::vector<TranslationOverflow>{};
        const auto adapter = translationAdapter();
        return adapter->overlong(*files, adapter->text(*files), {{{kFieldsFile, "Hello", ""}, translation}});
    };
    CHECK(measured("false", "Salut").empty());
    const auto over = measured("false", "Salut, toi, comment vas-tu");
    CHECK(over.size() == 1);
    if (over.size() == 1)
        CHECK(over[0].detail == "2 lines, oPrompt holds 1 above oName");
    CHECK(measured("true", "Salut, toi, comment vas-tu").empty());
}

// A word wider than the field is a line of its own, cut at the field's 100 pixels.
void testOverlongWord(const stdfs::path &tmp) {
    writeGame(tmp / "game");
    std::unique_ptr<Archive> files;
    CHECK(!textFiles(tmp / "game", {}, files));
    if (!files)
        return;
    const auto adapter = translationAdapter();
    const TranslationKey key{kFieldsFile, "Hello \"you\"", ""};
    CHECK(adapter->overlong(*files, adapter->text(*files), {{key, "Bonjour"}}).empty());
    const auto over = adapter->overlong(*files, adapter->text(*files), {{key, "Anticonstitutionnellement"}});
    CHECK(over.size() == 1);
    if (over.size() == 1) {
        CHECK(over[0].key == key);
        CHECK(over[0].detail == "a word 138 pixels wide, cut at oField's 100");
    }
}

// A field's byte drawn in each code page: a letter of each.
void testDrawn(const stdfs::path &tmp) {
    const std::string main = "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Elements is [oField];\nend;\n" +
                             field("oField", "\"\\$C6\"");
    ishell::test::writeArchive(tmp / "Content", {{"MAIN.K", main}});
    const auto drawn = [&](text::CodePage codePage) {
        TestHost host;
        Runtime runtime(host);
        CHECK(!runtime.open(tmp));
        runtime.setLetters(codePage, nullptr);
        runtime.start("Content/Main.k");
        for (int n = 0; n < 5; n++) {
            host.time += 10;
            runtime.idle();
        }
        const Surface &screen = runtime.screen();
        return std::vector<uint8_t>(screen.pixels.begin(), screen.pixels.begin() + 640 * 20 * 4);
    };
    // Æ and Ж.
    CHECK(drawn(text::CodePage::kWindows1252) != drawn(text::CodePage::kWindows1251));
}

void testTyped(const stdfs::path & /*tmp*/) {
    const auto typed = [](text::CodePage codePage, const char *utf8) {
        Controls controls({}, 640, 480);
        controls.setCodePage(codePage);
        Event ev;
        ev.type = EventType::kTextInput;
        std::strncpy(ev.text, utf8, sizeof(ev.text) - 1);
        controls.event(ev);
        return controls.takeKeys();
    };
    CHECK(typed(text::CodePage::kWindows1251, "жa") == "\xE6"
                                                       "a");
    CHECK(typed(text::CodePage::kWindows1252, "é") == "\xE9");
    // A letter the code page hasn't got isn't typed.
    CHECK(typed(text::CodePage::kWindows1252, "ж").empty());
}

void testSavedNames(const stdfs::path &tmp) {
    Table saved;
    saved.columns = {"tID", "tDesc", "tcurrentQTVR"};
    saved.types = {"INTEGER", "STRING", "STRING"};
    saved.rows = {{"1", "\xC6\xE0", "plat"}};
    CHECK(!writeTable(saved, tmp / "gmsv.tab"));
    const auto cyrillic = savedGames(tmp, text::CodePage::kWindows1251);
    CHECK(cyrillic.size() == 1 && cyrillic[0].label == "Slot 1: Жа");
    const auto western = savedGames(tmp);
    CHECK(western.size() == 1 && western[0].label == "Slot 1: Æà");
}

} // namespace

static const reluva::test::Suite kSuite("ishell.unit.translation", {
                                                                       {"text", testText},
                                                                       {"translate files", testTranslateFiles},
                                                                       {"overlong", testOverlong},
                                                                       {"overlong word", testOverlongWord},
                                                                       {"overlong covered", testOverlongCovered},
                                                                       {"drawn in the code page", testDrawn},
                                                                       {"typed in the code page", testTyped},
                                                                       {"saved games' names", testSavedNames},
                                                                   });
