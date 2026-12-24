// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What a program of Windows 98's desktop asks of the x86 emulator's
// Windows besides windows and messages: window classes, rectangles, edges,
// cursors, regions, text's extents, temporary files, times, the registry's
// deletions, a DLL's start-up, CRTDLL.dll and VERSION.dll.
//
//   reluva-tests common.unit.windows_desktop

#include "common/stream.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr const char *kUser = "USER32.dll";
constexpr const char *kGdi = "GDI32.dll";
constexpr const char *kKernel = "KERNEL32.dll";

struct Harness {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    uint32_t text(const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    }
    uint32_t numbers(const std::vector<int32_t> &values) {
        const uint32_t a = process.memory().alloc(uint32_t(values.size() * 4));
        for (size_t i = 0; i < values.size(); ++i)
            cpu.write32(a + uint32_t(i) * 4, uint32_t(values[i]));
        return a;
    }
    bool holds(uint32_t at, const std::vector<int32_t> &values) const {
        for (size_t i = 0; i < values.size(); ++i)
            if (cpu.read32(at + uint32_t(i) * 4) != uint32_t(values[i]))
                return false;
        return true;
    }
};

// Classes and the windows of them, by name, by parent and all of them.
void testWindows() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t proc = cpu.addNative("test!DesktopProc", [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0; // WM_NCCREATE
        return 16u;
    });
    const uint32_t wc = h.process.memory().alloc(40);
    cpu.write32(wc, 8);
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 24, 0x7f00);
    cpu.write32(wc + 36, h.text("Frame"));
    CHECK(h.call(kUser, "RegisterClassA", {wc}) != 0);
    const auto make = [&](const char *title, uint32_t style, uint32_t parent) {
        return h.call(kUser, "CreateWindowExA",
                      {0, h.text("Frame"), h.text(title), style, 0, 0, 64, 48, parent, 0, 0, 0});
    };
    const uint32_t first = make("one", 0x80000000, 0);
    const uint32_t second = make("two", 0x80000000, 0);
    const uint32_t child = make("in", 0x40000000, first);
    const uint32_t inner = make("in", 0x40000000, child);

    const uint32_t out = h.process.memory().alloc(16);
    CHECK(h.call(kUser, "GetClassNameA", {first, out, 16}) == 5 && cpu.string(out) == "Frame");
    CHECK(h.call(kUser, "GetClassNameA", {first, out, 4}) == 3 && cpu.string(out) == "Fra");
    CHECK(h.call(kUser, "GetClassNameA", {0x999, out, 16}) == 0);
    CHECK(h.call(kUser, "GetClassLongA", {first, uint32_t(-12)}) == 0x7f00);
    CHECK(h.call(kUser, "SetClassLongA", {first, uint32_t(-12), 5}) == 0x7f00 &&
          h.call(kUser, "GetClassLongA", {second, uint32_t(-12)}) == 5);
    CHECK(h.call(kUser, "SetClassLongA", {first, uint32_t(-26), 3}) == 8 && h.process.window(second)->classStyle == 3);
    CHECK(h.call(kUser, "GetClassLongA", {first, 0}) == 0 && h.process.lastError() == 1413);

    CHECK(h.call(kUser, "IsChild", {first, inner}) == 1 && h.call(kUser, "IsChild", {child, inner}) == 1);
    CHECK(h.call(kUser, "IsChild", {second, inner}) == 0 && h.call(kUser, "IsChild", {first, first}) == 0);
    CHECK(h.call(kUser, "FindWindowExA", {0, 0, h.text("FRAME"), 0}) == second);
    CHECK(h.call(kUser, "FindWindowExA", {0, second, h.text("frame"), 0}) == first);
    CHECK(h.call(kUser, "FindWindowExA", {0, first, 0, 0}) == 0);
    CHECK(h.call(kUser, "FindWindowExA", {0, 0, 0, h.text("one")}) == first);
    CHECK(h.call(kUser, "FindWindowExA", {first, 0, 0, 0}) == child);
    CHECK(h.call(kUser, "FindWindowExA", {first, 0, h.text("Button"), 0}) == 0);

    std::vector<uint32_t> listed;
    const uint32_t each = cpu.addNative("test!EachWindow", [&](x86::Cpu &c) {
        listed.push_back(c.arg(0));
        c.reg[x86::Cpu::EAX] = c.arg(1) > listed.size();
        return 8u;
    });
    CHECK(h.call(kUser, "EnumWindows", {each, 9}) == 1 && listed == std::vector<uint32_t>({first, second}));
    listed.clear();
    CHECK(h.call(kUser, "EnumWindows", {each, 1}) == 0 && listed.size() == 1);

    // What's to be painted, as a region.
    const uint32_t region = h.call(kGdi, "CreateRectRgn", {0, 0, 1, 1});
    const uint32_t box = h.numbers({9, 9, 9, 9});
    h.call(kUser, "ValidateRect", {first, 0});
    CHECK(h.call(kUser, "GetUpdateRgn", {first, region, 0}) == 1);
    h.call(kUser, "InvalidateRect", {first, h.numbers({2, 3, 10, 12}), 0});
    CHECK(h.call(kUser, "GetUpdateRgn", {first, region, 0}) == 2 && h.call(kGdi, "GetRgnBox", {region, box}) == 2 &&
          h.holds(box, {2, 3, 10, 12}));
    CHECK(h.call(kUser, "GetUpdateRgn", {first, 0x999, 0}) == 0);

    CHECK(h.call(kUser, "UnregisterClassA", {h.text("Frame"), 0}) == 0 && h.process.lastError() == 1412);
    h.call(kUser, "DestroyWindow", {first});
    h.call(kUser, "DestroyWindow", {second});
    CHECK(h.call(kUser, "UnregisterClassA", {h.text("frame"), 0}) == 1);
    CHECK(h.call(kUser, "UnregisterClassA", {h.text("Frame"), 0}) == 0 && h.process.lastError() == 1411);
    CHECK(h.call(kUser, "WaitForInputIdle", {0xffffffffu, 100}) == 0);
}

