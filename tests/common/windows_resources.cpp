// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows programs' resources: a string table read from a DLL's
// resources (readPeStrings, and LoadStringA in the x86 emulator, in a
// translation's code page too), a
// dialog from them (DialogBoxParamA), the resources written again
// (replacePeResources) and the text of menus, dialogs and DLGINIT, and
// Windows Help files (.hlp): topics, text and pictures.
//
//   reluva-tests common.unit.windows_resources

#include "common/pe.h"
#include "common/resource_text.h"
#include "common/winhelp.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "graphics/help_viewer.h"
#include "tests/support/program_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdio>
#include <array>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;

namespace {

// Sixteen strings of table 34: "Go!" (529) and "Fünf" (543), the rest empty.
std::vector<uint8_t> stringTableDll() {
    std::array<std::u16string, 16> strings;
    strings[1] = u"Go!";
    strings[15] = u"F\u00fcnf";
    return test::stringTableProgram(34, strings);
}

void testPeStrings() {
    const std::vector<uint8_t> dll = stringTableDll();
    PeImage pe;
    CHECK(!parsePe(dll, pe));
    CHECK(pe.resourceRva == 0x1000 && pe.sections.size() == 1);
    std::map<uint32_t, std::string> strings;
    CHECK(!readPeStrings(dll, pe, strings));
    CHECK(strings.size() == 2 && strings[529] == "Go!" && strings[543] == "F\xc3\xbcnf");
    pe.resourceRva = 0;
    CHECK(readPeStrings(dll, pe, strings));
}

// The tables written again in a section of their own (replacePeStrings):
// read back, the rest of the file as it was, and Windows' own lookups
// finding them in the program as loaded.
void testPeStringsWritten() {
    const std::vector<uint8_t> dll = stringTableDll();
    std::vector<uint8_t> out;
    CHECK(!replacePeStrings(dll, {{529, "\xd0\xa3\xd1\x80\xd0\xb0"}, {530, "\xf0\x9f\x9a\x97 2"}}, out));
    PeImage pe;
    CHECK(!parsePe(out, pe));
    CHECK(pe.sections.size() == 2 && pe.sections[1].name == ".rstr");
    CHECK(pe.resourceRva == pe.sections[1].virtualAddress && pe.resourceRva == 0x2000);
    CHECK(out.size() > dll.size() && std::equal(dll.begin() + 0x200, dll.end(), out.begin() + 0x200));
    std::map<uint32_t, std::string> strings;
    CHECK(!readPeStrings(out, pe, strings));
    CHECK(strings.size() == 3 && strings[529] == "\xd0\xa3\xd1\x80\xd0\xb0" && strings[530] == "\xf0\x9f\x9a\x97 2" &&
          strings[543] == "F\xc3\xbcnf");
    // A string whose table the file hasn't: nothing written.
    out.clear();
    CHECK(replacePeStrings(dll, {{100, "x"}}, out));
    CHECK(out.empty());
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    const x86::Win32Process::Module *module = nullptr;
    CHECK(!replacePeStrings(dll, {{529, "Hop"}}, out));
    CHECK(!process.load("strings.dll", out, module) && module);
    if (!module)
        return;
    uint32_t result = 0;
    const uint32_t buffer = process.memory().alloc(16);
    CHECK(!cpu.call(process.standIn("USER32.dll", "LoadStringA"), {module->base, 529, buffer, 16}, result));
    CHECK(result == 3 && cpu.string(buffer) == "Hop");
}

void testMappedResources() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    const x86::Win32Process::Module *module = nullptr;
    const Error error = process.load("strings.dll", stringTableDll(), module);
    CHECK(!error && module);
    if (!module)
        return;
    const auto call = [&](const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        CHECK(!cpu.call(process.standIn(dll, name), args, result));
        return result;
    };
    const uint32_t resource = call("KERNEL32.dll", "FindResourceA", {module->base, 34, 6});
    CHECK(resource != 0);
    CHECK(call("KERNEL32.dll", "SizeofResource", {module->base, resource}) == 46); // 16 lengths, 7 letters
    const uint32_t data = call("KERNEL32.dll", "LoadResource", {module->base, resource});
    CHECK(data == module->base + 0x1060);
    CHECK(call("KERNEL32.dll", "LockResource", {data}) == data);
    CHECK(call("KERNEL32.dll", "FindResourceA", {module->base, 35, 6}) == 0);
    CHECK(call("KERNEL32.dll", "LoadResource", {module->base, module->base + 0x1100}) == 0);
    const uint32_t buffer = process.memory().alloc(16);
    CHECK(call("USER32.dll", "LoadStringA", {module->base, 529, buffer, 16}) == 3);
    CHECK(cpu.string(buffer) == "Go!");
    CHECK(call("USER32.dll", "LoadStringA", {module->base, 543, buffer, 3}) == 2);
    CHECK(cpu.string(buffer) == "F\xfc");
    CHECK(call("USER32.dll", "LoadStringA", {module->base, 528, buffer, 16}) == 0);
    CHECK(cpu.string(buffer).empty());
}

void testExtendedDialog() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    process.paintOnShow = true;
    const uint32_t dialog = process.memory().alloc(128);
    CHECK(dialog != 0);
    if (!dialog)
        return;
    cpu.write16(dialog, 1);
    cpu.write16(dialog + 2, 0xffff);
    cpu.write32(dialog + 12, 0x90000040); // WS_POPUP | WS_VISIBLE | DS_SETFONT
    cpu.write16(dialog + 16, 2);
    cpu.write16(dialog + 22, 120);
    cpu.write16(dialog + 24, 40);
    cpu.write16(dialog + 32, 8); // point size
    cpu.write16(dialog + 38, 'A');
    const uint32_t item = dialog + 44;
    cpu.write32(item + 8, 0x50010000); // WS_CHILD | WS_VISIBLE | WS_TABSTOP
    cpu.write16(item + 12, 10);
    cpu.write16(item + 14, 5);
    cpu.write16(item + 16, 40);
    cpu.write16(item + 18, 12);
    constexpr uint32_t kButtonId = 0x12345;
    cpu.write32(item + 20, kButtonId);
    cpu.write16(item + 24, 0xffff);
    cpu.write16(item + 26, 0x80); // button class ordinal
    cpu.write16(item + 28, 'B');
    const uint32_t otherItem = item + 36;
    constexpr uint32_t kOtherId = kButtonId + 1;
    cpu.write32(otherItem + 8, 0x50010000);
    cpu.write16(otherItem + 14, 20);
    cpu.write16(otherItem + 16, 40);
    cpu.write16(otherItem + 18, 12);
    cpu.write32(otherItem + 20, kOtherId);
    cpu.write16(otherItem + 24, 0xffff);
    cpu.write16(otherItem + 26, 0x80);
    cpu.write16(otherItem + 28, 'C');
    const uint32_t procedure = cpu.addNative("test!DialogProc", [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = 0;
        return 16u;
    });
    const auto create = process.standIn("USER32.dll", "CreateDialogIndirectParamA");
    uint32_t handle = 0;
    CHECK(!cpu.call(create, {0, dialog, 0, procedure, 0}, handle) && handle != 0);
    const auto *window = process.window(handle);
    CHECK(window && window->visible && window->width == 180 && window->height == 65);
    uint32_t button = 0;
    CHECK(!cpu.call(process.standIn("USER32.dll", "GetDlgItem"), {handle, kButtonId}, button) && button != 0);
    const auto *control = process.window(button);
    CHECK(control && control->className == "button" && control->title == "B");
    uint32_t other = 0;
    CHECK(!cpu.call(process.standIn("USER32.dll", "GetDlgItem"), {handle, kOtherId}, other) && other != 0);

    const auto message = process.memory().alloc(16);
    cpu.write32(message, handle);
    cpu.write32(message + 4, 0x100);
    cpu.write32(message + 8, 9);
    const auto navigate = process.standIn("USER32.dll", "IsDialogMessageA");
    const auto focus = process.standIn("USER32.dll", "GetFocus");
    uint32_t result = 0;
    CHECK(!cpu.call(navigate, {handle, message}, result) && result == 1);
    CHECK(!cpu.call(focus, {}, result) && result == button);
    CHECK(!cpu.call(navigate, {handle, message}, result) && result == 1);
    CHECK(!cpu.call(focus, {}, result) && result == other);
    process.key(0x10, 0x2a, true);
    CHECK(!cpu.call(navigate, {handle, message}, result) && result == 1);
    CHECK(!cpu.call(focus, {}, result) && result == button);
}

