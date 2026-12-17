// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows programs' resources: a string table read from a DLL's
// resources (readPeStrings, and LoadStringA in the x86 emulator), one
// found by its number (findResource), a
// dialog from them (DialogBoxParamA), a cursor (LoadCursorA), and
// Windows Help files (.hlp): topics, text and pictures.
//
//   reluva-tests common.unit.windows_resources

#include "common/pe.h"
#include "common/winhelp.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "graphics/help_viewer.h"
#include "tests/support/test.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;

namespace {

std::vector<uint8_t> stringTableDll() {
    std::vector<uint8_t> f(0x400, 0);
    auto put16 = [&](size_t at, uint32_t v) {
        f[at] = uint8_t(v);
        f[at + 1] = uint8_t(v >> 8);
    };
    auto put32 = [&](size_t at, uint32_t v) {
        put16(at, v & 0xffff);
        put16(at + 2, v >> 16);
    };
    f[0] = 'M';
    f[1] = 'Z';
    put32(0x3c, 0x80);
    put32(0x80, 0x00004550);
    put16(0x84, 0x14c);               // i386
    put16(0x86, 1);                   // a section
    put16(0x94, 224);                 // the optional header's size
    put16(0x98, 0x10b);               // PE32
    put32(0x98 + 32, 0x1000);         // section alignment
    put32(0x98 + 36, 0x200);          // file alignment
    put32(0x98 + 56, 0x2000);         // image size
    put32(0x98 + 60, 0x200);          // headers' size
    put32(0x98 + 92, 16);             // data directories
    put32(0x98 + 96 + 2 * 8, 0x1000); // the resource directory
    put32(0x98 + 96 + 2 * 8 + 4, 0x100);
    const size_t sec = 0x98 + 224;
    std::memcpy(&f[sec], ".rsrc", 5);
    put32(sec + 8, 0x200);   // virtual size
    put32(sec + 12, 0x1000); // RVA
    put32(sec + 16, 0x200);  // raw size
    put32(sec + 20, 0x200);  // raw offset
    // The tree: type 6 -> name 34 -> language 1033 -> a data entry.
    const size_t r = 0x200;
    put16(r + 14, 1);
    put32(r + 16, 6);
    put32(r + 20, 0x80000000 | 0x18);
    put16(r + 0x18 + 14, 1);
    put32(r + 0x18 + 16, 34);
    put32(r + 0x18 + 20, 0x80000000 | 0x30);
    put16(r + 0x30 + 14, 1);
    put32(r + 0x30 + 16, 1033);
    put32(r + 0x30 + 20, 0x48); // the data entry
    put32(r + 0x48, 0x1060);    // the strings' RVA
    put32(r + 0x48 + 4, 0x40);
    // Sixteen strings: "" , "Go!", then "Fünf" at 543, the rest empty.
    size_t at = r + 0x60;
    for (int k = 0; k < 16; ++k) {
        const std::u16string s = k == 1 ? u"Go!" : k == 15 ? u"F\u00fcnf" : u"";
        put16(at, uint32_t(s.size()));
        at += 2;
        for (char16_t c : s) {
            put16(at, c);
            at += 2;
        }
    }
    return f;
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

void testResourceById() {
    std::vector<uint8_t> dll = stringTableDll();
    auto put32 = [&](size_t at, uint32_t v) {
        for (int k = 0; k < 4; ++k)
            dll[at + k] = uint8_t(v >> (8 * k));
    };
    // A second name, 35, beside 34: its own language directory and data.
    const size_t r = 0x200;
    put32(r + 20, 0x80000000 | 0x100);
    dll[r + 0x100 + 14] = 2;
    put32(r + 0x100 + 16, 34);
    put32(r + 0x100 + 20, 0x80000000 | 0x30);
    put32(r + 0x100 + 24, 35);
    put32(r + 0x100 + 28, 0x80000000 | 0x120);
    dll[r + 0x120 + 14] = 1;
    put32(r + 0x120 + 16, 1033);
    put32(r + 0x120 + 20, 0x138);
    put32(r + 0x138, 0x1150);
    put32(r + 0x138 + 4, 3);
    std::memcpy(&dll[r + 0x150], "abc", 3);
    PeImage pe;
    CHECK(!parsePe(dll, pe));
    CHECK(findResource(pe, dll, 6).size() == 0x40);
    CHECK(findResource(pe, dll, 6, 34).size() == 0x40);
    const std::vector<uint8_t> b = findResource(pe, dll, 6, 35);
    CHECK(b == std::vector<uint8_t>({'a', 'b', 'c'}));
    CHECK(findResource(pe, dll, 6, 36).empty());
    CHECK(findResource(pe, dll, 2, 35).empty());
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
    CHECK(call("KERNEL32.dll", "SizeofResource", {module->base, resource}) == 0x40);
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
    f[0] = 0;
    CHECK(winhelp::readHelp(f, topics)); // not a help file
}

// Uncompressed topics in 4 KB blocks still place their records at a
// block's number times 0x4000: in Streets of SimCity's help, a text record
// runs on past its block's end, and the next topic is in the next block.
void testWinHelpBlocks() {
    std::vector<uint8_t> f(16, 0);
    auto u8 = [&](uint32_t v) { f.push_back(uint8_t(v)); };
    auto u16 = [&](uint32_t v) { u8(v & 0xFF), u8(v >> 8 & 0xFF); };
    auto u32 = [&](uint32_t v) { u16(v & 0xFFFF), u16(v >> 16); };
    auto bytes = [&](const std::string &s) { f.insert(f.end(), s.begin(), s.end()); };
    auto fileHeader = [&](uint32_t used) { u32(used), u32(used), u8(0); };

    const uint32_t system = uint32_t(f.size());
    fileHeader(12);
    u16(0x036C), u16(33), u16(1), u32(0), u16(0);

    // The records as they'd be unpacked, then cut into blocks.
    std::vector<uint8_t> records;
    auto r8 = [&](uint32_t v) { records.push_back(uint8_t(v)); };
    auto r32 = [&](uint32_t v) { r8(v & 0xFF), r8(v >> 8 & 0xFF), r8(v >> 16 & 0xFF), r8(v >> 24); };
    auto rBytes = [&](const std::string &s) { records.insert(records.end(), s.begin(), s.end()); };
    constexpr uint32_t kBlock = 4096;
    constexpr uint32_t kHeader = 12;
    const auto place = [&](size_t at) { // a record's place, by its offset in `records`
        const uint32_t block = uint32_t(at / (kBlock - kHeader));
        return block * 0x4000 + kHeader + uint32_t(at % (kBlock - kHeader));
    };
    const auto topicHeader = [&](const std::string &title, uint32_t next) {
        const std::string ld2 = title + std::string(1, '\0');
        r32(21 + 28 + uint32_t(ld2.size())), r32(uint32_t(ld2.size())), r32(0xFFFFFFFF), r32(next), r32(21 + 28);
        r8(0x02);
        r32(0), r32(0xFFFFFFFF), r32(0xFFFFFFFF), r32(0), r32(0xFFFFFFFF), r32(0xFFFFFFFF), r32(0xFFFFFFFF);
        rBytes(ld2);
    };
    const std::vector<uint8_t> ld1 = {0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00,
                                      0x00, 0x00, 0x80, 0x01, 0x00, 0x82, 0xFF};
    const std::string ld2("Across\0 blocks\0\0", 16);
    const uint32_t textSize = 21 + uint32_t(ld1.size() + ld2.size());
    // The text starts 20 bytes before the first block's end.
    const size_t textAt = kBlock - kHeader - 20;
    const size_t secondAt = textAt + textSize;
    topicHeader("First", place(textAt));
    records.resize(textAt, 0);
    r32(textSize), r32(uint32_t(ld2.size())), r32(place(0)), r32(place(secondAt)), r32(21 + uint32_t(ld1.size()));
    r8(0x20);
    records.insert(records.end(), ld1.begin(), ld1.end());
    rBytes(ld2);
    topicHeader("Second", 0xFFFFFFFF);
    CHECK(place(secondAt) >= 0x4000); // in the second block

    const uint32_t topic = uint32_t(f.size());
    const size_t perBlock = kBlock - kHeader;
    const uint32_t blocks = uint32_t((records.size() + perBlock - 1) / perBlock);
    fileHeader(uint32_t(blocks * kHeader + records.size()));
    for (uint32_t b = 0; b < blocks; ++b) {
        u32(0xFFFFFFFF), u32(b == 0 ? place(0) : place(secondAt)), u32(place(0)); // the block's header
        const size_t from = b * perBlock;
        f.insert(f.end(), records.begin() + std::ptrdiff_t(from),
                 records.begin() + std::ptrdiff_t(std::min(records.size(), from + perBlock)));
    }

    const uint32_t directory = uint32_t(f.size());
    fileHeader(38 + 1024);
    u16(0x293B), u16(0x0402), u16(1024);
    bytes(std::string("z4\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16));
    u16(0), u16(0), u16(0), u16(0xFFFF), u16(1), u16(1), u32(2);
    const size_t page = f.size();
    u16(0), u16(2), u16(0xFFFF), u16(0xFFFF);
    bytes(std::string("|SYSTEM\0", 8)), u32(system);
    bytes(std::string("|TOPIC\0", 7)), u32(topic);
    f.resize(page + 1024, 0);
    const uint32_t header[4] = {0x00035F3F, directory, 0xFFFFFFFF, uint32_t(f.size())};
    for (int i = 0; i < 16; ++i)
        f[size_t(i)] = uint8_t(header[i / 4] >> (i % 4 * 8));

    std::vector<winhelp::Topic> topics;
    CHECK(!winhelp::readHelp(f, topics));
    CHECK(topics.size() == 2);
    if (topics.size() == 2) {
        CHECK(topics[0].title == "First" && topics[0].text == "Across blocks");
        CHECK(topics[1].title == "Second");
    }
}

// A DLL whose resources hold a cursor group, 7, of two: one 16 wide whose
// cursor (9) isn't there, and the 32-wide entry, cursor 3, a 4 by 2
// picture in black and white, its hotspot at (1, 0).
std::vector<uint8_t> cursorDll() {
    std::vector<uint8_t> f = stringTableDll();
    auto put16 = [&](size_t at, uint32_t v) {
        f[at] = uint8_t(v);
        f[at + 1] = uint8_t(v >> 8);
    };
    auto put32 = [&](size_t at, uint32_t v) {
        put16(at, v & 0xffff);
        put16(at + 2, v >> 16);
    };
    // The tree, in place of the strings': type 1 -> 3 and type 12 -> 7.
    const size_t r = 0x200;
    std::fill(f.begin() + r, f.begin() + 0x400, 0);
    put16(r + 14, 2);
    put32(r + 16, 1);
    put32(r + 20, 0x80000000 | 0x20);
    put32(r + 24, 12);
    put32(r + 28, 0x80000000 | 0x50);
    auto leaf = [&](size_t names, uint32_t name, size_t languages, size_t entry, uint32_t rva, uint32_t size) {
        put16(r + names + 14, 1);
        put32(r + names + 16, name);
        put32(r + names + 20, 0x80000000 | uint32_t(languages));
        put16(r + languages + 14, 1);
        put32(r + languages + 16, 1033);
        put32(r + languages + 20, uint32_t(entry));
        put32(r + entry, rva);
        put32(r + entry + 4, size);
    };
    leaf(0x20, 3, 0x38, 0x80, 0x10a0, 4 + 40 + 8 + 16);
    leaf(0x50, 7, 0x68, 0x90, 0x1100, 6 + 2 * 14);
    // The cursor: the hotspot, the DIB's header, black and white, the
    // colours and the mask bottom up, a row 4 bytes.
    size_t at = r + 0xa0;
    put16(at, 1);
    put16(at + 2, 0);
    put32(at + 4, 40);
    put32(at + 8, 4);
    put32(at + 12, 4);
    put16(at + 16, 1);
    put16(at + 18, 1);
    at += 4 + 40;
    put32(at, 0);
    put32(at + 4, 0x00ffffff);
    f[at + 8] = 0xc0;  // the bottom row: white, white, black, black
    f[at + 12] = 0x30; // the top: black, black, white, white
    f[at + 16] = 0x10; // the bottom's last see-through
    f[at + 20] = 0x80; // the top's first
    // The group: reserved, 2 (cursors), 2 entries of 14 bytes.
    at = r + 0x100;
    put16(at + 2, 2);
    put16(at + 4, 2);
    put16(at + 6, 16);
    put16(at + 6 + 12, 9);
    put16(at + 20, 32);
    put16(at + 20 + 12, 3);
    return f;
}

void testCursor() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    const x86::Win32Process::Module *m = nullptr;
    CHECK(!process.load("cursor.dll", cursorDll(), m) && m);
    if (!m)
        return;
    uint32_t r = 0;
    auto user = [&](const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(process.provided("USER32.dll", name), args, r));
        return r;
    };
    // Windows' arrow to start with, which has no picture of the program's.
    CHECK(process.cursorShown() && !process.cursorPicture());
    const uint32_t arrow = user("LoadCursorA", {0, 32512});
    const uint32_t own = user("LoadCursorA", {m->base, 7});
    CHECK(own != arrow && user("LoadCursorA", {m->base, 7}) == own);
    // Shown once set: the 32-wide entry's picture.
    CHECK(user("SetCursor", {own}) == arrow);
    const Cursor *picture = process.cursorPicture();
    CHECK(picture && picture->w == 4 && picture->h == 2 && picture->hotX == 1 && picture->hotY == 0);
    if (picture) {
        CHECK(picture->pixel(0, 0)[3] == 0 && picture->pixel(1, 0)[0] == 0 && picture->pixel(1, 0)[3] == 255);
        CHECK(picture->pixel(2, 0)[0] == 255 && picture->pixel(3, 1)[3] == 0 && picture->pixel(0, 1)[1] == 255);
    }
    // None: no pointer; Windows' own again: no picture.
    CHECK(user("SetCursor", {0}) == own && !process.cursorShown() && !process.cursorPicture());
    CHECK(user("SetCursor", {arrow}) == 0 && process.cursorShown() && !process.cursorPicture());
    // A group that isn't there: a handle, no picture.
    CHECK(user("SetCursor", {user("LoadCursorA", {m->base, 8})}) == arrow && !process.cursorPicture());
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.windows_resources",
           {
               {"string table", [](const std::filesystem::path &) { testPeStrings(); }},
               {"resource by number", [](const std::filesystem::path &) { testResourceById(); }},
               {"mapped resources", [](const std::filesystem::path &) { testMappedResources(); }},
               {"extended dialog", [](const std::filesystem::path &) { testExtendedDialog(); }},
               {"combo dropdown", [](const std::filesystem::path &) { testComboDropdown(); }},
               {"LoadStringA", [](const std::filesystem::path &) { testLoadString(); }},
               {"dialog resource", [](const std::filesystem::path &) { testDialogResource(); }},
               {"cursor", [](const std::filesystem::path &) { testCursor(); }},
               {"help file", [](const std::filesystem::path &) { testWinHelp(); }},
               {"help file's blocks", [](const std::filesystem::path &) { testWinHelpBlocks(); }},
           });