// Rectangles' sums, edges and focus rectangles drawn, cursors, and what
// isn't there to open.
void testDrawing() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t r = h.numbers({0, 0, 0, 0});
    const uint32_t a = h.numbers({0, 0, 10, 10});
    CHECK(h.call(kUser, "IntersectRect", {r, a, h.numbers({4, -2, 20, 6})}) == 1 && h.holds(r, {4, 0, 10, 6}));
    CHECK(h.call(kUser, "IntersectRect", {r, a, h.numbers({10, 0, 20, 6})}) == 0 && h.holds(r, {0, 0, 0, 0}));
    CHECK(h.call(kUser, "PtInRect", {a, 0, 9}) == 1 && h.call(kUser, "PtInRect", {a, 10, 5}) == 0);
    CHECK(h.call(kUser, "PtInRect", {a, uint32_t(-1), 5}) == 0);

    x86::Win32Process::GdiBitmap b;
    b.width = 8;
    b.height = 6;
    b.bits = 32;
    b.pitch = b.width * 4;
    b.memory = h.process.memory().alloc(uint32_t(b.pitch * b.height));
    b.pixelOf = [](uint32_t ref) { return ref; };
    b.colorOf = [](uint32_t v) { return v; };
    const uint32_t dc = h.process.createDeviceContext(b);
    const auto at = [&](uint32_t x, uint32_t y) { return cpu.read32(b.memory + y * 32 + x * 4); };
    // EDGE_RAISED around, its middle filled, the rectangle made what's within.
    const uint32_t edge = h.numbers({0, 0, 8, 6});
    CHECK(h.call(kUser, "DrawEdge", {dc, edge, 5, 0x280f}) == 1 && h.holds(edge, {2, 2, 6, 4}));
    CHECK(at(0, 0) == 0xdfdfdf && at(7, 0) == 0 && at(3, 5) == 0);
    CHECK(at(1, 1) == 0xffffff && at(6, 2) == 0x808080 && at(3, 3) == 0xc0c0c0);
    // EDGE_SUNKEN's top alone.
    CHECK(h.call(kUser, "DrawEdge", {dc, h.numbers({0, 0, 8, 6}), 10, 2}) == 1);
    CHECK(at(0, 0) == 0x808080 && at(0, 1) == 0 && at(0, 2) == 0xdfdfdf);

    // A focus rectangle drawn twice leaves things as they were.
    const uint32_t focus = h.numbers({1, 1, 5, 5});
    const std::array before{at(1, 1), at(2, 1), at(1, 2), at(2, 3)};
    CHECK(h.call(kUser, "DrawFocusRect", {dc, focus}) == 1);
    CHECK(at(1, 1) == before[0] && at(2, 1) == (~before[1] & 0xffffff));
    CHECK(at(1, 2) == (~before[2] & 0xffffff) && at(2, 3) == before[3]);
    h.call(kUser, "DrawFocusRect", {dc, focus});
    CHECK(at(2, 1) == before[1] && at(1, 2) == before[2]);

    const uint32_t cursor = h.call(kUser, "CreateCursor", {0, 0, 0, 32, 32, a, a});
    h.call(kUser, "SetCursor", {cursor});
    CHECK(cursor && h.process.cursor() == cursor && x86::Win32Process::cursorResource(cursor) == 0);
    CHECK(h.call(kUser, "DestroyCursor", {cursor}) == 1 && h.call(kUser, "DestroyCursor", {cursor}) == 0);
    CHECK(h.call(kUser, "DestroyCursor", {h.call(kUser, "LoadCursorA", {0, 32512})}) == 1);
    CHECK(h.call(kUser, "DestroyAcceleratorTable", {cursor}) == 0);

    std::string said;
    h.process.output = [&](const std::string &text) { said += text; };
    CHECK(h.call("SHELL32.dll", "ShellExecuteA", {0, 0, h.text("help.txt"), 0, 0, 1}) == 31);
    CHECK(said.find("help.txt") != std::string::npos);
    CHECK(h.call("SHELL32.dll", "FindExecutableA", {h.text("a.htm"), 0, r}) == 31 && cpu.string(r).empty());
    CHECK(h.call("comdlg32.dll", "GetSaveFileNameA", {r}) == 0);
}

