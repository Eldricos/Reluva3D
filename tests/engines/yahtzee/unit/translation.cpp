// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ultimate Yahtzee's text for a translation pack (T30): the strings,
// menus, dialogs and combo boxes' lines of its program and MFC40.DLL that
// it finds and writes in, the programs made for a pack, and the program's
// own strings and captions as the emulator then gives them.
//
//   reluva-tests yahtzee.unit.translation

#include "common/archive.h"
#include "common/help_translation.h"
#include "common/own_text.h"
#include "common/pe.h"
#include "common/resource_text.h"
#include "common/stream.h"
#include "common/text.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "engines/yahtzee/translation.h"
#include "engines/yahtzee/ui_fonts.h"
#include "tests/support/program_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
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

// A control of layoutDialog: its style, place and class's number.
struct TestControl {
    uint32_t style = 0;
    std::array<int, 4> box{};
    uint16_t kind = 0x82;
    std::u16string title;
};

// A dialog 200 by 100 units, its units two pixels each way (no
// DS_SETFONT: the emulator's 8 by 16 base), of `controls`.
std::vector<uint8_t> layoutDialog(const std::vector<TestControl> &controls) {
    std::vector<uint8_t> d;
    add32(d, 0x80c00000);
    add32(d, 0);
    add16(d, uint32_t(controls.size()));
    for (const int v : {0, 0, 200, 100})
        add16(d, uint32_t(v));
    add16(d, 0);
    add16(d, 0);
    addText(d, u"Layout");
    uint32_t id = 1;
    for (const TestControl &c : controls) {
        while (d.size() % 4)
            d.push_back(0);
        add32(d, 0x50000000 | c.style);
        add32(d, 0);
        for (const int v : c.box)
            add16(d, uint32_t(v));
        add16(d, id++);
        add16(d, 0xffff);
        add16(d, c.kind);
        addText(d, c.title);
        add16(d, 0);
    }
    return d;
}

// Whether a static label's or a check box's title fits its place as the
// dialog draws it, `across` pixels its box leaves out across.
bool fitsDrawn(std::string_view title, const DialogLayout::Box &box, int across, bool wrap) {
    const int width = box.width * 2 - across;
    const auto lines = textLines(title, kDialogFont, width, wrap);
    for (const auto line : lines)
        if (kDialogFont.measure(line) > width)
            return false;
    return kDialogFont.inkHeight() + (int(lines.size()) - 1) * kDialogLineHeight <= box.height * 2;
}

