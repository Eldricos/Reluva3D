// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ultimate Yahtzee's text for a translation pack (T30): the strings,
// menus, dialogs and combo boxes' lines of its program and MFC40.DLL that
// it finds and writes in, the programs made for a pack, and the program's
// own strings and captions as the emulator then gives them.
//
//   reluva-tests yahtzee.unit.translation

#include "common/archive.h"
#include "common/pe.h"
#include "common/resource_text.h"
#include "common/stream.h"
#include "common/text.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "engines/yahtzee/translation.h"
#include "tests/support/program_writer.h"
#include "tests/support/test.h"

#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::yahtzee;

namespace stdfs = std::filesystem;

namespace {

std::vector<uint8_t> bytesOf(std::string_view s) {
    return {s.begin(), s.end()};
}

void add16(std::vector<uint8_t> &out, uint32_t v) {
    out.push_back(uint8_t(v));
    out.push_back(uint8_t(v >> 8));
}

void add32(std::vector<uint8_t> &out, uint32_t v) {
    add16(out, v & 0xffff);
    add16(out, v >> 16);
}

void addText(std::vector<uint8_t> &out, std::u16string_view text) {
    for (const char16_t c : text)
        add16(out, c);
    add16(out, 0);
}

// String table `table`'s sixteen strings, those given set.
std::vector<uint8_t> stringTable(const std::map<uint32_t, std::u16string> &strings, uint32_t table) {
    std::vector<uint8_t> out;
    for (uint32_t id = (table - 1) * 16; id < table * 16; ++id) {
        const auto it = strings.find(id);
        const std::u16string text = it == strings.end() ? u"" : it->second;
        add16(out, uint32_t(text.size()));
        for (const char16_t c : text)
            add16(out, c);
    }
    return out;
}

// A menu bar of one popup, File: New and, past a separator, Exit.
std::vector<uint8_t> menu() {
    std::vector<uint8_t> m;
    add32(m, 0);
    add16(m, 0x90); // a popup, the bar's last
    addText(m, u"&File");
    add16(m, 0);
    add16(m, 101);
    addText(m, u"&New game");
    add16(m, 0x800);
    add16(m, 0);
    addText(m, u"");
    add16(m, 0x80);
    add16(m, 102);
    addText(m, u"E&xit");
    return m;
}

// The players' dialog: its caption, an OK button and a picture whose
// title is a number.
std::vector<uint8_t> dialog() {
    std::vector<uint8_t> d;
    add32(d, 0x80c00000); // WS_POPUP | WS_CAPTION
    add32(d, 0);
    add16(d, 2);
    for (int i = 0; i < 4; ++i)
        add16(d, 10);
    add16(d, 0); // no menu
    add16(d, 0); // the dialog's own class
    addText(d, u"Enter your names");
    auto item = [&d](uint32_t id, uint32_t kind, const std::vector<uint8_t> &title) {
        while (d.size() % 4)
            d.push_back(0);
        add32(d, 0x50000000);
        add32(d, 0);
        for (int i = 0; i < 4; ++i)
            add16(d, 5);
        add16(d, id);
        add16(d, 0xffff);
        add16(d, kind);
        d.insert(d.end(), title.begin(), title.end());
        add16(d, 0); // no creation data
    };
    std::vector<uint8_t> ok;
    addText(ok, u"OK");
    item(1, 0x80, ok);
    item(3, 0x82, {0xff, 0xff, 0x64, 0}); // a static, its picture number 100
    return d;
}

const std::map<uint32_t, std::u16string> kStrings = {
    {1001, u"New game, %d players"}, {1002, u"INTRO.SMK"},     {1003, u"Line one\r\nLine two"},
    {1004, u"Exit Yahtzee"},         {1005, u"Average %5.1f"},
};

std::vector<uint8_t> program() {
    return test::resourceProgram({{{6, 63}, stringTable(kStrings, 63)},
                                  {{4, 2}, menu()},
                                  {{5, 0x178}, dialog()},
                                  {{240, 0x178}, writeDialogInit({{1000, 0x403, "Computer"}, {1000, 0x403, "Me"}})}});
}

std::vector<uint8_t> mfc() {
    return test::resourceProgram({{{6, 3841}, stringTable({{61446, u"Can't open %1."}}, 3841)}});
}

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

Files gameFiles() {
    Files files;
    files.files[std::string(kProgram)] = program();
    files.files[std::string(kMfc)] = mfc();
    return files;
}

std::map<std::string, std::string> byKey(const std::vector<TranslatableText> &text) {
    std::map<std::string, std::string> out;
    for (const TranslatableText &line : text)
        out[line.key.file + " " + line.key.key] = line.english;
    return out;
}

void testText(const stdfs::path &) {
    const auto adapter = translationAdapter();
    const std::vector<TranslatableText> text = adapter->text(gameFiles());
    // A file's name is the program's, not words: left out, as is the
    // separator, the picture's number and the menu bar's own place.
    const std::map<std::string, std::string> expected = {
        {"yahtzee.exe 1001", "New game, %d players"},
        {"yahtzee.exe 1003", "Line one\r\nLine two"},
        {"yahtzee.exe 1004", "Exit Yahtzee"},
        {"yahtzee.exe 1005", "Average %5.1f"},
        {"yahtzee.exe menu 2.0", "&File"},
        {"yahtzee.exe menu 2.1", "&New game"},
        {"yahtzee.exe menu 2.3", "E&xit"},
        {"yahtzee.exe dialog 376.0", "Enter your names"},
        {"yahtzee.exe dialog 376.1", "OK"},
        {"yahtzee.exe combo 376.0", "Computer"},
        {"yahtzee.exe combo 376.1", "Me"},
        {"dlls/win95/mfc40.dll 61446", "Can't open %1."},
    };
    CHECK(byKey(text) == expected);
    CHECK(!text.empty() && text.front().font == kTranslationFont);
    CHECK(adapter->table(kProgram) == "yahtzee.tsv");
    CHECK(adapter->table(kMfc) == "mfc40.tsv");
}

// What a program's resources read as once filled.
struct Read {
    std::map<uint32_t, std::string> strings;
    std::map<PeResourceId, std::vector<uint8_t>> resources;
};

Read readBack(const std::vector<uint8_t> &bytes) {
    Read out;
    PeImage image;
    CHECK(!parsePe(bytes, image));
    CHECK(!readPeStrings(bytes, image, out.strings));
    CHECK(!readPeResources(bytes, image, out.resources));
    return out;
}

void testFill(const stdfs::path &) {
    const auto adapter = translationAdapter()->forScript(TranslationScript::kCyrillic);
    CHECK(adapter->codePage() == text::CodePage::kWindows1251);
    const std::map<TranslationKey, std::string> applied = {
        {{"yahtzee.exe", "1001", ""}, "Новая игра, %d игроков"},
        {{"yahtzee.exe", "1003", ""}, "Строка один\nСтрока два"},
        {{"yahtzee.exe", "1004", ""}, "Выход"},
        {{"yahtzee.exe", "menu 2.1", ""}, "&Новая"},
        {{"yahtzee.exe", "menu 2.2", ""}, "Not a place"}, // the separator
        {{"yahtzee.exe", "dialog 376.0", ""}, "Введите имена"},
        {{"yahtzee.exe", "dialog 376.2", ""}, "Not a place"}, // the picture's number
        {{"yahtzee.exe", "combo 376.1", ""}, "Я"},
        {{"dlls/win95/mfc40.dll", "61446", ""}, "Not here"},
    };
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!adapter->fill(kProgram, program(), applied, out, &filled));
    CHECK(filled == 6);
    const Read read = readBack(out);
    CHECK(read.strings.at(1001) == "Новая игра, %d игроков");
    // The English's line ends, CR LF, which a pack's table hasn't.
    CHECK(read.strings.at(1003) == "Строка один\r\nСтрока два");
    CHECK(read.strings.at(1002) == "INTRO.SMK");