// Regions joined, cut and read back; text measured; what's selected.
void testGdi() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const auto make = [&](uint32_t l, uint32_t t, uint32_t r, uint32_t b) {
        return h.call(kGdi, "CreateRectRgn", {l, t, r, b});
    };
    const uint32_t whole = make(0, 0, 10, 10);
    const uint32_t hole = make(4, 4, 6, 6);
    const uint32_t result = make(0, 0, 0, 0);
    // RGN_DIFF: a band above, two pieces beside, a band below.
    CHECK(h.call(kGdi, "CombineRgn", {result, whole, hole, 4}) == 3);
    CHECK(h.call(kGdi, "GetRegionData", {result, 0, 0}) == 32 + 4 * 16);
    const uint32_t data = h.process.memory().alloc(96);
    CHECK(h.call(kGdi, "GetRegionData", {result, 95, data}) == 0);
    CHECK(h.call(kGdi, "GetRegionData", {result, 96, data}) == 96);
    CHECK(h.holds(data, {32, 1, 4, 64, 0, 0, 10, 10}));
    CHECK(h.holds(data + 32, {0, 0, 10, 4, 0, 4, 4, 6, 6, 4, 10, 6, 0, 6, 10, 10}));
    CHECK(h.call(kGdi, "RectInRegion", {result, h.numbers({4, 4, 6, 6})}) == 0);
    CHECK(h.call(kGdi, "RectInRegion", {result, h.numbers({4, 4, 7, 6})}) == 1);
    CHECK(h.call(kGdi, "PtInRegion", {result, 5, 5}) == 0 && h.call(kGdi, "PtInRegion", {result, 3, 5}) == 1);
    // The hole put back (RGN_OR) makes it one again; RGN_AND, RGN_XOR and RGN_COPY.
    CHECK(h.call(kGdi, "CombineRgn", {result, result, hole, 2}) == 2);
    CHECK(h.call(kGdi, "EqualRgn", {result, whole}) == 1);
    CHECK(h.call(kGdi, "CombineRgn", {result, whole, hole, 1}) == 2 && h.call(kGdi, "EqualRgn", {result, hole}) == 1);
    CHECK(h.call(kGdi, "CombineRgn", {result, whole, whole, 3}) == 1);
    CHECK(h.call(kGdi, "CombineRgn", {result, hole, 0, 5}) == 2);
    CHECK(h.call(kGdi, "CombineRgn", {result, whole, 0x999, 2}) == 0);

    const uint32_t dc = h.call(kGdi, "CreateCompatibleDC", {0});
    const uint32_t size = h.numbers({0, 0});
    const uint32_t fit = h.numbers({0});
    const uint32_t ends = h.numbers({0, 0, 0, 0});
    const uint32_t word = h.text("Marine");
    h.call(kGdi, "GetTextExtentPoint32A", {dc, word, 1, size});
    const int32_t advance = int32_t(cpu.read32(size));
    CHECK(advance > 0);
    CHECK(h.call(kGdi, "GetTextExtentExPointA", {dc, word, 6, uint32_t(advance * 3 + 1), fit, ends, size}) == 1);
    CHECK(h.holds(fit, {3}) && h.holds(ends, {advance, advance * 2, advance * 3, 0}) &&
          cpu.read32(size) == uint32_t(advance * 6));
    CHECK(h.call(kGdi, "GetCurrentObject", {dc, 6}) == h.call(kGdi, "GetStockObject", {13}));
    const uint32_t brush = h.call(kGdi, "CreateSolidBrush", {0xff});
    h.call(kGdi, "SelectObject", {dc, brush});
    CHECK(h.call(kGdi, "GetCurrentObject", {dc, 2}) == brush && h.call(kGdi, "GetCurrentObject", {dc, 99}) == 0);

    h.process.useEraGdi();
    const uint32_t widths = h.process.memory().alloc(24);
    CHECK(h.call(kGdi, "GetCharABCWidthsA", {dc, 'A', 'B', widths}) == 1 &&
          h.holds(widths, {0, advance, 0, 0, advance, 0}));
    CHECK(h.call(kGdi, "GetCharABCWidthsA", {dc, 'B', 'A', widths}) == 0);
}