// A dialog's titles too long for their places (T41): each control made
// wider by its alignment, then taller where it wraps, as far as the
// dialog's margin and the controls beside and below it allow; one alone
// in its row with the dialog made wider; what still doesn't fit told.
void testDialogLabels(const stdfs::path &) {
    const std::vector<TestControl> controls = {
        {0x0, {10, 10, 20, 8}, 0x82, u"Name"},   // 1: left-aligned, an OK button beside it
        {0x1, {150, 10, 40, 14}, 0x80, u"OK"},   // 2
        {0x1, {80, 30, 40, 8}, 0x82, u"Middle"}, // 3: centred, alone in its row
        {0x3, {10, 50, 50, 10}, 0x80, u"Check"}, // 4: a check box, a radio button beside it
        {0x9, {70, 50, 60, 10}, 0x80, u"Radio"}, // 5
        {0x0, {10, 66, 30, 8}, 0x82, u"Wrap"},   // 6: wraps, room below it
        {0x2, {100, 66, 40, 8}, 0x82, u"Rival"}, // 7: beside it, kept in English
        {0x2, {150, 80, 40, 8}, 0x82, u"Right"}, // 8: right-aligned
    };
    const std::vector<uint8_t> english = layoutDialog(controls);
    const std::string middle = "Middle of the dialog, longer";
    const std::string wide = "A label much too wide for the room it has beside it, so long it has to wrap";
    const std::string check = "A check box's title much too long";
    const std::string wrap = "Words that need two lines here, as many as these";
    const std::string right = "Right-aligned, longer";
    const std::map<TranslationKey, std::string> applied = {
        {{"yahtzee.exe", "dialog 9.1", ""}, wide},  {{"yahtzee.exe", "dialog 9.3", ""}, middle},
        {{"yahtzee.exe", "dialog 9.4", ""}, check}, {{"yahtzee.exe", "dialog 9.6", ""}, wrap},
        {{"yahtzee.exe", "dialog 9.8", ""}, right},
    };
    const auto adapter = translationAdapter();
    const std::vector<uint8_t> exe = test::resourceProgram({{{5, 9}, english}});
    std::vector<uint8_t> out;
    CHECK(!adapter->fill(kProgram, exe, applied, out, nullptr));
    const Read read = readBack(out);
    DialogLayout layout;
    CHECK(!readDialogLayout(read.resources.at({5, 9}), layout) && layout.controls.size() == 8);
    if (layout.controls.size() != 8)
        return;
    const auto &c = layout.controls;
    // Beside the button, as far as 2 units before it; too wide all the
    // same, it wraps, and is as tall as the room below it.
    CHECK(c[0].box.x == 10 && c[0].box.width == 138);
    CHECK(c[0].box.height > 8 && fitsDrawn(wide, c[0].box, 0, true));
    CHECK(!fitsDrawn(wide, {c[0].box.x, c[0].box.y, c[0].box.width, c[0].box.height - 1}, 0, true));
    // Centred: both ways, its middle kept within a unit, no wider than it needs.
    CHECK(c[2].box.x < 80 && std::abs(c[2].box.x * 2 + c[2].box.width - 200) <= 1);
    CHECK(fitsDrawn(middle, c[2].box, 0, true) && c[2].box.height == 8);
    CHECK(!fitsDrawn(middle, {c[2].box.x, c[2].box.y, c[2].box.width - 1, 8}, 0, true));
    // The check box stays where it starts, up to 2 units before the radio
    // button, and is told: it doesn't wrap.
    CHECK(c[3].box.x == 10 && c[3].box.width == 58 && !fitsDrawn(check, c[3].box, 18, false));
    CHECK(c[4].box.x == 70 && c[4].box.width == 60);
    // Wider as far as the label beside it, then down: the label beside
    // it kept where it is.
    CHECK(c[5].box.x == 10 && c[5].box.width == 88 && c[5].box.height > 8 && fitsDrawn(wrap, c[5].box, 0, true));
    CHECK(!fitsDrawn(wrap, {10, 66, 88, c[5].box.height - 1}, 0, true));
    CHECK(c[6].box.x == 100 && c[6].box.width == 40 && c[6].box.height == 8);
    // Right-aligned: leftwards, its right edge kept.
    CHECK(c[7].box.x + c[7].box.width == 190 && c[7].box.x < 150 && fitsDrawn(right, c[7].box, 0, true));
    CHECK(!fitsDrawn(right, {c[7].box.x + 1, 80, c[7].box.width - 1, 8}, 0, true));
    CHECK(c[1].box.x == 150 && c[1].box.width == 40);
    CHECK(layout.box.width == 200 && layout.box.height == 100);

    // What doesn't fit is told, by its key; the rest isn't.
    Files files;
    files.files[std::string(kProgram)] = exe;
    const std::vector<TranslationOverflow> told = adapter->overlong(files, {}, applied);
    CHECK(told.size() == 1 && told[0].key.key == "dialog 9.4");
    // English that fits is left as it is.
    CHECK(adapter->overlong(files, {}, {{{"yahtzee.exe", "dialog 9.1", ""}, "Name"}}).empty());
    CHECK(!adapter->fill(kProgram, exe, {{{"yahtzee.exe", "dialog 9.1", ""}, "Nom"}}, out, nullptr));
    CHECK(!readDialogLayout(readBack(out).resources.at({5, 9}), layout) && layout.controls[0].box.width == 20);

    // Alone in its row, too wide for the dialog and not wrapping
    // (SS_LEFTNOWORDWRAP): the dialog wider, the others moved by half as
    // much, as far as 600 pixels.
    const std::vector<uint8_t> lone =
        layoutDialog({{0xc, {7, 10, 186, 8}, 0x82, u"Lone"}, {0x1, {80, 40, 40, 14}, 0x80, u"OK"}});
    const std::string longLine(90, 'w');
    CHECK(!adapter->fill(kProgram, test::resourceProgram({{{5, 9}, lone}}),
                         {{{"yahtzee.exe", "dialog 9.1", ""}, longLine}}, out, nullptr));
    CHECK(!readDialogLayout(readBack(out).resources.at({5, 9}), layout) && layout.controls.size() == 2);
    if (layout.controls.size() == 2) {
        const int grown = layout.box.width - 200;
        const DialogLayout::Box &box = layout.controls[0].box;
        CHECK(grown > 0 && fitsDrawn(longLine, box, 0, false));
        CHECK(!fitsDrawn(longLine, {box.x, box.y, box.width - 1, box.height}, 0, false));
        CHECK(box.x == 7 && box.width == 186 + grown && box.height == 8);
        CHECK(layout.controls[1].box.x == 80 + grown / 2);
    }
    // In a group box: as far as 4 units inside its edges, right and down,
    // then, left-aligned, leftwards, as far as it needs.
    const std::vector<uint8_t> grouped =
        layoutDialog({{0x7, {5, 5, 100, 40}, 0x80, u"Group"}, {0x0, {50, 15, 20, 8}, 0x82, u"Inside"}});
    std::string words;
    for (int i = 0; i < 22; ++i)
        words += "word ";
    words.pop_back();
    CHECK(!adapter->fill(kProgram, test::resourceProgram({{{5, 9}, grouped}}),
                         {{{"yahtzee.exe", "dialog 9.2", ""}, words}}, out, nullptr));
    CHECK(!readDialogLayout(readBack(out).resources.at({5, 9}), layout) && layout.controls.size() == 2);
    if (layout.controls.size() == 2) {
        const DialogLayout::Box &box = layout.controls[1].box;
        CHECK(box.x < 50 && box.x >= 9 && box.x + box.width == 101 && box.y == 15 && box.y + box.height == 41);
        CHECK(fitsDrawn(words, box, 0, true));
        CHECK(!fitsDrawn(words, {box.x + 1, 15, box.width - 1, box.height}, 0, true));
        CHECK(layout.controls[0].box.x == 5 && layout.controls[0].box.width == 100);
    }

    // Too long for all the room it has: as large as that, and told.
    const std::string many = words + " " + words;
    CHECK(!adapter->fill(kProgram, test::resourceProgram({{{5, 9}, grouped}}),
                         {{{"yahtzee.exe", "dialog 9.2", ""}, many}}, out, nullptr));
    CHECK(!readDialogLayout(readBack(out).resources.at({5, 9}), layout) && layout.box.width == 200);
    files.files[std::string(kProgram)] = test::resourceProgram({{{5, 9}, grouped}});
    CHECK(adapter->overlong(files, {}, {{{"yahtzee.exe", "dialog 9.2", ""}, many}}).size() == 1);

    // Bounded each way: a label by the one beside it and the button below;
    // the right-aligned one beside it, with no room left of it, wrapped
    // rather than moved right; a check box to its title's measure past its
    // box; a label that doesn't wrap moved left.
    const std::vector<uint8_t> bounded = layoutDialog({
        {0x0, {10, 10, 40, 8}, 0x82, u"Top"},
        {0x2, {60, 10, 40, 8}, 0x82, u"Side"},
        {0x0, {10, 30, 40, 14}, 0x80, u"Below"},
        {0x3, {10, 60, 30, 10}, 0x80, u"Box"},
        {0xc, {60, 80, 20, 8}, 0x82, u"Nowrap"},
        {0x0, {90, 80, 40, 8}, 0x82, u"Next"},
    });
    const std::string boxTitle = "Check this box here";
    const std::map<TranslationKey, std::string> bounds = {
        {{"yahtzee.exe", "dialog 9.1", ""}, many},
        {{"yahtzee.exe", "dialog 9.2", ""}, "Side text, rather long"},
        {{"yahtzee.exe", "dialog 9.4", ""}, boxTitle},
        {{"yahtzee.exe", "dialog 9.5", ""}, "A label that doesn't wrap"},
    };
    CHECK(!adapter->fill(kProgram, test::resourceProgram({{{5, 9}, bounded}}), bounds, out, nullptr));
    CHECK(!readDialogLayout(readBack(out).resources.at({5, 9}), layout) && layout.controls.size() == 6);
    if (layout.controls.size() == 6) {
        const auto &b = layout.controls;
        CHECK(b[0].box.x == 7 && b[0].box.width == 51 && b[0].box.height == 19);
        CHECK(b[1].box.x == 60 && b[1].box.width == 40 && b[1].box.height > 8); // wrapped, not rightwards
        CHECK(fitsDrawn(boxTitle, b[3].box, 18, false) && b[3].box.x == 10);
        CHECK(!fitsDrawn(boxTitle, {10, 60, b[3].box.width - 1, 10}, 18, false));
        CHECK(b[4].box.x < 60 && b[4].box.x + b[4].box.width == 88 && b[4].box.height == 8);
        CHECK(layout.box.width == 200);
    }
    files.files[std::string(kProgram)] = test::resourceProgram({{{5, 9}, bounded}});
    std::vector<std::string> unfit;
    for (const TranslationOverflow &line : adapter->overlong(files, {}, bounds))
        unfit.push_back(line.key.key);
    CHECK((unfit == std::vector<std::string>{"dialog 9.1"}));

    const std::string tooLong(120, 'w');
    CHECK(!adapter->fill(kProgram, test::resourceProgram({{{5, 9}, lone}}),
                         {{{"yahtzee.exe", "dialog 9.1", ""}, tooLong}}, out, nullptr));
    CHECK(!readDialogLayout(readBack(out).resources.at({5, 9}), layout) && layout.box.width == 200);
    files.files[std::string(kProgram)] = test::resourceProgram({{{5, 9}, lone}});
    CHECK(adapter->overlong(files, {}, {{{"yahtzee.exe", "dialog 9.1", ""}, tooLong}}).size() == 1);
    CHECK(adapter->overlong(files, {}, {{{"yahtzee.exe", "dialog 9.1", ""}, longLine}}).empty());
}