    // A menu's text as its bytes in Windows-1251, each a unit of its own,
    // as the program reads them (0x40aebb).
    std::vector<std::string> items;
    CHECK(!readMenuText(read.resources.at({4, 2}), items));
    CHECK(items.size() == 4 && items[0] == "&File" && items[2].empty());
    CHECK(items.size() == 4 && items[1] == text::windows1252ToUtf8("&\xcd\xee\xe2\xe0\xff"));
    // Dialogs as Unicode, the picture's number kept.
    CHECK(!readDialogText(read.resources.at({5, 0x178}), items));
    CHECK((items == std::vector<std::string>{"Введите имена", "OK", ""}));
    const std::vector<uint8_t> &dialogBytes = read.resources.at({5, 0x178});
    CHECK(dialogBytes.size() >= 6 && dialogBytes[dialogBytes.size() - 6] == 0xff &&
          dialogBytes[dialogBytes.size() - 4] == 0x64);
    // Combo boxes' lines in Windows-1251.
    std::vector<DialogInitEntry> entries;
    CHECK(!readDialogInit(read.resources.at({240, 0x178}), entries));
    CHECK(entries.size() == 2 && entries[0].data == "Computer" && entries[1].data == "\xdf");

    // MFC's file passes through untouched by the program's keys.
    CHECK(!adapter->fill(kMfc, mfc(), applied, out, &filled));
    CHECK(out == mfc() && filled == 0);
    // And a file of neither.
    CHECK(!adapter->fill("other.dll", {1, 2}, applied, out, &filled));
    CHECK((out == std::vector<uint8_t>{1, 2}) && filled == 0);
}