// Temporary files, times, the registry's deletions, and what a DLL's start-up is told.
void testKernel(const std::filesystem::path &tmp) {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    std::filesystem::create_directories(tmp / "drive" / "Temp");
    std::filesystem::create_directories(tmp / "writes");
    x86::Win32Process::Drive drive;
    drive.root = tmp / "drive";
    drive.writable = tmp / "writes";
    h.process.addDrive(drive);
    uint32_t clock = 0x1f;
    h.process.milliseconds = [&] { return clock; };
    const uint32_t name = h.process.memory().alloc(260);
    const uint32_t folder = h.text("C:\\Temp");
    CHECK(h.call(kKernel, "GetTempFileNameA", {folder, h.text("save"), 0, name}) == 0x20 &&
          cpu.string(name) == "C:\\Temp\\sav20.TMP" && std::filesystem::exists(tmp / "writes" / "Temp" / "sav20.TMP"));
    CHECK(h.call(kKernel, "GetTempFileNameA", {folder, h.text("sav"), 0, name}) == 0x21);
    CHECK(h.call(kKernel, "GetTempFileNameA", {folder, h.text("sav"), 0x20, name}) == 0x20);
    CHECK(h.call(kKernel, "GetTempFileNameA", {h.text("C:\\None"), h.text("sav"), 0, name}) == 0);

    // 19 September 2001, 12:34:56.789.
    const uint32_t when = h.process.memory().alloc(16);
    const std::array<uint16_t, 8> fields{2001, 9, 0, 19, 12, 34, 56, 789};
    for (uint32_t i = 0; i < 8; ++i)
        cpu.write16(when + 2 * i, fields[i]);
    const uint32_t ticks = h.process.memory().alloc(8);
    CHECK(h.call(kKernel, "SystemTimeToFileTime", {when, ticks}) == 1);
    CHECK((uint64_t(cpu.read32(ticks + 4)) << 32 | cpu.read32(ticks)) ==
          1000902896ull * 10000000 + 7890000 + 116444736000000000ull);
    cpu.write16(when + 2, 2);
    cpu.write16(when + 6, 30);
    CHECK(h.call(kKernel, "SystemTimeToFileTime", {when, ticks}) == 0 && h.process.lastError() == 87);

    CHECK(h.call(kKernel, "GetProfileIntA", {h.text("windows"), h.text("x"), 7}) == 7);
    CHECK(h.call(kKernel, "SetCommTimeouts", {1, name}) == 0 && h.process.lastError() == 6);
    CHECK(h.call(kKernel, "VirtualUnlock", {name, 16}) == 1);

    const char *a = "ADVAPI32.dll";
    h.process.setRegistryString("HKEY_CURRENT_USER\\Software\\Test", "Speed", "6");
    const uint32_t key = h.process.memory().alloc(4);
    CHECK(h.call(a, "RegOpenKeyExA", {0x80000001, h.text("Software\\Test"), 0, 0xf003f, key}) == 0);
    CHECK(h.call(a, "RegDeleteValueA", {cpu.read32(key), h.text("SPEED")}) == 0);
    CHECK(!h.process.registryValue("HKEY_CURRENT_USER\\Software\\Test", "Speed"));
    CHECK(h.call(a, "RegDeleteValueA", {cpu.read32(key), h.text("Speed")}) == 2);
    CHECK(h.call(a, "RegDeleteValueA", {0x999, h.text("Speed")}) == 6);
    CHECK(h.call(a, "RegFlushKey", {cpu.read32(key)}) == 0);
    const uint32_t size = h.numbers({3});
    CHECK(h.call(a, "GetUserNameA", {name, size}) == 0 && h.process.lastError() == 122 && h.holds(size, {7}));
    CHECK(h.call(a, "GetUserNameA", {name, size}) == 1 && cpu.string(name) == "Player");

    std::vector<uint32_t> told;
    x86::Win32Process::Module dll;
    dll.base = 0x10000;
    dll.entry = cpu.addNative("test!DllMain", [&](x86::Cpu &c) {
        told.insert(told.end(), {c.arg(0), c.arg(1), c.arg(2) != 0});
        c.reg[x86::Cpu::EAX] = 1;
        return 12u;
    });
    CHECK(!h.process.attach(dll) && told == std::vector<uint32_t>({0x10000, 1, 0}));
    told.clear();
    CHECK(!h.process.attach(dll, x86::Win32Process::LoadedBy::kImports) &&
          told == std::vector<uint32_t>({0x10000, 1, 1}));
}