void testComboDropdown() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    const auto allocateString = [&](std::string_view value) {
        const uint32_t size = uint32_t(value.size() + 1);
        const uint32_t address = process.memory().alloc(size);
        cpu.writeString(address, value, size);
        return address;
    };
    constexpr uint32_t kChildVisibleDropdown = 0x50000002;
    constexpr uint32_t kEntryId = 25;
    uint32_t combo = 0;
    CHECK(!cpu.call(process.standIn("USER32.dll", "CreateWindowExA"),
                    {0, allocateString("ComboBox"), 0, kChildVisibleDropdown, 12, 14, 100, 80, 0, kEntryId, 0, 0},
                    combo) &&
          combo != 0);
    if (!combo)
        return;

    constexpr uint32_t kAddString = 0x143;
    constexpr uint32_t kGetCurSel = 0x147;
    constexpr uint32_t kSetCurSel = 0x14e;
    constexpr uint32_t kLButtonUp = 0x202;
    CHECK(process.sendMessage(combo, kAddString, 0, allocateString("First")) == 0);
    CHECK(process.sendMessage(combo, kAddString, 0, allocateString("Second")) == 1);
    CHECK(process.sendMessage(combo, kSetCurSel, 0, 0) == 0);
    int opened = 0;
    std::optional<size_t> answer;
    process.selectComboItem = [&](const auto &items, const auto &field, size_t selected) {
        CHECK((items == std::vector<std::string>{"First", "Second"}));
        CHECK((field == std::array{12, 14, 100, x86::Win32Process::kComboFieldHeight}));
        CHECK(selected == 0);
        ++opened;
        return answer;
    };
    process.sendMessage(combo, kLButtonUp, 0, 20);
    CHECK(opened == 0);
    process.sendMessage(combo, kLButtonUp, 0, 95);
    CHECK(opened == 1 && process.sendMessage(combo, kGetCurSel, 0, 0) == 0);
    answer = 1;
    process.sendMessage(combo, kLButtonUp, 0, 95);
    CHECK(opened == 2 && process.sendMessage(combo, kGetCurSel, 0, 0) == 1);
    CHECK(process.window(combo)->title == "Second");
}

// LoadStringA, as a program loaded in the emulator calls it.
void testLoadString() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    const x86::Win32Process::Module *m = nullptr;
    CHECK(!process.load("strings.dll", stringTableDll(), m) && m);
    if (!m)
        return;
    const uint32_t buffer = process.memory().alloc(16);
    uint32_t r = 0;
    auto load = [&](uint32_t id, uint32_t size) {
        CHECK(!cpu.call(process.provided("USER32.dll", "LoadStringA"), {m->base, id, buffer, size}, r));
        return r;
    };
    CHECK(load(529, 16) == 3 && cpu.string(buffer) == "Go!");
    CHECK(load(543, 16) == 4 && cpu.string(buffer) == "F\xfcnf"); // as Latin-1
    CHECK(load(543, 3) == 2 && cpu.string(buffer) == "F\xfc");
    CHECK(load(530, 16) == 0 && cpu.string(buffer).empty());
    CHECK(load(5, 16) == 0);
}

// A program run in a translation's code page: its ANSI code page, the
// conversions to and from Unicode, and its strings, in Windows-1251.
void testCodePages() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    std::array<std::u16string, 16> strings;
    strings[1] = u"\u0414\u0430"; // Да
    const x86::Win32Process::Module *m = nullptr;
    CHECK(!process.load("strings.dll", test::stringTableProgram(34, strings), m) && m);
    uint32_t r = 0;
    const auto call = [&](const char *dll, const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    };
    const uint32_t bytes = process.memory().alloc(16);
    const uint32_t wide = process.memory().alloc(32);
    // Windows-1252 as the game's own: Latin-1 both ways.
    CHECK(call("KERNEL32.dll", "GetACP", {}) == 1252);
    cpu.writeString(bytes, "\xe9", 16);
    CHECK(call("KERNEL32.dll", "MultiByteToWideChar", {0, 0, bytes, 1, wide, 16}) == 1 && cpu.read16(wide) == 0xe9);

    process.codePage = text::CodePage::kWindows1251;
    CHECK(call("KERNEL32.dll", "GetACP", {}) == 1251);
    CHECK(call("KERNEL32.dll", "IsValidCodePage", {1251}) == 1 && call("KERNEL32.dll", "IsValidCodePage", {1252}) == 0);
    CHECK(process.windowsCodePage() == 1251 && process.textToUtf8("\xc4\xe0") == "\u0414\u0430");
    cpu.writeString(bytes, "\xc4\xe0", 16);
    CHECK(call("KERNEL32.dll", "MultiByteToWideChar", {0, 0, bytes, 2, wide, 16}) == 2);
    CHECK(cpu.read16(wide) == 0x414 && cpu.read16(wide + 2) == 0x430);
    // Back, and a letter Windows-1251 hasn't as its default, told.
    cpu.write16(wide + 4, 0x4e00);
    const uint32_t used = process.memory().alloc(4);
    CHECK(call("KERNEL32.dll", "WideCharToMultiByte", {0, 0, wide, 3, bytes, 16, 0, used}) == 3);
    CHECK(cpu.read8(bytes) == 0xc4 && cpu.read8(bytes + 1) == 0xe0 && cpu.read8(bytes + 2) == '?');
    CHECK(cpu.read32(used) == 1);
    CHECK(call("USER32.dll", "LoadStringA", {m->base, 529, bytes, 16}) == 2 && cpu.string(bytes) == "\xc4\xe0");

    process.codePage = text::CodePage::kWindows1253;
    CHECK(call("KERNEL32.dll", "GetACP", {}) == 1253);
}