// A line the program fills in has to keep what it fills in, in order: else
// it's shown in English, and the check says why.
void testConversions(const stdfs::path &) {
    const auto adapter = translationAdapter();
    const Files files = gameFiles();
    const std::vector<TranslatableText> text = adapter->text(files);
    for (const std::string bad : {"Test %s", "Test", "Test %d %d", "Test 100%"}) {
        const std::map<TranslationKey, std::string> one = {{{"yahtzee.exe", "1001", ""}, bad}};
        std::vector<uint8_t> out;
        size_t filled = 0;
        CHECK(!adapter->fill(kProgram, program(), one, out, &filled));
        CHECK(filled == 0 && out == program());
        CHECK(adapter->overlong(files, text, one).size() == 1);
    }
    // "%%" and a plain '%' are not filled in; MFC's "%1" is.
    CHECK(adapter->overlong(files, text, {{{"yahtzee.exe", "1001", ""}, "Test %d, 100%. %%"}}).empty());
    CHECK(adapter->overlong(files, text, {{{"dlls/win95/mfc40.dll", "61446", ""}, "Test %1"}}).empty());
    // A conversion's precision is its own.
    CHECK(adapter->overlong(files, text, {{{"yahtzee.exe", "1005", ""}, "Test %5.1f"}}).empty());
    CHECK(adapter->overlong(files, text, {{{"yahtzee.exe", "1005", ""}, "Test %5.2f"}}).size() == 1);
    CHECK(adapter->overlong(files, text, {{{"dlls/win95/mfc40.dll", "61446", ""}, "Test %2"}}).size() == 1);
    CHECK(adapter->overlong(files, text, {{{"dlls/win95/mfc40.dll", "61446", ""}, "Test %10"}}).size() == 1);
    // A menu's text past the 99 letters the program reads.
    CHECK(adapter->overlong(files, text, {{{"yahtzee.exe", "menu 2.1", ""}, std::string(99, 'x')}}).empty());
    CHECK(adapter->overlong(files, text, {{{"yahtzee.exe", "menu 2.1", ""}, std::string(100, 'x')}}).size() == 1);
    // Counted in the code page's letters, not UTF-8's bytes.
    std::string cyrillic;
    for (int i = 0; i < 99; ++i)
        cyrillic += "Ж";
    CHECK(translationAdapter()
              ->forScript(TranslationScript::kCyrillic)
              ->overlong(files, text, {{{"yahtzee.exe", "menu 2.1", ""}, cyrillic}})
              .empty());
}

// The programs made for a pack folder: in its code page, the game's own
// left as they are on disk.
void testTranslatePrograms(const stdfs::path &dir) {
    const stdfs::path game = dir / "game";
    const stdfs::path pack = dir / "pack";
    test::put(game / "YAHTZEE.EXE", program());
    test::put(game / "DLLS" / "WIN95" / "MFC40.DLL", mfc());
    test::put(pack / "reluva.mod.ini",
              bytesOf("[mod]\nschema = 1\nid = test-yahtzee\nname = Test\nversion = 1\n"
                      "type = translation\n\n[compatibility]\nengine = yahtzee\ngame = yahtzee\n\n"
                      "[translation]\nlanguage = ru\n"));
    test::put(pack / "yahtzee.tsv", bytesOf("file\tkey\tcolumn\tenglish\ttranslation\n"
                                            "yahtzee.exe\t1004\t\tExit Yahtzee\tВыход\n"
                                            "yahtzee.exe\tdialog 376.0\t\tEnter your names\tИмена\n"));
    TranslatedPrograms out;
    std::vector<std::string> log;
    CHECK(!translatePrograms(game, nullptr, pack, log, out));
    CHECK(out.codePage == text::CodePage::kWindows1251);
    CHECK(out.images.contains("yahtzee.exe") && readBack(out.images["yahtzee.exe"]).strings.at(1004) == "Выход");
    std::vector<uint8_t> onDisk;
    CHECK(readFile(game / "YAHTZEE.EXE", onDisk) && onDisk == program());

    // No pack: nothing made. No program: no translation.
    TranslatedPrograms none;
    CHECK(!translatePrograms(game, nullptr, "", log, none) && none.images.empty());
    CHECK(translatePrograms(dir / "nothing", nullptr, pack, log, none));

    // The emulator gives the program's strings and captions in its code
    // page, which the host matches the game's own by.
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    process.codePage = out.codePage;
    const x86::Win32Process::Module *m = nullptr;
    CHECK(!process.load("yahtzee.exe", out.images["yahtzee.exe"], m) && m);
    CHECK(process.programString(1004) == std::optional<std::string>("\xc2\xfb\xf5\xee\xe4"));
    CHECK(process.textToUtf8(process.programString(1004).value_or("")) == "Выход");
    CHECK(process.programString(2000) == std::nullopt);
    CHECK(process.programDialogCaption(0x178) == std::optional<std::string>("\xc8\xec\xe5\xed\xe0"));
    CHECK(process.programDialogCaption(0x179) == std::nullopt);
}

} // namespace

static const reluva::test::Suite kSuite("yahtzee.unit.translation", {
                                                                        {"text", testText},
                                                                        {"fill", testFill},
                                                                        {"conversions", testConversions},
                                                                        {"programs", testTranslatePrograms},
                                                                    });