// CRTDLL.dll: MSVCRT.dll's functions, those written for it among them.
void testCrtdll() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const char *crt = "CRTDLL.dll";
    h.process.setProgram("Prog.exe", "C:\\Game\\");
    x86::addMsvcrt(h.process);
    x86::addCrtdll(h.process);
    CHECK(h.process.provided(crt, "strtol") != 0 &&
          h.process.provided(crt, "strtol") == h.process.provided("MSVCRT.dll", "strtol"));
    CHECK(h.call(crt, "strtol", {h.text("-12x"), 0, 10}) == uint32_t(-12));

    const uint32_t out = h.process.memory().alloc(64);
    const auto full = [&](const char *path) {
        CHECK(h.call(crt, "_fullpath", {out, h.text(path), 64}) == out);
        return cpu.string(out);
    };
    CHECK(full("maps\\a.scm") == "C:\\Game\\maps\\a.scm" && full("..\\x\\.\\y") == "C:\\x\\y");
    CHECK(full("D:\\a\\..\\b") == "D:\\b" && full("C:\\..") == "C:\\" && full("") == "C:\\Game");
    CHECK(h.call(crt, "_fullpath", {out, h.text("a"), 5}) == 0);
    CHECK(cpu.string(h.call(crt, "_fullpath", {0, h.text("a"), 0})) == "C:\\Game\\a");

    const uint32_t wide = h.process.memory().alloc(8);
    for (uint32_t i = 0; i < 4; ++i)
        cpu.write16(wide + 2 * i, std::array<uint16_t, 4>{'a', 'b', 0xfc, 0}[i]);
    CHECK(h.call(crt, "wcslen", {wide}) == 3 && h.call(crt, "wcstombs", {0, wide, 0}) == 3);
    CHECK(h.call(crt, "wcstombs", {out, wide, 64}) == 3 && cpu.string(out) == "ab\xfc");
    cpu.writeString(out, "....", 8);
    CHECK(h.call(crt, "wcstombs", {out, wide, 2}) == 2 && cpu.string(out) == "ab..");
    cpu.write16(wide, 0x416);
    CHECK(h.call(crt, "wcstombs", {out, wide, 64}) == 0xffffffffu);
    CHECK(cpu.string(h.call(crt, "setlocale", {0, 0})) == "C" && h.call(crt, "setlocale", {0, h.text("de")}) == 0);
}