// A DLL whose resources hold one dialog, named PICK: an OK button and a
// Cancel one.
std::vector<uint8_t> dialogDll() {
    std::vector<uint8_t> f = stringTableDll();
    std::fill(f.begin() + 0x200, f.end(), 0);
    auto put16 = [&](size_t at, uint32_t v) {
        f[at] = uint8_t(v);
        f[at + 1] = uint8_t(v >> 8);
    };
    auto put32 = [&](size_t at, uint32_t v) {
        put16(at, v & 0xffff);
        put16(at + 2, v >> 16);
    };
    // The tree: type 5 -> the name "PICK" -> language 1033 -> a data entry.
    const size_t r = 0x200;
    put16(r + 14, 1);
    put32(r + 16, 5);
    put32(r + 20, 0x80000000 | 0x18);
    put16(r + 0x18 + 12, 1);                 // a named entry
    put32(r + 0x18 + 16, 0x80000000 | 0x70); // its name
    put32(r + 0x18 + 20, 0x80000000 | 0x30);
    put16(r + 0x30 + 14, 1);
    put32(r + 0x30 + 16, 1033);
    put32(r + 0x30 + 20, 0x48);
    put32(r + 0x48, 0x1080); // the template's RVA
    put32(r + 0x48 + 4, 0x80);
    put16(r + 0x70, 4);
    for (int k = 0; k < 4; ++k)
        put16(r + 0x72 + 2 * size_t(k), uint8_t("PICK"[k]));
    // The template: a caption, then two buttons, OK the default.
    size_t at = r + 0x80;
    auto word = [&](uint32_t v) {
        put16(at, v);
        at += 2;
    };
    auto dword = [&](uint32_t v) {
        put32(at, v);
        at += 4;
    };
    dword(0x80c80000);
    dword(0);
    word(2);
    for (uint32_t v : {0, 0, 100, 50})
        word(v);
    word(0);
    word(0);
    for (char ch : std::string("Pick"))
        word(uint8_t(ch));
    word(0);
    for (const auto &[style, id] : {std::pair<uint32_t, uint32_t>{0x50010001, 1}, {0x50010000, 2}}) {
        at = (at + 3) & ~size_t(3);
        dword(style);
        dword(0);
        for (uint32_t v : {5, 5, 40, 14})
            word(v);
        word(id);
        word(0xffff);
        word(0x80); // Button
        for (char ch : std::string(id == 1 ? "OK" : "Cancel"))
            word(uint8_t(ch));
        word(0);
        word(0);
    }
    return f;
}

// DialogBoxParamA from a module's resources, the template found by name
// in any case, answered by its default button.
void testDialogResource() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    const x86::Win32Process::Module *m = nullptr;
    CHECK(!process.load("dialog.dll", dialogDll(), m) && m);
    if (!m)
        return;
    const uint32_t proc = cpu.addNative("test!PickProc", [&](x86::Cpu &c) {
        uint32_t v = 0;
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x110 ? 1 : 0;
        if (c.arg(1) == 0x111) // WM_COMMAND: ends with 10 more than the button
            CHECK(!c.call(process.provided("USER32.dll", "EndDialog"), {c.arg(0), 10 + (c.arg(2) & 0xffff)}, v));
        return 16u;
    });
    std::string caption;
    process.dialogBox = [&](const x86::Win32Process::DialogShown &d) {
        caption = d.caption;
        return 0u;
    };
    const uint32_t name = process.memory().alloc(8);
    cpu.writeString(name, "pick", 8);
    uint32_t r = 0;
    CHECK(!cpu.call(process.provided("USER32.dll", "DialogBoxParamA"), {m->base, name, 0, proc, 0}, r) && r == 11);
    CHECK(caption == "Pick");
    CHECK(!cpu.call(process.provided("USER32.dll", "DialogBoxParamA"), {m->base, 1, 0, proc, 0}, r) &&
          r == 0xffffffffu); // no dialog numbered 1
}

// The whole tree written again with one resource's data replaced: the
// rest as it was, a named one found by its name in the program as loaded.
void testResourcesWritten() {
    const std::vector<uint8_t> dll = dialogDll();
    PeImage pe;
    std::map<PeResourceId, std::vector<uint8_t>> before;
    CHECK(!parsePe(dll, pe) && !readPeResources(dll, pe, before));
    CHECK(before.empty()); // its one dialog is named, PICK
    std::vector<uint8_t> out;
    CHECK(replacePeResources(dll, {{{5, 1}, {1, 2}}}, out)); // no dialog 1
    CHECK(!replacePeResources(dll, {}, out));
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    const x86::Win32Process::Module *m = nullptr;
    CHECK(!process.load("dialog.dll", out, m) && m);
    if (m) {
        const uint32_t name = process.memory().alloc(8);
        cpu.writeString(name, "PICK", 8);
        uint32_t found = 0;
        CHECK(!cpu.call(process.provided("KERNEL32.dll", "FindResourceA"), {m->base, name, 5}, found) && found);
    }

    // A string table replaced, its language kept, the program's other
    // resources still read.
    const std::vector<uint8_t> strings = stringTableDll();
    CHECK(!parsePe(strings, pe) && !readPeResources(strings, pe, before));
    std::vector<uint8_t> table = before.at({6, 34});
    table[2 + 2] = 'N'; // "Go!" as "No!"
    CHECK(!replacePeResources(strings, {{PeResourceId{6, 34}, table}}, out));
    std::map<PeResourceId, std::vector<uint8_t>> after;
    CHECK(!parsePe(out, pe) && !readPeResources(out, pe, after));
    CHECK(after.size() == 1 && after[PeResourceId(6, 34)] == table);
    std::map<uint32_t, std::string> read;
    CHECK(!readPeStrings(out, pe, read) && read[529] == "No!" && read[543] == "F\xc3\xbcnf");
}

std::vector<uint8_t> utf16Template(std::initializer_list<uint32_t> words) {
    std::vector<uint8_t> out;
    for (const uint32_t w : words) {
        out.push_back(uint8_t(w));
        out.push_back(uint8_t(w >> 8));
    }
    return out;
}

void addText(std::vector<uint8_t> &out, std::u16string_view text) {
    for (const char16_t c : text) {
        out.push_back(uint8_t(c));
        out.push_back(uint8_t(c >> 8));
    }
    out.push_back(0);
    out.push_back(0);
}

// A menu bar: Game (New, a separator, Exit) and Help (About), each
// popup's last item marked, the bar's last popup too.
std::vector<uint8_t> menuTemplate() {
    std::vector<uint8_t> m = utf16Template({0, 0});
    auto item = [&m](uint32_t flags, int command, std::u16string_view text) {
        const std::vector<uint8_t> head = utf16Template({flags});
        m.insert(m.end(), head.begin(), head.end());
        if (command >= 0) {
            const std::vector<uint8_t> id = utf16Template({uint32_t(command)});
            m.insert(m.end(), id.begin(), id.end());
        }
        addText(m, text);
    };
    item(0x10, -1, u"&Game");
    item(0, 101, u"&New");
    item(0x800, 0, u"");
    item(0x80, 102, u"E&xit");
    item(0x90, -1, u"&Help");
    item(0x80, 103, u"&About");
    return m;
}

void testMenuText() {
    const std::vector<uint8_t> menu = menuTemplate();
    std::vector<std::string> text;
    CHECK(!readMenuText(menu, text));
    CHECK((text == std::vector<std::string>{"&Game", "&New", "", "E&xit", "&Help", "&About"}));
    std::vector<uint8_t> out;
    CHECK(!writeMenuText(menu, text, out) && out == menu);
    CHECK(!writeMenuText(menu, {"&Игра", "&Новая", "", "В&ыход", "&Справка", "&О программе"}, out));
    CHECK(!readMenuText(out, text) && text[1] == "&Новая" && text[5] == "&О программе" && text.size() == 6);
    CHECK(writeMenuText(menu, {"one"}, out));
    // Cut short, in its last item's text.
    CHECK(readMenuText(std::vector<uint8_t>(menu.begin(), menu.end() - 4), text));
}