// A combo box's lines as its closed field shows the one picked: 60 units
// of 2 pixels, less 4 before and the arrow's 18 and 2 after, are 96.
void testComboLines(const stdfs::path &) {
    const std::vector<uint8_t> combo = layoutDialog({{0x3, {10, 10, 60, 50}, 0x85, u""}});
    Files files;
    files.files[std::string(kProgram)] = test::resourceProgram(
        {{{5, 9}, combo}, {{240, 9}, writeDialogInit({{1, 0x403, "Computer"}, {1, 0x403, "Me"}})}});
    const auto adapter = translationAdapter();
    const TranslationKey first{"yahtzee.exe", "combo 9.0", ""};
    const std::string fits = "Ordinateur";
    const std::string wide = "L'ordinateur de la maison, le plus fort";
    CHECK(kDialogFont.measure(fits) <= 96 && kDialogFont.measure(wide) > 96);
    CHECK(adapter->overlong(files, {}, {{first, fits}}).empty());
    const std::vector<TranslationOverflow> told =
        adapter->overlong(files, {}, {{first, wide}, {{"yahtzee.exe", "combo 9.1", ""}, "Moi"}});
    CHECK(told.size() == 1);
    if (told.size() == 1) {
        CHECK(told[0].key == first);
        CHECK(told[0].detail ==
              std::to_string(kDialogFont.measure(wide)) + " pixels wide, the combo box's field shows 96: its end cut");
    }
}