// A PE file whose only resource is its version information, a text among it.
std::vector<uint8_t> versionedFile() {
    std::vector<uint8_t> f(0x400, 0);
    const auto put16 = [&](size_t at, uint32_t v) {
        f[at] = uint8_t(v);
        f[at + 1] = uint8_t(v >> 8);
    };
    const auto put32 = [&](size_t at, uint32_t v) {
        put16(at, v & 0xffff);
        put16(at + 2, v >> 16);
    };
    put16(0, 0x5a4d);
    put32(0x3c, 0x80);
    put32(0x80, 0x00004550);
    put16(0x84, 0x14c);
    put16(0x86, 1);   // sections
    put16(0x94, 224); // the optional header's size
    put16(0x98, 0x10b);
    put32(0x98 + 32, 0x1000);
    put32(0x98 + 36, 0x200);
    put32(0x98 + 56, 0x2000);
    put32(0x98 + 60, 0x200);
    put32(0x98 + 92, 16);
    put32(0x98 + 96 + 2 * 8, 0x1000); // the resource directory
    put32(0x98 + 96 + 2 * 8 + 4, 0x200);
    const size_t section = 0x98 + 224;
    put32(section + 8, 0x200);
    put32(section + 12, 0x1000);
    put32(section + 16, 0x200);
    put32(section + 20, 0x200);
    // The tree: type 16 -> name 1 -> language 1033 -> a data entry.
    const size_t r = 0x200;
    const std::array<uint32_t, 3> ids{16, 1, 1033};
    for (size_t level = 0; level < 3; ++level) {
        const size_t directory = r + level * 0x18;
        put16(directory + 14, 1);
        put32(directory + 16, ids[level]);
        put32(directory + 20, level < 2 ? 0x80000000u | uint32_t((level + 1) * 0x18) : 0x48);
    }
    put32(r + 0x48, 0x1060);

    // Nodes: length, value's length, type, key, value, children; each on 4 bytes.
    size_t at = r + 0x60;
    const size_t start = at;
    const auto open = [&](const std::u16string &key, uint32_t valueLength, uint32_t type) {
        at = (at + 3) & ~size_t(3);
        const size_t node = at;
        put16(node + 2, valueLength);
        put16(node + 4, type);
        at += 6;
        for (const char16_t ch : key) {
            put16(at, ch);
            at += 2;
        }
        at = (at + 2 + 3) & ~size_t(3);
        return node;
    };
    const size_t root = open(u"VS_VERSION_INFO", 52, 0);
    put32(at, 0xfeef04bd);
    put32(at + 8, 0x00010005);
    at += 52;
    const size_t info = open(u"StringFileInfo", 0, 1);
    const size_t table = open(u"040904B0", 0, 1);
    const std::u16string words = u"Caf\u00e9";
    const size_t entry = open(u"ProductName", uint32_t(words.size() + 1), 1);
    for (const char16_t ch : words) {
        put16(at, ch);
        at += 2;
    }
    at += 2;
    for (const size_t node : {root, info, table, entry})
        put16(node, uint32_t(at - node));
    put32(r + 0x48 + 4, uint32_t(at - start));
    return f;
}