// The PICK dialog's template, as dialogDll has it.
std::vector<uint8_t> pickTemplate() {
    const std::vector<uint8_t> dll = dialogDll();
    return {dll.begin() + 0x280, dll.begin() + 0x300};
}

void testDialogText() {
    const std::vector<uint8_t> dialog = pickTemplate();
    std::vector<std::string> text;
    CHECK(!readDialogText(dialog, text));
    CHECK((text == std::vector<std::string>{"Pick", "OK", "Cancel"}));
    std::vector<uint8_t> out;
    CHECK(!writeDialogText(dialog, text, out));
    CHECK(out.size() <= dialog.size() && std::equal(out.begin(), out.end(), dialog.begin()));
    // Longer text: the items after it move, still each on a 4-byte boundary.
    CHECK(!writeDialogText(dialog, {"Choose one", "Ja", "Abbrechen"}, out));
    CHECK(!readDialogText(out, text) && (text == std::vector<std::string>{"Choose one", "Ja", "Abbrechen"}));
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    const uint32_t at = process.memory().alloc(uint32_t(out.size()));
    for (size_t i = 0; i < out.size(); ++i)
        cpu.write8(at + uint32_t(i), out[i]);
    uint32_t handle = 0;
    CHECK(!cpu.call(process.standIn("USER32.dll", "CreateDialogIndirectParamA"), {0, at, 0, 0, 0}, handle) && handle);
    uint32_t cancel = 0;
    CHECK(!cpu.call(process.standIn("USER32.dll", "GetDlgItem"), {handle, 2}, cancel) && cancel);
    CHECK(process.window(handle) && process.window(handle)->title == "Choose one");
    CHECK(process.window(cancel) && process.window(cancel)->title == "Abbrechen");
    CHECK(writeDialogText(dialog, {"Pick", "OK"}, out));

    // An extended template, with a font, and an icon's title given as a number.
    std::vector<uint8_t> ex = utf16Template({1, 0xffff, 0, 0, 0, 0, 0x40, 0x80c8, 2, 0, 0, 100, 50, 0, 0});
    addText(ex, u"Box");
    const std::vector<uint8_t> font = utf16Template({8, 400, 0});
    ex.insert(ex.end(), font.begin(), font.end());
    addText(ex, u"MS Sans Serif");
    for (const auto &[title, number] : {std::pair<std::u16string_view, bool>{u"", true}, {u"Hello", false}}) {
        while (ex.size() % 4)
            ex.push_back(0);
        const std::vector<uint8_t> fixed = utf16Template({0, 0, 0, 0, 0, 0x5000, 1, 2, 30, 10, 7, 0, 0xffff, 0x82});
        ex.insert(ex.end(), fixed.begin(), fixed.end());
        if (number) {
            const std::vector<uint8_t> icon = utf16Template({0xffff, 42});
            ex.insert(ex.end(), icon.begin(), icon.end());
        } else {
            addText(ex, title);
        }
        ex.push_back(0); // no creation data
        ex.push_back(0);
    }
    CHECK(!readDialogText(ex, text) && (text == std::vector<std::string>{"Box", "", "Hello"}));
    CHECK(!writeDialogText(ex, {"Kasten", "", "Hallo"}, out));
    CHECK(!readDialogText(out, text) && (text == std::vector<std::string>{"Kasten", "", "Hallo"}));
    CHECK(std::search(out.begin(), out.end(), font.begin(), font.end()) != out.end()); // the font kept
    CHECK(writeDialogText(ex, {"Kasten", "Icon", "Hallo"}, out));                      // a number's place with text
    CHECK(readDialogText(std::vector<uint8_t>(ex.begin(), ex.begin() + 40), text));
}

// A Windows 3 template (an NE program's, T50): 8-bit text in its code
// page, a class by its number or name, an icon's title by number.
void testWin3DialogText() {
    const auto string = [](std::vector<uint8_t> &out, std::string_view text) {
        out.insert(out.end(), text.begin(), text.end());
        out.push_back(0);
    };
    std::vector<uint8_t> dialog = {0x80, 0, 0xc8, 0, 2, 10, 0, 10, 0, 150, 0, 110, 0, 0, 0};
    string(dialog, "Open Hill");
    const std::vector<uint8_t> place = {5, 0, 5, 0, 60, 0, 10, 0, 0x90, 1, 0, 0, 2, 0x50};
    dialog.insert(dialog.end(), place.begin(), place.end());
    dialog.push_back(0x82); // STATIC
    string(dialog, "File &Name");
    dialog.push_back(0);
    dialog.insert(dialog.end(), place.begin(), place.end());
    string(dialog, "MYCLASS");
    dialog.insert(dialog.end(), {0xff, 7, 0}); // icon 7
    dialog.insert(dialog.end(), {2, 0xaa, 0xbb});
    std::vector<std::string> text;
    CHECK(!readWin3DialogText(dialog, text) && (text == std::vector<std::string>{"Open Hill", "File &Name", ""}));
    std::vector<uint8_t> out;
    CHECK(!writeWin3DialogText(dialog, text, out) && out == dialog);
    CHECK(!writeWin3DialogText(dialog, {"Ouvrir", "Nom du fichier \xe9", ""}, out));
    CHECK(!readWin3DialogText(out, text) && (text == std::vector<std::string>{"Ouvrir", "Nom du fichier \xe9", ""}));
    CHECK(std::equal(dialog.end() - 14, dialog.end(), out.end() - 14)); // the class, icon and data kept
    CHECK(writeWin3DialogText(dialog, {"Ouvrir", "Nom", "Icon"}, out));
    CHECK(writeWin3DialogText(dialog, {"Ouvrir", "Nom"}, out));
    CHECK(writeWin3DialogText(dialog, {std::string("Ou\0vrir", 7), "Nom", ""}, out));
    CHECK(readWin3DialogText(std::vector<uint8_t>(dialog.begin(), dialog.begin() + 30), text));
    // Its places (T63), for the check of what fits: a class by number
    // named, by name in lower case.
    DialogLayout layout;
    CHECK(!readWin3DialogLayout(dialog, layout) && layout.box.width == 150 && layout.controls.size() == 2);
    if (layout.controls.size() == 2) {
        const DialogLayout::Control &label = layout.controls[0];
        CHECK(label.className == "static" && label.id == 400 && label.style == 0x50020000);
        CHECK(label.box.x == 5 && label.box.width == 60 && label.box.height == 10);
        CHECK(layout.controls[1].className == "myclass");
    }
    CHECK(readWin3DialogLayout(std::vector<uint8_t>(dialog.begin(), dialog.begin() + 30), layout));
}