// A pack whose font.ttf can't be read: a dialog it writes is measured
// with the pack's letters, so it isn't written.
void testDialogLettersFail(const stdfs::path &dir) {
    const stdfs::path pack = dir / "pack";
    test::put(pack / "reluva.mod.ini",
              bytesOf("[mod]\nschema = 1\nid = test-yahtzee\nname = Test\nversion = 1\n"
                      "type = translation\n\n[compatibility]\nengine = yahtzee\ngame = yahtzee\n\n"
                      "[translation]\nlanguage = ru\n"));
    test::put(pack / "font.ttf", bytesOf("not a font"));
    test::put(pack / "yahtzee.tsv", bytesOf("file\tkey\tcolumn\tenglish\ttranslation\n"));
    TranslationPack read;
    CHECK(!readTranslationFolder(pack, read));
    const Files files = gameFiles();
    const auto adapter = translationAdapter()->forPack(read, files);
    std::vector<uint8_t> out;
    CHECK(adapter->fill(kProgram, program(), {{{"yahtzee.exe", "dialog 376.0", ""}, "Имена"}}, out, nullptr));
    CHECK(!adapter->fill(kProgram, program(), {{{"yahtzee.exe", "1004", ""}, "Выход"}}, out, nullptr));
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
    test::put(pack / "reluva.tsv", bytesOf("file\tkey\tcolumn\tenglish\ttranslation\n"
                                           "reluva.txt\tCancel\t\tCancel\tОтмена\n"));
    TranslatedPrograms out;
    std::vector<std::string> log;
    CHECK(!translatePrograms(game, nullptr, pack, log, out));
    CHECK(out.codePage == text::CodePage::kWindows1251);
    CHECK(out.own.size() == 1 && out.own.at("Cancel") == "Отмена" && out.help.empty());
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

// Reluva's own lines and the help's words, beside the programs' (T42).
void testOwnText(const stdfs::path &dir) {
    const std::vector<std::string_view> lines = ownLines();
    for (const std::string_view line :
         {"Save Game", "A save with this name already exists.", "Yahtzee Help", "Illustration unavailable.", "Close"})
        CHECK(std::count(lines.begin(), lines.end(), line) == 1);
    // Each line once: a line twice would be two of the table's rows for one key.
    std::vector<std::string_view> sorted = lines;
    std::stable_sort(sorted.begin(), sorted.end());
    CHECK(std::adjacent_find(sorted.begin(), sorted.end()) == sorted.end());
    Files files = gameFiles();
    files.files[std::string(kOwnTextFile)] = bytesOf(ownTextFile(lines));
    files.files[std::string(kHelpTextFile)] =
        bytesOf("# english\ntopic 1 title\tRules\ntopic 1 paragraph 1\tSee {link 2}Scoring{/link}.\n");
    const auto adapter = translationAdapter();
    const std::map<std::string, std::string> text = byKey(adapter->text(files));
    CHECK(text.size() == 12 + lines.size() + 2);
    CHECK(text.at("reluva.txt Save Game") == "Save Game");
    CHECK(text.at("reluva-help.txt topic 1 paragraph 1") == "See {link 2}Scoring{/link}.");
    CHECK(adapter->table(kOwnTextFile) == "reluva.tsv");
    CHECK(adapter->table(kHelpTextFile) == "help.tsv");

    // Filled in UTF-8, whatever the pack's code page: Reluva draws them.
    const std::map<TranslationKey, std::string> applied = {
        {{std::string(kOwnTextFile), "Save Game", ""}, "Сохранить"},
        {{std::string(kOwnTextFile), "Load Game", ""}, "Two\tcells"},
        {{std::string(kHelpTextFile), "topic 1 title", ""}, "Правила"},
        {{std::string(kHelpTextFile), "topic 1 paragraph 1", ""}, "Очки"},
    };
    std::vector<uint8_t> out;
    size_t filled = 0;
    CHECK(!adapter->fill(kOwnTextFile, files.files[std::string(kOwnTextFile)], applied, out, &filled));
    CHECK(filled == 1);
    const auto own = readOwnText(std::string_view(reinterpret_cast<const char *>(out.data()), out.size()));
    CHECK(own.size() == 1 && own.at("Save Game") == "Сохранить");
    CHECK(!adapter->fill(kHelpTextFile, files.files[std::string(kHelpTextFile)], applied, out, &filled));
    CHECK(filled == 1);
    const std::string help(out.begin(), out.end());
    CHECK(helpTranslated(help) && readHelpWords(help).at("topic 1 title") == "Правила" &&
          !readHelpWords(help).contains("topic 1 paragraph 1"));
    std::set<std::string> unfit;
    for (const TranslationOverflow &o : adapter->overlong(files, adapter->text(files), applied))
        if (o.key.file == kOwnTextFile || o.key.file == kHelpTextFile)
            unfit.insert(o.key.file + " " + o.key.key);
    CHECK((unfit == std::set<std::string>{"reluva.txt Load Game", "reluva-help.txt topic 1 paragraph 1"}));

    // The game's folder gives both, the help's only with YAHTZEE.HLP.
    const stdfs::path game = dir / "game";
    test::put(game / "YAHTZEE.EXE", program());
    const auto folder = programFiles(game);
    CHECK((folder->list() == std::vector<std::string>{"yahtzee.exe", "reluva.txt"}));
    std::vector<uint8_t> bytes;
    CHECK(!folder->read(kOwnTextFile, bytes) && bytes == bytesOf(ownTextFile(lines)));
    CHECK(!folder->has(kHelpTextFile) && folder->read(kHelpTextFile, bytes));
    test::put(game / "YAHTZEE.HLP", bytesOf("not a help"));
    // One that isn't a help gives no words: the adapter lists none.
    CHECK(folder->has(kHelpTextFile) && folder->read(kHelpTextFile, bytes));
    const auto listed = adapter->text(*folder);
    CHECK(std::count_if(listed.begin(), listed.end(), [](const TranslatableText &t) {
              return t.key.file == kOwnTextFile;
          }) == std::ptrdiff_t(lines.size()));
    CHECK(std::none_of(listed.begin(), listed.end(),
                       [](const TranslatableText &t) { return t.key.file == kHelpTextFile; }));
}

// A line of letters `font` draws exactly `width` pixels wide, of two kinds
// of letter: so a room's last pixel is tried.
std::string ofWidth(const font::RasterFont &font, int width) {
    const std::string_view kinds = "Mmil.";
    for (const char wide : kinds)
        for (const char narrow : kinds)
            for (int n = 0; n <= width; ++n) {
                std::string line(size_t(n), wide);
                while (font.measure(line) < width)
                    line += narrow;
                if (font.measure(line) == width)
                    return line;
                if (font.measure(std::string(size_t(n + 1), wide)) > width)
                    break;
            }
    return {};
}

// Reluva's own lines held to where they're drawn (T69): the Save and Load
// dialog's in its fonts, to the pixel; the help viewer's at 6 pixels a
// letter, or 12 for its large lines, or cut to so many letters.
void testOwnTextRooms(const stdfs::path &) {
    Files files = gameFiles();
    files.files[std::string(kOwnTextFile)] = bytesOf(ownTextFile(ownLines()));
    const auto adapter = translationAdapter();
    const std::vector<TranslatableText> text = adapter->text(files);
    const auto told = [&](std::string_view english, const std::string &written) {
        const std::vector<TranslationOverflow> found =
            adapter->overlong(files, text, {{{std::string(kOwnTextFile), std::string(english), ""}, written}});
        return found.size() == 1 ? found[0].detail : found.empty() ? std::string("fits") : std::string("other");
    };
    struct Room {
        std::string_view english;
        const font::RasterFont *font;
        int room;
    };
    const Room kDialog[] = {
        {"Save Game", &kDialogTitleFont, 374},
        {"Load Game", &kDialogTitleFont, 374},
        {"No saved games", &kDialogFont, 360},
        {"File name", &kDialogFont, 370},
        {"Enter a valid filename.", &kDialogFont, 370},
        {"Choose an existing saved game.", &kDialogFont, 370},
        {"A save with this name already exists.", &kDialogFont, 370},
        {"Cancel", &kDialogFont, 78},
        {"Replace", &kDialogFont, 78},
        {"Save", &kDialogFont, 78},
        {"Load", &kDialogFont, 78},
    };
    for (const Room &r : kDialog) {
        const std::string fits = ofWidth(*r.font, r.room);
        const std::string over = ofWidth(*r.font, r.room + 1);
        CHECK(!fits.empty() && !over.empty());
        CHECK(told(r.english, fits) == "fits");
        CHECK(told(r.english, over).find(std::to_string(r.room + 1) + " pixels wide, ") == 0);
    }
    CHECK(told("Save Game", ofWidth(kDialogTitleFont, 375)) == "375 pixels wide, the dialog's title holds 374");
    CHECK(told("Cancel", ofWidth(kDialogFont, 79)) == "79 pixels wide, the button holds 78");
    // The bold title takes more than the same letters in the dialog's font.
    const std::string plain = ofWidth(kDialogFont, 374);
    CHECK(told("No saved games", plain) != "fits" && told("Save Game", plain) != "fits");

    struct ViewerRoom {
        std::string_view english;
        int advance; // a letter's pixels
        int room;
    };
    const ViewerRoom kViewer[] = {
        {"Check that the save folder is writable.", 6, 540},
        {"Saved for print", 12, 540},
        {"Couldn't save for print", 12, 540},
        {"Open this HTML file in a browser and choose Print.", 6, 540},
        {"Done", 6, 90},
        {"Contents", 6, 79},
        {"Index", 6, 79},
        {"Find", 6, 79},
        {"Type a keyword", 6, 587},
        {"Search help text", 6, 587},
        {"No matching topics", 6, 576},
        {"Up/Down, Enter: read   Esc: close", 6, 499},
        {"Save for Print", 6, 116},
        {"Back", 6, 80},
        {"Topics", 6, 85},
        {"Close", 6, 93},
        {"Tab/Enter: follow link", 6, 135},
    };
    for (const ViewerRoom &r : kViewer) {
        const size_t letters = size_t(r.room / r.advance);
        CHECK(told(r.english, std::string(letters, 'x')) == "fits");
        CHECK(told(r.english, std::string(letters + 1, 'x')) != "fits");
    }
    // By letters, not bytes: Ж is two.
    CHECK(told("Close", "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ") == "fits");
    CHECK(told("Close", "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ") == "96 pixels wide, the button holds 93");
    CHECK(told("Saved for print", std::string(46, 'x')) == "552 pixels wide, the print box's line holds 540");
    // The help's title is cut, not measured.
    CHECK(told("Yahtzee Help", std::string(49, 'x')) == "fits");
    CHECK(told("Yahtzee Help", std::string(50, 'x')) ==
          "50 letters, the help's title shows its first 49: the rest is cut");

    // Every line is held but the two never drawn.
    for (const std::string_view line : ownLines()) {
        const bool drawn = line != "Illustration unavailable." && line != "Tab: next link  Enter: follow";
        CHECK((told(line, std::string(200, 'x')) != "fits") == drawn);
    }
}
} // namespace

static const reluva::test::Suite kSuite("yahtzee.unit.translation", {
                                                                        {"text", testText},
                                                                        {"fill", testFill},
                                                                        {"conversions", testConversions},
                                                                        {"dialog labels", testDialogLabels},
                                                                        {"dialog letters", testDialogLettersFail},
                                                                        {"combo box lines", testComboLines},
                                                                        {"programs", testTranslatePrograms},
                                                                        {"own text", testOwnText},
                                                                        {"own text's rooms", testOwnTextRooms},
                                                                    });