void testVersion(const std::filesystem::path &tmp) {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const char *v = "VERSION.dll";
    std::filesystem::create_directories(tmp);
    const std::vector<uint8_t> file = versionedFile();
    CHECK(writeFile(tmp / "game.exe", file) && writeFile(tmp / "text.txt", {'h', 'i'}));
    h.process.mapPath = [&](const std::string &path, bool) -> std::optional<std::filesystem::path> {
        return tmp / path.substr(path.rfind('\\') + 1);
    };
    const uint32_t name = h.text("C:\\Game\\game.exe");
    const uint32_t size = h.call(v, "GetFileVersionInfoSizeA", {name, 0});
    CHECK(size > 0);
    CHECK(h.call(v, "GetFileVersionInfoSizeA", {h.text("C:\\Game\\text.txt"), 0}) == 0 &&
          h.process.lastError() == 1813);
    CHECK(h.call(v, "GetFileVersionInfoSizeA", {h.text("C:\\Game\\none.exe"), 0}) == 0 && h.process.lastError() == 2);

    const uint32_t block = h.process.memory().alloc(size);
    const uint32_t value = h.numbers({0, 0});
    const auto query = [&](const char *path) {
        return h.call(v, "VerQueryValueA", {block, h.text(path), value, value + 4});
    };
    CHECK(h.call(v, "GetFileVersionInfoA", {name, 0, size, block}) == 1);
    CHECK(query("\\") == 1 && cpu.read32(value + 4) == 52 && cpu.read32(cpu.read32(value)) == 0xfeef04bd &&
          cpu.read32(cpu.read32(value) + 8) == 0x00010005);
    CHECK(query("\\StringFileInfo\\040904b0\\ProductName") == 1 && cpu.read32(value + 4) == 5 &&
          cpu.string(cpu.read32(value)) == "Caf\xe9" && cpu.read32(value) + 5 <= block + size);
    CHECK(query("\\StringFileInfo\\040904b0\\CompanyName") == 0 && query("\\VarFileInfo") == 0);

    // With any byte of it changed, it's read or refused, never beyond the block.
    const uint32_t length = size / 2;
    for (uint32_t i = 0; i < length; ++i) {
        const uint8_t was = cpu.read8(block + i);
        cpu.write8(block + i, was ^ 0xff);
        if (query("\\StringFileInfo\\040904b0\\ProductName"))
            CHECK(cpu.valid(cpu.read32(value), cpu.read32(value + 4)));
        cpu.write8(block + i, was);
    }
}

const test::Suite kSuite("common.unit.windows_desktop",
                         {
                             {"windows", [](const std::filesystem::path &) { testWindows(); }},
                             {"drawing", [](const std::filesystem::path &) { testDrawing(); }},
                             {"gdi", [](const std::filesystem::path &) { testGdi(); }},
                             {"kernel", [](const std::filesystem::path &tmp) { testKernel(tmp / "kernel"); }},
                             {"crtdll", [](const std::filesystem::path &) { testCrtdll(); }},
                             {"version", [](const std::filesystem::path &tmp) { testVersion(tmp / "version"); }},
                         });

} // namespace