// A template's places and classes read and written (T41), as the
// emulator lays the dialog out.
void testDialogLayout() {
    const std::vector<uint8_t> dialog = pickTemplate();
    DialogLayout layout;
    CHECK(!readDialogLayout(dialog, layout));
    CHECK(layout.controls.size() == 2);
    if (layout.controls.size() != 2)
        return;
    CHECK(layout.controls[0].className == "button" && layout.controls[1].className == "button");
    std::vector<uint8_t> out;
    CHECK(!writeDialogLayout(dialog, layout, out) && out == dialog);
    layout.box.width += 20;
    layout.controls[1].box = {3, 4, 50, 16};
    CHECK(!writeDialogLayout(dialog, layout, out) && out.size() == dialog.size());
    DialogLayout again;
    CHECK(!readDialogLayout(out, again) && again.box.width == layout.box.width);
    CHECK(again.controls[1].box.x == 3 && again.controls[1].box.y == 4 && again.controls[1].box.width == 50 &&
          again.controls[1].box.height == 16);
    CHECK(again.controls[0].box.x == layout.controls[0].box.x);
    std::vector<std::string> text;
    CHECK(!readDialogText(out, text) && (text == std::vector<std::string>{"Pick", "OK", "Cancel"}));
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    const uint32_t at = process.memory().alloc(uint32_t(out.size()));
    for (size_t i = 0; i < out.size(); ++i)
        cpu.write8(at + uint32_t(i), out[i]);
    uint32_t handle = 0;
    CHECK(!cpu.call(process.standIn("USER32.dll", "CreateDialogIndirectParamA"), {0, at, 0, 0, 0}, handle) && handle);
    uint32_t cancel = 0;
    CHECK(!cpu.call(process.standIn("USER32.dll", "GetDlgItem"), {handle, 2}, cancel) && cancel);
    const int baseX = (layout.style & 0x40) ? 6 : 8;
    const int baseY = (layout.style & 0x40) ? 13 : 16;
    CHECK(process.window(cancel) && process.window(cancel)->x == 3 * baseX / 4 &&
          process.window(cancel)->width == 50 * baseX / 4 && process.window(cancel)->height == 16 * baseY / 8);
    CHECK(process.window(handle) && process.window(handle)->width == layout.box.width * baseX / 4);

    // An extended template with a font; a count that differs, a template cut short.
    std::vector<uint8_t> ex = utf16Template({1, 0xffff, 0, 0, 0, 0, 0x40, 0x80c8, 1, 5, 6, 100, 50, 0, 0});
    addText(ex, u"Box");
    const std::vector<uint8_t> font = utf16Template({8, 400, 0});
    ex.insert(ex.end(), font.begin(), font.end());
    addText(ex, u"MS Sans Serif");
    while (ex.size() % 4)
        ex.push_back(0);
    const std::vector<uint8_t> fixed = utf16Template({0, 0, 0, 0, 3, 0x5000, 1, 2, 30, 10, 7, 0});
    ex.insert(ex.end(), fixed.begin(), fixed.end());
    addText(ex, u"Edit");
    addText(ex, u"Hello");
    ex.push_back(0);
    ex.push_back(0);
    CHECK(!readDialogLayout(ex, layout) && layout.style == 0x80c80040 && layout.controls.size() == 1);
    CHECK(layout.box.x == 5 && layout.box.y == 6 && layout.box.width == 100 && layout.box.height == 50);
    if (layout.controls.size() == 1) {
        const DialogLayout::Control &edit = layout.controls[0];
        CHECK(edit.className == "edit" && edit.style == 0x50000003 && edit.id == 7);
        CHECK(edit.box.x == 1 && edit.box.y == 2 && edit.box.width == 30 && edit.box.height == 10);
        layout.controls[0].box.width = -1;
        CHECK(!writeDialogLayout(ex, layout, out) && !readDialogLayout(out, again));
        CHECK(again.controls.size() == 1 && again.controls[0].box.width == -1 && again.controls[0].box.x == 1);
        CHECK(!readDialogText(out, text) && (text == std::vector<std::string>{"Box", "Hello"}));
    }
    layout.controls.push_back({});
    CHECK(writeDialogLayout(ex, layout, out));
    layout.controls.clear();
    CHECK(writeDialogLayout(ex, layout, out));
    // A predefined class by its number: 0x85 a combo box.
    std::vector<uint8_t> combo(ex.begin(), ex.end());
    const std::vector<uint8_t> edit = utf16Template({'E', 'd', 'i', 't', 0});
    const auto editAt = std::search(combo.begin(), combo.end(), edit.begin(), edit.end());
    CHECK(editAt != combo.end());
    if (editAt != combo.end()) {
        const std::vector<uint8_t> number = utf16Template({0xffff, 0x85});
        combo.erase(editAt, editAt + ptrdiff_t(edit.size()));
        combo.insert(combo.begin() + (editAt - combo.begin()), number.begin(), number.end());
        CHECK(!readDialogLayout(combo, layout) && layout.controls.size() == 1 &&
              layout.controls[0].className == "combobox");
    }
    CHECK(readDialogLayout(std::vector<uint8_t>(ex.begin(), ex.end() - 6), layout));
    CHECK(readDialogLayout({}, layout));
}

void testDialogInit() {
    const std::vector<DialogInitEntry> entries = {{0x4b7, 0x403, "---"}, {0x4b7, 0x403, "Player-1"}};
    const std::vector<uint8_t> init = writeDialogInit(entries);
    const uint8_t first[] = {0xb7, 0x04, 0x03, 0x04, 4, 0, 0, 0, '-', '-', '-', 0};
    CHECK(init.size() == 12 + 17 + 2 && std::equal(first, first + 12, init.begin()));
    std::vector<DialogInitEntry> read;
    CHECK(!readDialogInit(init, read) && read.size() == 2 && read[1].data == "Player-1" && read[1].control == 0x4b7 &&
          read[1].message == 0x403);
    CHECK(readDialogInit(std::vector<uint8_t>(init.begin(), init.end() - 2), read)); // no end
    CHECK(readDialogInit(std::vector<uint8_t>(init.begin(), init.begin() + 10), read));
}

// A Windows Help file made here: its directory (a B+ tree of one leaf),
// |SYSTEM, and |TOPIC uncompressed with one topic of two records.
void testWinHelp() {
    // The help compiler's LZ77: 'a' as it is, then three more from one back.
    const uint8_t packed[] = {0x02, 'a', 0x00, 0x00, 'b'};
    const std::vector<uint8_t> unpacked = winhelp::decompressLz77(packed, sizeof packed);
    CHECK(std::string(unpacked.begin(), unpacked.end()) == "aaaab");

    std::vector<uint8_t> f(16, 0);
    auto u8 = [&](uint32_t v) { f.push_back(uint8_t(v)); };
    auto u16 = [&](uint32_t v) { u8(v & 0xFF), u8(v >> 8 & 0xFF); };
    auto u32 = [&](uint32_t v) { u16(v & 0xFFFF), u16(v >> 16); };
    auto bytes = [&](const std::string &s) { f.insert(f.end(), s.begin(), s.end()); };
    auto fileHeader = [&](uint32_t used) { u32(used), u32(used), u8(0); };

    const uint32_t system = uint32_t(f.size());
    fileHeader(12);
    u16(0x036C), u16(33), u16(1), u32(0), u16(0); // version 4 (minor 33), not compressed

    // A topic with a font change, Windows apostrophe, and Western European accents.
    const uint32_t topic = uint32_t(f.size());
    const std::string ld2a("R\xe9sum\xe9\0", 7);
    constexpr char kText[] = "Hello\0 world\x92s r\xe9sum\xe9 f\xfcr Gr\xfc\xdf"
                             "e\0\0";
    const std::string ld2b(kText, sizeof(kText) - 1);
    const std::vector<uint8_t> ld1b = {0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00,
                                       0x00, 0x00, 0x80, 0x01, 0x00, 0x82, 0xFF};
    const uint32_t first = 12;
    const uint32_t second = first + 21 + 28 + uint32_t(ld2a.size());
    const uint32_t topicBytes = 12 + (second - 12) + 21 + uint32_t(ld1b.size() + ld2b.size());
    fileHeader(topicBytes);
    u32(0xFFFFFFFF), u32(first), u32(first); // the block's header
    u32(21 + 28 + uint32_t(ld2a.size())), u32(uint32_t(ld2a.size())), u32(0xFFFFFFFF), u32(second), u32(21 + 28);
    u8(0x02);
    u32(0), u32(0xFFFFFFFF), u32(0xFFFFFFFF), u32(0), u32(0xFFFFFFFF), u32(0xFFFFFFFF), u32(0xFFFFFFFF);
    bytes(ld2a);
    u32(21 + uint32_t(ld1b.size() + ld2b.size())), u32(uint32_t(ld2b.size())), u32(first), u32(0xFFFFFFFF),
        u32(21 + uint32_t(ld1b.size()));
    u8(0x20);
    f.insert(f.end(), ld1b.begin(), ld1b.end());
    bytes(ld2b);

    // A picture: one 2 x 2 DIB of 8 bits a pixel, two colours, its rows
    // (bottom first, 4 bytes each) packed in runs.
    const uint32_t bm0 = uint32_t(f.size());
    const std::vector<uint8_t> runs = {0x82, 1, 0, 2, 0, 0x82, 0, 1, 2, 0}; // 1 0 | 0 0 ; 0 1 | 0 0
    fileHeader(uint32_t(8 + 28 + 8 + runs.size()));
    u16(0x506C), u16(1), u32(8);
    u8(6), u8(1);                           // a DIB, packed in runs
    u16(0), u16(0);                         // resolution
    u8(2), u8(16);                          // 1 plane, 8 bits
    u16(4), u16(4), u16(4), u16(0);         // 2 x 2, 2 colours used, 0 important
    u16(uint32_t(runs.size()) * 2), u16(0); // the packed size, no hot spots
    u32(2 + 18 + 8 + 8), u32(0);            // the data after the colours
    u32(0x0000FF), u32(0x00FF00);           // blue, green (B, G, R, 0)
    f.insert(f.end(), runs.begin(), runs.end());
    CHECK(winhelp::unpackRuns(runs.data(), runs.size()) == std::vector<uint8_t>({1, 0, 0, 0, 0, 1, 0, 0}));

    // The same picture inside one META_STRETCHDIB record (0x0f43).
    constexpr uint32_t kDrawBytes = 28 + 40 + 8 + 8;
    constexpr uint32_t kMetafileBytes = 18 + kDrawBytes + 6;
    const uint32_t bm1 = uint32_t(f.size());
    fileHeader(8 + 21 + kMetafileBytes);
    u16(0x506c), u16(1), u32(8);
    u8(8), u8(0), u8(16), u16(2), u16(2);
    u16(kMetafileBytes * 2), u16(kMetafileBytes * 2), u16(0), u32(21), u32(0);
    u16(1), u16(9), u16(0x0300), u32(kMetafileBytes / 2), u16(0), u32(kDrawBytes / 2), u16(0);
    u32(kDrawBytes / 2), u16(0x0f43), u32(0x00cc0020), u16(0);
    u16(2), u16(2), u16(0), u16(0);
    u16(2), u16(2), u16(0), u16(0);
    u32(40), u32(2), u32(2), u16(1), u16(8), u32(0), u32(8);
    u32(0), u32(0), u32(2), u32(0);
    u32(0x000000ff), u32(0x0000ff00);
    u32(1), u32(0x0100);
    u32(3), u16(0);

    const uint32_t directory = uint32_t(f.size());
    fileHeader(38 + 1024);
    u16(0x293B), u16(0x0402), u16(1024);
    bytes(std::string("z4\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16));
    u16(0), u16(0), u16(0), u16(0xFFFF), u16(1), u16(1), u32(4);
    const size_t page = f.size();
    u16(0), u16(4), u16(0xFFFF), u16(0xFFFF);
    bytes(std::string("|SYSTEM\0", 8)), u32(system);
    bytes(std::string("|TOPIC\0", 7)), u32(topic);
    bytes(std::string("|bm0\0", 5)), u32(bm0);
    bytes(std::string("|bm1\0", 5)), u32(bm1);
    f.resize(page + 1024, 0);

    const uint32_t header[4] = {0x00035F3F, directory, 0xFFFFFFFF, uint32_t(f.size())};
    for (int i = 0; i < 16; ++i)
        f[size_t(i)] = uint8_t(header[i / 4] >> (i % 4 * 8));

    std::vector<winhelp::Topic> topics;
    winhelp::Navigation navigation;
    CHECK(!winhelp::readHelp(f, topics, &navigation, "1 R\xe9sum\xe9\r\n"));
    CHECK(topics.size() == 1);
    if (topics.size() == 1) {
        CHECK(topics[0].title == "Résumé");
        CHECK(topics[0].text == "Hello world's résumé für Grüße");
    }
    CHECK(navigation.contents.size() == 1 && navigation.contents.front().label == "Résumé");
    // The picture: the bottom row first, so (0, 0) is the second row's.
    winhelp::Picture picture;
    std::vector<int> pictureNumbers;
    CHECK((!winhelp::listPictures(f, pictureNumbers) && pictureNumbers == std::vector<int>{0, 1}));
    CHECK(!winhelp::readPicture(f, 0, picture) && picture.width == 2 && picture.height == 2);
    if (picture.rgba.size() == 16) {
        CHECK(picture.rgba[0] == 0 && picture.rgba[1] == 0 && picture.rgba[2] == 255); // index 0: blue
        CHECK(picture.rgba[5] == 255 && picture.rgba[4] == 0);                         // index 1: green
        CHECK(picture.rgba[8] == 0 && picture.rgba[9] == 255 && picture.rgba[14] == 255);
    }
    const auto dib = picture.rgba;
    CHECK(!winhelp::readPicture(f, 1, picture) && picture.width == 2 && picture.height == 2 && picture.rgba == dib);
    CHECK(winhelp::readPicture(f, 2, picture)); // there's no |bm2
    CHECK(winhelp::plainText("a\x02"
                             "5\x02"
                             "b\x03"
                             "c\x01"
                             "7\x01") == "abc");
    // Yahtzee stores most headings in the topic body instead of its title record.
    f[topic + 9 + 12 + 21 + 28] = 0;
    HelpViewer viewer;
    CHECK(!viewer.load(f, "Help", true));
    viewer.open();
    CHECK(viewer.isOpen() && viewer.reading() == -1);
    Event enter;
    enter.type = EventType::kKeyDown;
    enter.key = key::kReturn;
    viewer.handle(enter);
    CHECK(viewer.reading() == 0);

    CHECK(!viewer.loadBrowser(f, "Help", {}));
    viewer.open();
    viewer.handle({.type = EventType::kKeyDown, .key = 'f', .mods = keymod::kCtrl});
    CHECK(viewer.wantsTextInput());
    viewer.handle(enter);
    CHECK(viewer.reading() == -1);
    viewer.handle({.type = EventType::kTextInput, .text = "RÉSUMÉ FÜR GRÜẞEç"});
    viewer.handle(enter);
    CHECK(viewer.reading() == -1);
    viewer.handle({.type = EventType::kKeyDown, .key = key::kBackspace});
    viewer.handle(enter);
    CHECK(viewer.reading() == 0 && !viewer.wantsTextInput());

    // A pack's words (T42): what's searched is theirs, not the English;
    // the viewer's own labels are as `say` gives them.
    const auto findIn = [&](HelpViewer &help, const char *query) {
        help.open();
        help.handle({.type = EventType::kKeyDown, .key = 'f', .mods = keymod::kCtrl});
        Event typed{.type = EventType::kTextInput};
        std::snprintf(typed.text, sizeof typed.text, "%s", query);
        help.handle(typed);
        help.handle(enter);
        return help.reading() == 0;
    };
    HelpViewer translated;
    translated.setWords({{"topic 1 paragraph 1", "Hallo Welt"}});
    CHECK(!translated.loadBrowser(f, "Help", {}));
    CHECK(findIn(translated, "HALLO"));
    HelpViewer again;
    again.setWords({{"topic 1 paragraph 1", "Hallo Welt"}});
    CHECK(!again.loadBrowser(f, "Help", {}));
    CHECK(!findIn(again, "HELLO"));
    Surface english;
    english.create(640, 480, PixelFormat::kRGBA32);
    Surface said = english;
    HelpViewer plain;
    CHECK(!plain.loadBrowser(f, "Help", {}));
    plain.open();
    plain.draw(english);
    HelpViewer labelled;
    labelled.setSay([](std::string_view line) { return line == "Close" ? std::string("Zu") : std::string(line); });
    CHECK(!labelled.loadBrowser(f, "Help", {}));
    labelled.open();
    labelled.draw(said);
    CHECK(english.pixels != said.pixels);
    const std::vector<std::string_view> own = HelpViewer::ownText();
    CHECK(std::count(own.begin(), own.end(), "Close") == 1);
    f[0] = 0;
    CHECK(winhelp::readHelp(f, topics)); // not a help file
}

// Little-endian values and bytes put together.
struct Bytes {
    std::vector<uint8_t> data;
    Bytes &u8(uint32_t v) { return put(v, 1); }
    Bytes &u16(uint32_t v) { return put(v, 2); }
    Bytes &u32(uint32_t v) { return put(v, 4); }
    Bytes &text(std::string_view s) {
        data.insert(data.end(), s.begin(), s.end());
        return *this;
    }
    Bytes &put(uint32_t v, int size) {
        for (int i = 0; i < size; ++i)
            data.push_back(uint8_t(v >> (i * 8)));
        return *this;
    }
};

// A B+ tree of one leaf.
Bytes oneLeafTree(int entries, const Bytes &leaf) {
    constexpr uint32_t kPage = 1024;
    Bytes tree;
    tree.u16(0x293b).u16(0x0402).u16(kPage).text(std::string(16, '\0'));
    tree.u16(0).u16(0).u16(0).u16(0xffff).u16(1).u16(1).u32(uint32_t(entries));
    tree.u16(0).u16(uint32_t(entries)).u16(0xffff).u16(0xffff);
    tree.data.insert(tree.data.end(), leaf.data.begin(), leaf.data.end());
    tree.data.resize(38 + kPage);
    return tree;
}

// Windows 3.0's help: three topics, the second with no title and longer than a block.
std::vector<uint8_t> makeOldHelp() {
    constexpr uint32_t kBlock = 2048;
    constexpr uint32_t kBlockHeader = 12;
    std::vector<uint8_t> records;
    std::vector<uint32_t> topics;
    uint32_t previous = 0;
    const auto place = [&] {
        const auto at = uint32_t(records.size());
        return at + kBlockHeader * (1 + at / (kBlock - kBlockHeader));
    };
    const auto record = [&](uint8_t type, const Bytes &data1, const std::string &data2, size_t unpacked) {
        const uint32_t from = place();
        const size_t start = records.size();
        const uint32_t size1 = 21 + uint32_t(data1.data.size());
        Bytes head;
        head.u32(size1 + uint32_t(data2.size())).u32(uint32_t(unpacked)).u32(previous).u32(0).u32(size1).u8(type);
        records.insert(records.end(), head.data.begin(), head.data.end());
        records.insert(records.end(), data1.data.begin(), data1.data.end());
        records.insert(records.end(), data2.begin(), data2.end());
        previous = place() - from;
        for (size_t i = 0; i < 4; ++i)
            records[start + 12 + i] = uint8_t(previous >> (i * 8));
    };
    const auto topic = [&](const std::string &title) {
        topics.push_back(place());
        record(2, Bytes{}.u32(0).u32(~0u).u32(~0u), title, title.size());
    };
    using namespace std::string_literals;
    const auto start = [] { return Bytes{}.u16(0).u32(0).u16(0); };
    // "the ants" and "nest " by phrases; a link by number round a picture, and one round words.
    topic("Ants (id=0x100)");
    record(1,
           start()
               .u8(0x82)
               .u8(0xe1)
               .u32(17)
               .u8(0x86)
               .u8(3)
               .u16(0x8008)
               .u16(0)
               .u16(0)
               .u8(0x89)
               .u8(0xe0)
               .u32(18)
               .u8(0x89)
               .u8(0x82)
               .u8(0xff),
           "\x01\x01\x01\x02\0\0\0\0\0to the \x01\x03\0\0\0"s, 28);
    topic("");
    const std::string words(3000, 'w');
    record(1, start().u8(0x82).u8(0xff), words + "\0\0"s, words.size() + 2);
    topic("Nest (id=0x200)");
    record(1, start().u8(0x82).u8(0xff), "Deep\0\0"s, 6);

    Bytes topicFile;
    for (size_t at = 0; at < records.size(); at += kBlock - kBlockHeader) {
        topicFile.u32(~0u).u32(at ? ~0u : 12).u32(~0u);
        const size_t end = std::min(records.size(), at + kBlock - kBlockHeader);
        topicFile.data.insert(topicFile.data.end(), records.begin() + std::ptrdiff_t(at),
                              records.begin() + std::ptrdiff_t(end));
    }
    Bytes map;
    map.u32(topics[0]).text(std::string(15 * 4, '\0')).u32(topics[0]).u32(topics[1]).u32(topics[2]);

    Bytes file;
    file.u32(0x00035f3f).u32(0).u32(~0u).u32(0);
    Bytes names;
    int count = 0;
    const auto add = [&](const std::string &name, const Bytes &body) {
        names.text(name).u8(0).u32(uint32_t(file.data.size()));
        ++count;
        file.u32(uint32_t(body.data.size()) + 9).u32(uint32_t(body.data.size())).u8(0);
        file.data.insert(file.data.end(), body.data.begin(), body.data.end());
    };
    // Two pixels square, black but for one; 3.0's names for pictures have no bar.
    add("bm0", Bytes{}
                   .u16(0x706c)
                   .u16(1)
                   .u32(8)
                   .u8(5)
                   .u8(0)
                   .u16(0)
                   .u16(0)
                   .u8(2)
                   .u8(2)
                   .u16(4)
                   .u16(4)
                   .u16(0)
                   .u16(0)
                   .u16(8)
                   .u16(0)
                   .u32(28)
                   .u32(0)
                   .u16(0x40)
                   .u16(0));
    add("|CTXOMAP", Bytes{}.u16(2).u32(0x100).u32(topics[0]).u32(0x200).u32(topics[2]));
    add("|Phrases", Bytes{}.u16(2).u16(0x100).u16(6).u16(9).u16(13).text("theants"));
    add("|SYSTEM", Bytes{}.u16(0x036c).u16(15).u16(1).u32(0).u16(8).text("Ants"s + '\0'));
    add("|TOMAP", map);
    add("|TOPIC", topicFile);
    add("|TTLBTREE", oneLeafTree(2, Bytes{}.u32(topics[0]).text("Ants\0"s).u32(topics[2]).text("Nest\0"s)));
    const auto directory = uint32_t(file.data.size());
    const Bytes tree = oneLeafTree(count, names);
    file.u32(uint32_t(tree.data.size()) + 9).u32(uint32_t(tree.data.size())).u8(0);
    file.data.insert(file.data.end(), tree.data.begin(), tree.data.end());
    const Bytes ends = Bytes{}.u32(directory).u32(~0u).u32(uint32_t(file.data.size()));
    std::copy(ends.data.begin(), ends.data.end(), file.data.begin() + 4);
    return file.data;
}

void testOldHelp(const std::filesystem::path &) {
    const std::vector<uint8_t> file = makeOldHelp();
    std::vector<winhelp::Topic> topics;
    winhelp::Navigation navigation;
    CHECK(!winhelp::readHelp(file, topics, &navigation));
    CHECK(topics.size() == 3);
    if (topics.size() != 3)
        return;
    CHECK(topics[0].title == "Ants (id=0x100)" && topics[1].title.empty() && topics[2].text == "Deep");
    CHECK(topics[1].text == std::string(3000, 'w'));
    CHECK(topics[0].text == "the ants\n\n\x02"
                            "1\x02\n\x01"
                            "0\x01\n\x03\x02"
                            "2\x02to the ants \x03");
    // By the numbers a program asks for, past the topic |TTLBTREE leaves out.
    CHECK(navigation.contentsTopic == 0);
    CHECK((navigation.contexts == std::map<uint32_t, int>{{0x100, 0}, {0x200, 2}}));
    std::vector<int> numbers;
    winhelp::Picture picture;
    CHECK(!winhelp::listPictures(file, numbers) && numbers == std::vector<int>{0});
    CHECK(!winhelp::readPicture(file, 0, picture) && picture.width == 2 && picture.height == 2);

    HelpViewer viewer;
    viewer.setEditTitle([](const std::string &title) { return title.substr(0, title.find(" (")); });
    CHECK(!viewer.loadBrowser(file, "Help", {}));
    const auto press = [&](uint32_t k) { viewer.handle({.type = EventType::kKeyDown, .key = k}); };
    viewer.openContext(0x200);
    CHECK(viewer.isOpen() && viewer.reading() == 2);
    press(key::kEscape);
    CHECK(!viewer.isOpen());
    // A number that isn't there gives the contents.
    viewer.openContext(0x300);
    CHECK(viewer.reading() == 0 && (viewer.links() == std::vector<int>{1, 2}));
    // The picture is on the third line of the page, 14 pixels each from 52: clicked, it's followed.
    const auto click = [&](int x, int y) {
        viewer.handle({.type = EventType::kMouseDown, .mouseX = x, .mouseY = y, .button = MouseButton::kLeft});
    };
    click(60, 81);
    CHECK(viewer.reading() == 0);
    click(25, 81);
    CHECK(viewer.reading() == 1);
    press(key::kBackspace);
    CHECK(viewer.reading() == 0);
    Surface page;
    page.create(640, 480, PixelFormat::kRGBA32);
    viewer.draw(page);
    const uint8_t *frame = page.row(80 - 1) + 24 * 4; // the chosen link's colour, over the picture
    CHECK(frame[0] == 255 && frame[1] == 255 && frame[2] == 120);
    // From the list, Esc goes back to the list first.
    press(key::kBackspace);
    CHECK(viewer.reading() == -1 && viewer.isOpen());
    press(key::kReturn);
    press(key::kEscape);
    CHECK(viewer.reading() == -1 && viewer.isOpen());

    // By a controller; the button it was opened with does nothing.
    GamepadState pad;
    uint64_t now = 0;
    const auto hold = [&](uint32_t buttons) {
        pad.buttons = buttons;
        viewer.controller(&pad, now += 20);
    };
    viewer.openContext(0x100);
    hold(1u << kPadEast);
    hold(0);
    CHECK(viewer.isOpen() && viewer.reading() == 0 && viewer.chosenLink() == 0);
    hold(1u << kPadRight);
    hold(0);
    CHECK(viewer.chosenLink() == 1);
    hold(1u << kPadSouth);
    CHECK(viewer.reading() == 2);
    hold(1u << kPadEast);
    CHECK(viewer.reading() == 2); // only once let go
    hold(0);
    CHECK(viewer.reading() == 0 && viewer.isOpen());
    hold(1u << kPadNorth);
    CHECK(viewer.reading() == -1);
    hold(0);
    // The stick, which repeats while it's held.
    pad.axes[1] = 1;
    hold(0);
    CHECK(viewer.controller(&pad, now += 500) && !viewer.controller(&pad, now + 1));
    pad.axes[1] = 0;
    hold(1u << kPadStart);
    viewer.controller(nullptr, now); // unplugged: not let go
    CHECK(viewer.isOpen());
    hold(1u << kPadStart);
    hold(0);
    CHECK(!viewer.isOpen());

    // Cut short anywhere, or with any byte changed, it's read in part or refused.
    for (size_t i = 0; i < file.size(); i += 7) {
        std::vector<uint8_t> broken = file;
        broken[i] ^= 0xff;
        (void)winhelp::readHelp(broken, topics, &navigation);
        for (const auto &[number, topic] : navigation.contexts)
            CHECK(topic >= 0);
        broken.assign(file.begin(), file.begin() + std::ptrdiff_t(i));
        CHECK(winhelp::readHelp(broken, topics, &navigation));
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.windows_resources",
           {
               {"string table", [](const std::filesystem::path &) { testPeStrings(); }},
               {"string table written", [](const std::filesystem::path &) { testPeStringsWritten(); }},
               {"resources written", [](const std::filesystem::path &) { testResourcesWritten(); }},
               {"menu text", [](const std::filesystem::path &) { testMenuText(); }},
               {"dialog text", [](const std::filesystem::path &) { testDialogText(); }},
               {"win3 dialog text", [](const std::filesystem::path &) { testWin3DialogText(); }},
               {"dialog layout", [](const std::filesystem::path &) { testDialogLayout(); }},
               {"DLGINIT", [](const std::filesystem::path &) { testDialogInit(); }},
               {"mapped resources", [](const std::filesystem::path &) { testMappedResources(); }},
               {"extended dialog", [](const std::filesystem::path &) { testExtendedDialog(); }},
               {"combo dropdown", [](const std::filesystem::path &) { testComboDropdown(); }},
               {"LoadStringA", [](const std::filesystem::path &) { testLoadString(); }},
               {"code pages", [](const std::filesystem::path &) { testCodePages(); }},
               {"dialog resource", [](const std::filesystem::path &) { testDialogResource(); }},
               {"help file", [](const std::filesystem::path &) { testWinHelp(); }},
               {"Windows 3.0's help file", testOldHelp},
           });
