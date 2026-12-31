// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// More of the Windows a program sees in the x86 emulator: atoms, INI
// files and messages; each thread's message queue; window properties and
// the display's mode; brushes and regions; MCIWnd's movies, and MCI's
// devices.
//
//   reluva-tests common.unit.windows_more

#include "audio/midi_synth.h"
#include "audio/mixer.h"
#include "audio/wav.h"
#include "common/stream.h"
#include "emulation/x86/cdaudio.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/mci.h"
#include "emulation/x86/mciwnd.h"
#include "emulation/x86/play_sound.h"
#include "emulation/x86/wing.h"
#include "emulation/x86/win32.h"
#include "tests/common/three_colour_movie.h"
#include "tests/support/test.h"
#include "video/avi.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;

namespace {

// A process with a way to call its stand-ins and put strings in its memory.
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
};

// Atoms, FormatMessageA, DOS dates, GlobalSize and an INI file of the program's.
void testKernel(const std::filesystem::path &tmp) {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const char *k = "KERNEL32.dll";

    // An atom's name is matched ignoring case, and counted.
    const uint32_t atom = h.call(k, "GlobalAddAtomA", {h.text("Stage")});
    CHECK(atom >= 0xc000 && h.call(k, "GlobalAddAtomA", {h.text("STAGE")}) == atom);
    CHECK(h.call(k, "GlobalFindAtomA", {h.text("stage")}) == atom);
    h.call(k, "GlobalDeleteAtom", {atom});
    CHECK(h.call(k, "GlobalFindAtomA", {h.text("stage")}) == atom);
    h.call(k, "GlobalDeleteAtom", {atom});
    CHECK(h.call(k, "GlobalFindAtomA", {h.text("stage")}) == 0);
    CHECK(h.call(k, "GlobalAddAtomA", {h.text("#123")}) == 123);
    CHECK(h.call(k, "IsDBCSLeadByte", {0x81}) == 0);

    // A system error's text, in a buffer and in a block of its own.
    const uint32_t buffer = h.process.memory().alloc(64);
    CHECK(h.call(k, "FormatMessageA", {0x1000, 0, 2, 0, buffer, 64, 0}) == 44 &&
          cpu.string(buffer) == "The system cannot find the file specified.\r\n");
    CHECK(h.call(k, "FormatMessageA", {0x1000, 0, 2, 0, buffer, 8, 0}) == 0);
    const uint32_t pointer = h.process.memory().alloc(4);
    CHECK(h.call(k, "FormatMessageA", {0x1100, 0, 5, 0, pointer, 0, 0}) == 19 &&
          cpu.string(cpu.read32(pointer)) == "Access is denied.\r\n");
    CHECK(h.call(k, "FormatMessageA", {0x1000, 0, 12345, 0, buffer, 64, 0}) == 0);

    // 19 September 2001, 12:34:56 UTC.
    const uint64_t ticks = (uint64_t(1000902896) * 10000000ull) + 116444736000000000ull;
    const uint32_t fileTime = h.process.memory().alloc(8);
    cpu.write32(fileTime, uint32_t(ticks));
    cpu.write32(fileTime + 4, uint32_t(ticks >> 32));
    const uint32_t dosDate = h.process.memory().alloc(4);
    CHECK(h.call(k, "FileTimeToDosDateTime", {fileTime, dosDate, dosDate + 2}) == 1 &&
          cpu.read16(dosDate) == (21 << 9 | 9 << 5 | 19) && cpu.read16(dosDate + 2) == (12 << 11 | 34 << 5 | 28));

    const uint32_t block = h.call(k, "GlobalAlloc", {0, 100});
    CHECK(block != 0 && h.call(k, "GlobalSize", {block}) >= 100);

    // An INI file, through mapPath: a key, a default, the keys, the sections.
    std::filesystem::create_directories(tmp);
    const std::string ini = "; settings\r\n[Game]\r\nName = Jinx \r\nLevel=3\r\n[Sound]\r\nVolume=7\r\n";
    CHECK(writeFile(tmp / "game.ini", std::vector<uint8_t>(ini.begin(), ini.end())));
    h.process.mapPath = [&](const std::string &path, bool) -> std::optional<std::filesystem::path> {
        if (path == "C:\\GAME\\GAME.INI")
            return tmp / "game.ini";
        return std::nullopt;
    };
    const uint32_t file = h.text("C:\\GAME\\GAME.INI");
    const uint32_t out = h.process.memory().alloc(32);
    CHECK(h.call(k, "GetPrivateProfileStringA", {h.text("game"), h.text("NAME"), h.text("x"), out, 32, file}) == 4 &&
          cpu.string(out) == "Jinx");
    CHECK(h.call(k, "GetPrivateProfileStringA", {h.text("Game"), h.text("Speed"), h.text("fast "), out, 32, file}) ==
              4 &&
          cpu.string(out) == "fast");
    CHECK(h.call(k, "GetPrivateProfileStringA", {h.text("Game"), 0, 0, out, 32, file}) == 11 &&
          cpu.string(out) == "Name" && cpu.string(out + 5) == "Level" && cpu.read8(out + 11) == 0);
    CHECK(h.call(k, "GetPrivateProfileStringA", {0, 0, 0, out, 32, file}) == 11 && cpu.string(out) == "Game" &&
          cpu.string(out + 5) == "Sound");
    CHECK(h.call(k, "GetPrivateProfileStringA", {h.text("Game"), h.text("Level"), 0, out, 32, h.text("none.ini")}) ==
              0 &&
          cpu.string(out).empty());
}

// Each thread's queue, messages sent and posted, properties, the display.
void testUser() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    x86::Win32Process &process = h.process;
    process.useHostThreads();
    const char *u = "USER32.dll";
    std::vector<uint32_t> received;
    const uint32_t proc = cpu.addNative("test!MoreProc", [&](x86::Cpu &c) {
        received.push_back(c.arg(1));
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0; // WM_NCCREATE
        return 16u;
    });
    const uint32_t wc = process.memory().alloc(40);
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 36, h.text("Frame"));
    h.call(u, "RegisterClassA", {wc});
    const uint32_t frame =
        h.call(u, "CreateWindowExA", {0, h.text("Frame"), 0, 0x80000000, 10, 20, 64, 48, 0, 0, 0, 0});
    const uint32_t stage =
        h.call(u, "CreateWindowExA", {0, h.text("Frame"), 0, 0x40000000, 4, 6, 32, 24, frame, 0, 0, 0});
    CHECK(frame && stage && process.window(frame)->thread == 0x104);

    // A message posted to another thread stays in its queue.
    const uint32_t msg = process.memory().alloc(28);
    h.call(u, "PostThreadMessageA", {0x999, 0x401, 1, 0});
    CHECK(h.call(u, "PeekMessageA", {msg, 0, 0, 0, 1}) == 0);
    CHECK(h.call(u, "MsgWaitForMultipleObjects", {0, 0, 0, 0, 0xff}) == 0x102); // WAIT_TIMEOUT
    h.call(u, "PostThreadMessageA", {0x104, 0x402, 2, 0});
    CHECK(h.call(u, "MsgWaitForMultipleObjects", {0, 0, 0, 0, 0x40}) == 0x102); // QS_SENDMESSAGE: not posted ones
    CHECK(h.call(u, "MsgWaitForMultipleObjects", {0, 0, 0, 0, 0xff}) == 0);
    // Once a PeekMessage has seen it, even left queued, it wakes no wait.
    CHECK(h.call(u, "PeekMessageA", {msg, 0, 0, 0, 0}) == 1);
    CHECK(h.call(u, "MsgWaitForMultipleObjects", {0, 0, 0, 0, 0xff}) == 0x102);
    CHECK(h.call(u, "PeekMessageA", {msg, 0, 0, 0, 1}) == 1 && cpu.read32(msg) == 0 && cpu.read32(msg + 4) == 0x402);
    CHECK(h.call(u, "PeekMessageA", {msg, 0, 0, 0, 1}) == 0);

    // A window of this thread's is sent a notification at once.
    received.clear();
    CHECK(h.call(u, "SendNotifyMessageA", {frame, 0x403, 0, 0}) == 1 && received == std::vector<uint32_t>{0x403});
    CHECK(h.call(u, "ReplyMessage", {0}) == 0);

    // This thread's top-level windows: the frame, not the stage.
    std::vector<uint32_t> listed;
    const uint32_t each = cpu.addNative("test!EachWindow", [&](x86::Cpu &c) {
        listed.push_back(c.arg(0));
        c.reg[x86::Cpu::EAX] = 1;
        return 8u;
    });
    CHECK(h.call(u, "EnumThreadWindows", {0x104, each, 0}) == 1 && listed == std::vector<uint32_t>{frame});
    listed.clear();
    CHECK(h.call(u, "EnumThreadWindows", {0x999, each, 0}) == 1 && listed.empty());

    // Properties, by name and by atom.
    CHECK(h.call(u, "SetPropA", {frame, h.text("Object"), 0x1234}) == 1);
    CHECK(h.call(u, "GetPropA", {frame, h.text("OBJECT")}) == 0x1234);
    CHECK(h.call(u, "GetPropA", {stage, h.text("Object")}) == 0);
    CHECK(h.call(u, "SetPropA", {frame, 0xc001, 0x55}) == 1 && h.call(u, "GetPropA", {frame, 0xc001}) == 0x55);
    CHECK(h.call(u, "RemovePropA", {frame, h.text("object")}) == 0x1234 &&
          h.call(u, "GetPropA", {frame, h.text("Object")}) == 0);

    // The stage's client coordinates as the screen's.
    const uint32_t points = process.memory().alloc(8);
    cpu.write32(points, 1);
    cpu.write32(points + 4, 2);
    const uint32_t moved = h.call(u, "MapWindowPoints", {stage, 0, points, 1});
    CHECK(cpu.read32(points) == 15 && cpu.read32(points + 4) == 28 && moved == (14u | 26u << 16));

    // The display's mode: changed, or only tested.
    const uint32_t mode = process.memory().alloc(156);
    cpu.write32(mode + 40, 0x1c0000);
    cpu.write32(mode + 104, 32);
    cpu.write32(mode + 108, 640);
    cpu.write32(mode + 112, 480);
    CHECK(h.call(u, "ChangeDisplaySettingsA", {mode, 2}) == 0 && process.screenWidth == 800);
    CHECK(h.call(u, "ChangeDisplaySettingsA", {mode, 4}) == 0 && process.screenWidth == 640 &&
          process.screenBits == 32);
    cpu.write32(mode + 104, 12);
    CHECK(h.call(u, "ChangeDisplaySettingsA", {mode, 0}) == uint32_t(-2));
    // The mode it's in, and the list of those there are.
    CHECK(h.call(u, "EnumDisplaySettingsA", {0, uint32_t(-1), mode}) == 1 && cpu.read32(mode + 108) == 640 &&
          cpu.read32(mode + 104) == 32);
    uint32_t modes = 0;
    while (h.call(u, "EnumDisplaySettingsA", {0, modes, mode}) == 1) {
        CHECK(h.call(u, "ChangeDisplaySettingsA", {mode, 2}) == 0);
        ++modes;
    }
    CHECK(modes == 9);
}

// Printing with no printer there: none listed, no context but the display's, and no document.
void testPrinting() {
    Harness h;
    const char *g = "GDI32.dll";
    const uint32_t counts = h.process.memory().alloc(8);
    h.cpu.write32(counts, 9);
    h.cpu.write32(counts + 4, 9);
    CHECK(h.call("WINSPOOL.DRV", "EnumPrintersA", {1, 0, 2, h.process.memory().alloc(64), 64, counts, counts + 4}) ==
          1);
    CHECK(h.cpu.read32(counts) == 0 && h.cpu.read32(counts + 4) == 0);
    CHECK(h.call(g, "CreateDCA", {0, h.text("A Printer"), 0, 0}) == 0);
    CHECK(h.call("KERNEL32.dll", "GetLastError", {}) == 1801); // ERROR_INVALID_PRINTER_NAME
    const uint32_t display = h.call(g, "CreateDCA", {h.text("Display"), 0, 0, 0});
    CHECK(display != 0);
    CHECK(h.call(g, "StartDocA", {display, 0}) == 0xffffffffu); // SP_ERROR
    for (const char *name : {"StartPage", "EndPage", "EndDoc"})
        CHECK(h.call(g, name, {display}) == 0xffffffffu);
}

// Printing with a printer: listed and described; a page of a document drawn
// and handed over; and what's out of order refused.
void testPrinter() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const char *g = "GDI32.dll";
    std::vector<std::string> printed;
    std::vector<uint32_t> page;
    x86::Win32Process::Printer printer;
    printer.name = "A Printer";
    printer.width = 200;
    printer.height = 100;
    printer.dotsPerInch = 50;
    printer.printed = [&](const std::string &document, int number, const std::vector<uint32_t> &pixels, int width,
                          int height) {
        printed.push_back(document + " " + std::to_string(number) + " " + std::to_string(width) + "x" +
                          std::to_string(height));
        page = pixels;
    };
    h.process.useEraGdi();
    h.process.usePrinter(printer);

    // EnumPrintersA: how much room it takes, then a PRINTER_INFO_2.
    const uint32_t counts = h.process.memory().alloc(8);
    CHECK(h.call("WINSPOOL.DRV", "EnumPrintersA", {1, 0, 2, 0, 0, counts, counts + 4}) == 0);
    CHECK(h.call("KERNEL32.dll", "GetLastError", {}) == 122); // ERROR_INSUFFICIENT_BUFFER
    const uint32_t needed = cpu.read32(counts);
    CHECK(needed > 84 && cpu.read32(counts + 4) == 0);
    const uint32_t info = h.process.memory().alloc(needed);
    CHECK(h.call("WINSPOOL.DRV", "EnumPrintersA", {1, 0, 2, info, needed, counts, counts + 4}) == 1);
    CHECK(cpu.read32(counts + 4) == 1 && cpu.string(cpu.read32(info + 4)) == "A Printer");
    CHECK(h.call("WINSPOOL.DRV", "EnumPrintersA", {1, 0, 9, info, needed, counts, counts + 4}) == 0);

    CHECK(h.call(g, "CreateDCA", {0, h.text("Another"), 0, 0}) == 0);
    const uint32_t display = h.call(g, "CreateDCA", {h.text("DISPLAY"), 0, 0, 0});
    const uint32_t dc = h.call(g, "CreateDCA", {0, cpu.read32(info + 4), 0, 0});
    CHECK(display != 0 && dc != 0 && dc != display);
    CHECK(h.call(g, "GetDeviceCaps", {dc, 8}) == 200 && h.call(g, "GetDeviceCaps", {dc, 10}) == 100);
    CHECK(h.call(g, "GetDeviceCaps", {dc, 90}) == 50 && h.call(g, "GetDeviceCaps", {dc, 2}) == 2);
    CHECK(h.call(g, "GetDeviceCaps", {dc, 4}) == 102); // 200 dots at 50 an inch, in millimetres
    CHECK(h.call(g, "GetDeviceCaps", {display, 8}) == uint32_t(h.process.screenWidth));

    const uint32_t doc = h.process.memory().alloc(12);
    cpu.write32(doc, 12);
    cpu.write32(doc + 4, h.text("Award"));
    cpu.write32(doc + 8, 0);
    const uint32_t error = 0xffffffffu; // SP_ERROR
    CHECK(h.call(g, "StartPage", {dc}) == error);
    CHECK(h.call(g, "StartDocA", {display, doc}) == error);
    CHECK(h.call(g, "StartDocA", {dc, doc}) == 1);
    CHECK(h.call(g, "StartDocA", {dc, doc}) == error);
    CHECK(h.call(g, "EndPage", {dc}) == error);

    // A 2 by 1 DIB, red and blue, over the page's lower half; text centred in the upper.
    const uint32_t dib = h.process.memory().alloc(40);
    for (uint32_t i = 0; i < 40; i += 4)
        cpu.write32(dib + i, 0);
    cpu.write32(dib, 40);
    cpu.write32(dib + 4, 2);
    cpu.write32(dib + 8, 1);
    cpu.write16(dib + 12, 1);
    cpu.write16(dib + 14, 32);
    const uint32_t bits = h.process.memory().alloc(8);
    cpu.write32(bits, 0xff0000);
    cpu.write32(bits + 4, 0x0000ff);
    CHECK(h.call(g, "StartPage", {dc}) == 1);
    CHECK(h.call(g, "StretchDIBits", {dc, 0, 50, 200, 50, 0, 0, 2, 1, bits, dib, 0, 0xcc0020}) == 1);
    const uint32_t font =
        h.call(g, "CreateFontA", {uint32_t(-20), 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, h.text("Arial")});
    h.call(g, "SelectObject", {dc, font});
    h.call(g, "SetTextAlign", {dc, 6});
    h.call(g, "SetTextColor", {dc, 0x008000});
    const uint32_t size = h.process.memory().alloc(8);
    CHECK(h.call(g, "GetTextExtentPoint32A", {dc, h.text("HHH"), 3, size}) == 1);
    const int wide = int(cpu.read32(size));
    CHECK(wide > 35 && wide < 50); // an Arial H is 0.72 of the em
    CHECK(h.call(g, "TextOutA", {dc, 100, 10, h.text("HHH"), 3}) == 1);
    CHECK(printed.empty());
    CHECK(h.call(g, "EndPage", {dc}) == 1);
    CHECK(printed == std::vector<std::string>{"Award 1 200x100"});
    CHECK(page.size() == 20000);
    CHECK(page[0] == 0xffffff && page[75 * 200 + 10] == 0xff0000 && page[75 * 200 + 190] == 0x0000ff);
    int left = 200;
    int right = -1;
    bool green = false;
    for (int y = 0; y < 50; ++y)
        for (int x = 0; x < 200; ++x)
            if (const uint32_t v = page[size_t(y * 200 + x)]; v != 0xffffff) {
                left = std::min(left, x);
                right = std::max(right, x);
                green = green || v == 0x008000;
            }
    CHECK(green && left >= 100 - wide / 2 - 1 && right <= 100 + wide / 2 + 1 && right - left > 30);

    // The next page starts blank; one not ended isn't printed.
    CHECK(h.call(g, "StartPage", {dc}) == 1 && h.call(g, "EndPage", {dc}) == 1);
    CHECK(printed.size() == 2 && printed[1] == "Award 2 200x100");
    CHECK(std::all_of(page.begin(), page.end(), [](uint32_t v) { return v == 0xffffff; }));
    CHECK(h.call(g, "StartPage", {dc}) == 1 && h.call(g, "EndDoc", {dc}) == 1);
    CHECK(h.call(g, "EndDoc", {dc}) == error && printed.size() == 2);
    CHECK(h.call(g, "DeleteDC", {dc}) == 1);
    CHECK(h.call(g, "StartDocA", {dc, doc}) == error);
}

// Brushes, FillRect and PatBlt in a clipping rectangle and a window
// origin, and GetObjectA.
void testGdi() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const char *g = "GDI32.dll";
    // An 8 by 4 top-down DIB section of 32 bits.
    const uint32_t info = h.process.memory().alloc(40);
    cpu.write32(info, 40);
    cpu.write32(info + 4, 8);
    cpu.write32(info + 8, uint32_t(-4));
    cpu.write16(info + 12, 1);
    cpu.write16(info + 14, 32);
    const uint32_t bitsOut = h.process.memory().alloc(4);
    const uint32_t dc = h.call(g, "CreateCompatibleDC", {0});
    const uint32_t dib = h.call(g, "CreateDIBSection", {dc, info, 0, bitsOut, 0, 0});
    const uint32_t pixels = cpu.read32(bitsOut);
    h.call(g, "SelectObject", {dc, dib});
    auto at = [&](uint32_t x, uint32_t y) { return cpu.read32(pixels + y * 32 + x * 4) & 0xffffff; };

    // FillRect with a solid brush, then with a system colour (COLOR_WINDOW + 1).
    const uint32_t rect = h.process.memory().alloc(16);
    auto setRect = [&](uint32_t l, uint32_t t, uint32_t r, uint32_t b) {
        cpu.write32(rect, l);
        cpu.write32(rect + 4, t);
        cpu.write32(rect + 8, r);
        cpu.write32(rect + 12, b);
    };
    const uint32_t red = h.call(g, "CreateSolidBrush", {0x0000ff});
    setRect(0, 0, 8, 4);
    CHECK(h.call("USER32.dll", "FillRect", {dc, rect, red}) == 1 && at(0, 0) == 0xff0000 && at(7, 3) == 0xff0000);
    setRect(0, 0, 1, 1);
    CHECK(h.call("USER32.dll", "FillRect", {dc, rect, 5 + 1}) == 1 && at(0, 0) == 0xffffff && at(1, 0) == 0xff0000);

    // PatBlt with the brush selected, within the clipping rectangle, by
    // the window's origin.
    const uint32_t blue = h.call(g, "CreateSolidBrush", {0xff0000});
    const uint32_t before = h.call(g, "SelectObject", {dc, blue});
    CHECK(before == h.call(g, "GetStockObject", {0}));
    const uint32_t region = h.call(g, "CreateRectRgn", {2, 1, 6, 3});
    CHECK(h.call(g, "SelectClipRgn", {dc, region}) == 2);
    CHECK(h.call(g, "PatBlt", {dc, 0, 0, 8, 4, 0xf00021}) == 1 && at(2, 1) == 0x0000ff && at(5, 2) == 0x0000ff &&
          at(1, 1) == 0xff0000 && at(6, 2) == 0xff0000 && at(2, 0) == 0xff0000);
    CHECK(h.call(g, "SelectClipRgn", {dc, 0}) == 2);
    CHECK(h.call(g, "SetWindowOrgEx", {dc, 4, 0, 0}) == 1);
    CHECK(h.call(g, "PatBlt", {dc, 4, 3, 1, 1, 0x000042}) == 1 && at(0, 3) == 0 && at(4, 3) == 0xff0000);
    CHECK(h.call(g, "PatBlt", {dc, 4, 3, 1, 1, 0x550009}) == 1 && at(0, 3) == 0xffffff);
    CHECK(h.call(g, "PatBlt", {dc, 0, 0, 1, 1, 0x660046}) == 0); // SRCINVERT has a source
    h.call(g, "SetWindowOrgEx", {dc, 0, 0, 0});

    // GetObjectA: the DIB section, as a BITMAP and a DIBSECTION; a brush.
    const uint32_t object = h.process.memory().alloc(84);
    CHECK(h.call(g, "GetObjectA", {dib, 24, object}) == 24 && cpu.read32(object + 4) == 8 &&
          cpu.read32(object + 8) == 4 && cpu.read32(object + 12) == 32 && cpu.read16(object + 18) == 32 &&
          cpu.read32(object + 20) == pixels);
    CHECK(h.call(g, "GetObjectA", {dib, 84, object}) == 84 && cpu.read32(object + 24) == 40 &&
          int32_t(cpu.read32(object + 32)) == -4);
    CHECK(h.call(g, "GetObjectA", {blue, 0, 0}) == 12 && h.call(g, "GetObjectA", {blue, 12, object}) == 12 &&
          cpu.read32(object) == 0 && cpu.read32(object + 4) == 0xff0000);
    CHECK(h.call(g, "GetObjectA", {region, 84, object}) == 0);

    CHECK(h.call(g, "GdiSetBatchLimit", {1}) == 20 && h.call(g, "GdiSetBatchLimit", {0}) == 1);
}

// GDI for games of Windows 3.1's time: shapes, brushes, masks, clipping, text.
void testEraGdi() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const char *g = "GDI32.dll";
    const char *u = "USER32.dll";
    h.process.useEraGdi();
    // Room for a 16 by 8 top-down DIB section's header, a RECT, points and text.
    const uint32_t info = h.process.memory().alloc(48);
    cpu.write32(info, 40);
    cpu.write32(info + 4, 16);
    cpu.write32(info + 8, uint32_t(-8));
    cpu.write16(info + 12, 1);
    cpu.write16(info + 14, 32);
    const uint32_t out = h.process.memory().alloc(64);
    const uint32_t dc = h.call(g, "CreateCompatibleDC", {0});
    const uint32_t dib = h.call(g, "CreateDIBSection", {dc, info, 0, out, 0, 0});
    const uint32_t pixels = cpu.read32(out);
    h.call(g, "SelectObject", {dc, dib});
    const auto at = [&](uint32_t x, uint32_t y) { return cpu.read32(pixels + y * 64 + x * 4) & 0xffffff; };
    const auto words = [&](const std::vector<int> &v) {
        for (size_t i = 0; i < v.size(); ++i)
            cpu.write32(out + uint32_t(i) * 4, uint32_t(v[i]));
        return out;
    };
    const auto clear = [&] { h.call(g, "PatBlt", {dc, 0, 0, 16, 8, 0x42}); };

    // A rectangle: a red pen round a green brush, its right and bottom left out.
    const uint32_t pen = h.call(g, "CreatePen", {0, 1, 0x0000ff});
    const uint32_t blackPen = h.call(g, "SelectObject", {dc, pen});
    CHECK(blackPen == h.call(g, "GetStockObject", {7}) && h.call(g, "SelectObject", {dc, pen}) == pen);
    h.call(g, "SelectObject", {dc, h.call(g, "CreateSolidBrush", {0x00ff00})});
    CHECK(h.call(g, "Rectangle", {dc, 1, 1, 6, 5}) == 1);
    CHECK(at(1, 1) == 0xff0000 && at(5, 4) == 0xff0000 && at(2, 2) == 0x00ff00 && at(6, 4) == 0 && at(5, 5) == 0);
    // A line stops short of its end, which is where the next starts.
    clear();
    h.call(g, "MoveToEx", {dc, 2, 3, 0});
    CHECK(h.call(g, "LineTo", {dc, 6, 3}) == 1 && at(2, 3) == 0xff0000 && at(5, 3) == 0xff0000 && at(6, 3) == 0);
    CHECK(h.call(g, "GetCurrentPositionEx", {dc, out}) == 1 && cpu.read32(out) == 6 && cpu.read32(out + 4) == 3);
    // R2_XORPEN twice leaves what was there.
    CHECK(h.call(g, "SetROP2", {dc, 7}) == 13 && h.call(g, "SetROP2", {dc, 17}) == 0);
    h.call(g, "MoveToEx", {dc, 2, 3, 0});
    h.call(g, "LineTo", {dc, 6, 3});
    CHECK(at(2, 3) == 0 && at(5, 3) == 0 && h.call(g, "SetROP2", {dc, 13}) == 7);
    // A polygon's inside, with no pen; too few points, or none to read.
    h.call(g, "SelectObject", {dc, h.call(g, "GetStockObject", {8})});
    CHECK(h.call(g, "Polygon", {dc, words({0, 0, 8, 0, 8, 6, 0, 6}), 4}) == 1 && at(3, 3) == 0x00ff00 && at(9, 3) == 0);
    CHECK(h.call(g, "Polygon", {dc, out, 1}) == 0 && h.call(g, "Polyline", {dc, 0xfffffff0u, 2}) == 0);
    CHECK(h.call(g, "PolyPolygon", {dc, out, 0xfffffff0u, 1}) == 0);
    // An ellipse leaves its corners.
    clear();
    CHECK(h.call(g, "Ellipse", {dc, 0, 0, 16, 8}) == 1 && at(8, 4) == 0x00ff00 && at(0, 0) == 0 && at(15, 7) == 0);
    // Filling up to a border, then all of one colour.
    clear();
    h.call(u, "FrameRect", {dc, words({2, 2, 8, 7}), h.call(g, "GetStockObject", {0})});
    CHECK(at(2, 2) == 0xffffff && at(7, 6) == 0xffffff && at(3, 3) == 0);
    CHECK(h.call(g, "FloodFill", {dc, 4, 4, 0xffffff}) == 1 && at(3, 3) == 0x00ff00 && at(6, 5) == 0x00ff00 &&
          at(1, 1) == 0);
    CHECK(h.call(g, "ExtFloodFill", {dc, 0, 0, 0, 1}) == 1 && at(15, 7) == 0x00ff00 && at(2, 2) == 0xffffff);
    CHECK(h.call(g, "ExtFloodFill", {dc, 0, 0, 0, 1}) == 0);

    // A 1-bit pattern: 0s in the text colour, 1s in the background's, from the brush's origin.
    clear();
    cpu.write16(out, 0x00aa);
    const uint32_t stripes = h.call(g, "CreateBitmap", {8, 1, 1, 1, out});
    const uint32_t pattern = h.call(g, "CreatePatternBrush", {stripes});
    h.call(g, "SetTextColor", {dc, 0x0000ff});
    h.call(g, "SetBkColor", {dc, 0xff0000});
    h.call(g, "SelectObject", {dc, pattern});
    h.call(g, "PatBlt", {dc, 0, 0, 16, 8, 0xf00021});
    CHECK(at(0, 0) == 0x0000ff && at(1, 0) == 0xff0000 && at(8, 7) == 0x0000ff);
    h.call(g, "SetBrushOrgEx", {dc, 1, 0, 0});
    h.call(g, "PatBlt", {dc, 0, 0, 16, 8, 0xf00021});
    CHECK(at(0, 0) == 0xff0000 && at(1, 0) == 0x0000ff);
    // A hatched one leaves its gaps when the background is transparent.
    clear();
    h.call(g, "SelectObject", {dc, h.call(g, "CreateHatchBrush", {1, 0x00ff00})});
    h.call(g, "SetBkMode", {dc, 1});
    h.call(g, "PatBlt", {dc, 0, 0, 16, 8, 0xf00021});
    int lines = 0;
    for (uint32_t x = 0; x < 8; ++x)
        lines += at(x, 0) == 0x00ff00;
    CHECK(lines == 1 && h.call(g, "CreateHatchBrush", {6, 0}) == 0);

    // A sprite's mask: its background colour made 1s, then used to keep what's behind.
    const uint32_t maskDc = h.call(g, "CreateCompatibleDC", {dc});
    const uint32_t mask = h.call(g, "CreateBitmap", {16, 8, 1, 1, 0});
    h.call(g, "SelectObject", {maskDc, mask});
    clear();
    h.call(g, "SetPixel", {dc, 3, 2, 0x123456});
    CHECK(h.call(g, "GetPixel", {dc, 3, 2}) == 0x123456 && h.call(g, "GetPixel", {dc, 16, 0}) == 0xffffffff);
    h.call(g, "SetBkColor", {dc, 0});
    CHECK(h.call(g, "BitBlt", {maskDc, 0, 0, 16, 8, dc, 0, 0, 0xcc0020}) == 1);
    CHECK(h.call(g, "GetPixel", {maskDc, 3, 2}) == 0 && h.call(g, "GetPixel", {maskDc, 4, 2}) == 0xffffff);
    h.call(g, "SetBkColor", {dc, 0xffffff});
    h.call(g, "SetTextColor", {dc, 0x0000ff});
    CHECK(h.call(g, "BitBlt", {dc, 0, 0, 16, 8, maskDc, 0, 0, 0xcc0020}) == 1 && at(3, 2) == 0xff0000 &&
          at(4, 2) == 0xffffff);
    // An operation with the source and the brush: MERGECOPY, both.
    h.call(g, "SelectObject", {dc, h.call(g, "CreateSolidBrush", {0x00ffff})});
    CHECK(h.call(g, "BitBlt", {dc, 0, 0, 16, 8, maskDc, 0, 0, 0xc000ca}) == 1 && at(4, 2) == 0xffff00);

    // Blits and shapes keep to the clipping rectangle and the origins, which are saved and restored.
    clear();
    CHECK(h.call(g, "SaveDC", {dc}) == 1 && h.call(g, "IntersectClipRect", {dc, 4, 2, 100, 6}) == 2);
    h.call(g, "SetViewportOrgEx", {dc, 1, 0, 0});
    CHECK(h.call(g, "GetClipBox", {dc, out}) == 2 && cpu.read32(out) == 3 && cpu.read32(out + 8) == 15);
    h.call(g, "BitBlt", {dc, 0, 0, 16, 8, maskDc, 1, 0, 0xcc0020});
    CHECK(at(3, 3) == 0 && at(4, 1) == 0 && at(4, 2) == 0xffffff && at(4, 5) == 0xffffff && at(4, 6) == 0);
    CHECK(h.call(g, "RestoreDC", {dc, uint32_t(-1)}) == 1 && h.call(g, "RestoreDC", {dc, uint32_t(-1)}) == 0);
    CHECK(h.call(g, "GetClipBox", {dc, out}) == 2 && cpu.read32(out) == 0 && cpu.read32(out + 8) == 16);

    // The bottom row of a bottom-up DIB of 4 bits, by itself, to the device.
    clear();
    const uint32_t four = h.process.memory().alloc(40 + 64);
    cpu.write32(four, 40);
    cpu.write32(four + 4, 2);
    cpu.write32(four + 8, 2);
    cpu.write16(four + 12, 1);
    cpu.write16(four + 14, 4);
    cpu.write32(four + 40 + 4, 0xff0000); // RGBQUADs: red, then blue
    cpu.write32(four + 40 + 8, 0x0000ff);
    cpu.write32(out, 0x12);
    CHECK(h.call(g, "SetDIBitsToDevice", {dc, 5, 1, 2, 2, 0, 0, 0, 1, out, four, 0, 0xcc0020}) == 1);
    CHECK(at(5, 2) == 0xff0000 && at(6, 2) == 0x0000ff && at(5, 1) == 0);
    CHECK(h.call(g, "SetDIBitsToDevice", {dc, 5, 1, 2, 2, 0, 0, 2, 1, out, four, 0}) == 0);

    // Text: its measures, its height in a rectangle, and that it's centred.
    clear();
    CHECK(h.call(g, "GetTextMetricsA", {dc, out}) == 1 && cpu.read32(out) == cpu.read32(out + 4) + cpu.read32(out + 8));
    const uint32_t line = cpu.read32(out);
    const uint32_t two = h.text("one two");
    CHECK(h.call(u, "DrawTextA", {dc, two, uint32_t(-1), words({0, 0, 24, 100}), 0x410}) == 2 * line);
    CHECK(h.call(u, "DrawTextA", {dc, two, uint32_t(-1), words({0, 0, 24, 100}), 0x420}) == line);
    CHECK(h.call(u, "DrawTextA", {dc, h.text("&I"), uint32_t(-1), words({0, 0, 16, 8}), 0x21}) == line);
    bool inked = false;
    for (uint32_t y = 0; y < 8; ++y) {
        CHECK(at(0, y) == 0 && at(15, y) == 0);
        for (uint32_t x = 5; x < 11; ++x)
            inked |= at(x, y) == 0xff0000;
    }
    CHECK(inked);
}

// The palette of an 8-bit display, shared by the windows and bitmaps on it.
void testSharedPalette() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    x86::Win32Process &process = h.process;
    const char *g = "GDI32.dll";
    process.screenBits = 8;
    process.useEraGdi();
    std::vector<uint32_t> received;
    const uint32_t proc = cpu.addNative("test!PaletteProc", [&](x86::Cpu &c) {
        if (c.arg(1) == 0x311)
            received.push_back(c.arg(2));
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0;
        return 16u;
    });
    const uint32_t wc = process.memory().alloc(40);
    cpu.write32(wc + 4, proc);
    cpu.write32(wc + 36, h.text("Shown"));
    CHECK(h.call("USER32.dll", "RegisterClassA", {wc}) != 0);
    const uint32_t window =
        h.call("USER32.dll", "CreateWindowExA",
               {0, h.text("Shown"), 0, 0x90000000u, 0, 0, 8, 4, 0, 0, 0, 0}); // WS_POPUP | WS_VISIBLE
    CHECK(window != 0);
    uint32_t shown = 0;
    process.windowDrawn = [&](uint32_t, const uint32_t *pixels, int, int) { shown = pixels[0] & 0xffffff; };

    const uint32_t dc = h.call("USER32.dll", "GetDC", {window});
    CHECK((h.call(g, "GetDeviceCaps", {dc, 38}) & 0x100) != 0 && h.call(g, "GetDeviceCaps", {dc, 104}) == 256);
    // LOGPALETTE: one plain colour, one to animate.
    const uint32_t logical = process.memory().alloc(12);
    cpu.write16(logical, 0x300);
    cpu.write16(logical + 2, 2);
    cpu.write32(logical + 4, 0x00332211);
    cpu.write32(logical + 8, 0x01665544);
    const uint32_t palette = h.call(g, "CreatePalette", {logical});
    h.call(g, "SelectPalette", {dc, palette, 0});
    CHECK(h.call(g, "RealizePalette", {dc}) == 2 && received.size() == 1 && received[0] == window);
    CHECK(h.call(g, "RealizePalette", {dc}) == 2 && received.size() == 1);
    const uint32_t entry = process.memory().alloc(8);
    CHECK(h.call(g, "GetSystemPaletteEntries", {dc, 10, 2, entry}) == 2 && cpu.read32(entry) == 0x332211 &&
          cpu.read32(entry + 4) == 0x665544);

    // A pixel of the animated entry changes on the window with no drawing.
    h.call(g, "SetPixel", {dc, 0, 0, 0x01000001});
    CHECK(shown == 0x445566);
    cpu.write32(entry, 0x01000080);
    CHECK(h.call(g, "AnimatePalette", {palette, 1, 1, entry}) == 1 && shown == 0x800000);
    CHECK((process.systemPalette().at(11) & 0xffffff) == 0x000080); // what DCI's programs are shown through
    // A bitmap for the window takes its pixels as they are, slots and all.
    const uint32_t memory = h.call(g, "CreateCompatibleDC", {dc});
    h.call(g, "SelectObject", {memory, h.call(g, "CreateCompatibleBitmap", {dc, 8, 4})});
    CHECK(h.call(g, "BitBlt", {memory, 0, 0, 8, 4, dc, 0, 0, 0xcc0020}) == 1);
    cpu.write32(entry, 0x01ff0000);
    h.call(g, "AnimatePalette", {palette, 1, 1, entry});
    CHECK(h.call(g, "GetPixel", {memory, 0, 0}) == 0xff0000 && shown == 0x0000ff);

    CHECK(h.call(g, "GetSystemPaletteUse", {dc}) == 1 && h.call(g, "SetSystemPaletteUse", {dc, 2}) == 1 &&
          h.call(g, "GetSystemPaletteUse", {dc}) == 2);
}

// An AVI of three 8 x 4 frames of Microsoft Video 1, ten a second: red,
// green, then blue, each two blocks of one colour.
std::vector<uint8_t> threeColourMovie() {
    std::vector<uint8_t> b;
    auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            b.push_back(uint8_t(v >> (8 * i)));
    };
    auto tag = [&](const char *t) { b.insert(b.end(), t, t + 4); };
    // Each chunk's size is put in once its data is.
    std::vector<size_t> open;
    auto begin = [&](const char *id, const char *type) {
        tag(id);
        open.push_back(b.size());
        u32(0);
        if (type)
            tag(type);
    };
    auto end = [&]() {
        const size_t at = open.back();
        open.pop_back();
        const uint32_t size = uint32_t(b.size() - at - 4);
        for (int i = 0; i < 4; ++i)
            b[at + size_t(i)] = uint8_t(size >> (8 * i));
    };
    begin("RIFF", "AVI ");
    begin("LIST", "hdrl");
    begin("avih", nullptr);
    u32(100000);
    b.resize(b.size() + 52);
    end();
    begin("LIST", "strl");
    begin("strh", nullptr);
    tag("vids");
    tag("MSVC");
    b.resize(b.size() + 48);
    end();
    begin("strf", nullptr);
    u32(40);
    u32(8);
    u32(4);
    u32(16u << 16 | 1); // planes, bits
    tag("CRAM");
    b.resize(b.size() + 20);
    end();
    end();
    end();
    begin("LIST", "movi");
    // A block of one colour: the colour with its top bit set, as b >= 0x80.
    for (uint32_t colour : {0xfc00u, 0x83e0u, 0x801fu}) {
        begin("00dc", nullptr);
        for (int block = 0; block < 2; ++block) {
            b.push_back(uint8_t(colour));
            b.push_back(uint8_t(colour >> 8));
        }
        end();
    }
    end();
    end();
    return b;
}

// A movie opened in an MCIWnd, played by the process's clock, sought and
// closed.
void testMciWnd(const std::filesystem::path &tmp) {
    Harness h;
    x86::Win32Process &process = h.process;
    x86::MciWnd movies(process);
    std::filesystem::create_directories(tmp);
    const std::vector<uint8_t> avi = test::threeColourMovie();
    std::ofstream(tmp / "movie.avi", std::ios::binary)
        .write(reinterpret_cast<const char *>(avi.data()), std::streamsize(avi.size()));
    process.mapPath = [&](const std::string &path, bool) -> std::optional<std::filesystem::path> {
        if (path == "C:\\MOVIE.AVI")
            return tmp / "movie.avi";
        if (path == "C:\\TEXT.AVI")
            return tmp / "text.avi";
        return std::nullopt;
    };
    uint32_t now = 1000;
    process.milliseconds = [&] { return now; };
    uint32_t shown = 0xffffffff;
    process.windowDrawn = [&](uint32_t, const uint32_t *pixels, int width, int height) {
        CHECK(width == 8 && height == 4);
        shown = pixels[0];
    };

    CHECK(h.call("MSVFW32.dll", "MCIWndRegisterClass", {}) == 1);
    const uint32_t w =
        h.call("USER32.dll", "CreateWindowExA", {0, h.text("MCIWndClass"), 0, 0x10000002, 0, 0, 100, 100, 0, 0, 0, 0});
    CHECK(w != 0);
    CHECK(process.sendMessage(w, 0x46a, 0, 0) == 524); // not ready
    CHECK(process.sendMessage(w, 0x499, 0, h.text("C:\\NONE.AVI")) == 275);
    std::ofstream(tmp / "text.avi") << "not a movie";
    CHECK(process.sendMessage(w, 0x499, 0, h.text("C:\\TEXT.AVI")) == 296);
    // Opened: the window takes the movie's size and shows its first frame.
    CHECK(process.sendMessage(w, 0x499, 0, h.text("C:\\MOVIE.AVI")) == 0);
    CHECK(process.window(w)->width == 8 && process.window(w)->height == 4 && shown == 0xff0000);
    CHECK(process.sendMessage(w, 0x467, 0, 0) == 0 && process.sendMessage(w, 0x469, 0, 0) == 3);
    CHECK(process.sendMessage(w, 0x466, 0, 0) == 0 && process.sendMessage(w, 0x46a, 0, 0) == 525);

    // Played: a frame each 100 ms, stopping at the end.
    process.sendMessage(w, 0x806, 0, 0);
    now += 150;
    CHECK(process.sendMessage(w, 0x466, 0, 0) == 1 && shown == 0x00ff00);
    const uint32_t mode = process.memory().alloc(16);
    CHECK(process.sendMessage(w, 0x46a, 16, mode) == 526 && h.cpu.string(mode) == "playing");
    now += 500;
    CHECK(process.sendMessage(w, 0x466, 0, 0) == 3 && shown == 0x0000ff);
    CHECK(process.sendMessage(w, 0x46a, 0, 0) == 525);

    // Paused partway, it stays; sought to the start, it shows frame 0.
    process.sendMessage(w, 0x807, 0, 0xffffffff);
    CHECK(process.sendMessage(w, 0x466, 0, 0) == 0 && shown == 0xff0000);
    process.sendMessage(w, 0x806, 0, 0);
    now += 120;
    process.sendMessage(w, 0x809, 0, 0);
    now += 1000;
    CHECK(process.sendMessage(w, 0x466, 0, 0) == 1 && process.sendMessage(w, 0x46a, 0, 0) == 529);
    process.sendMessage(w, 0x807, 0, 0xfffffffe);
    CHECK(process.sendMessage(w, 0x466, 0, 0) == 3 && shown == 0x0000ff);

    process.sendMessage(w, 0x804, 0, 0);
    CHECK(process.sendMessage(w, 0x469, 0, 0) == 0 && process.sendMessage(w, 0x46a, 0, 0) == 524);
    CHECK(h.call("USER32.dll", "DestroyWindow", {w}) == 1);
}

// MCI by its words and its numbers: a sound, music, a movie and a CD, each
// played by the clock, its answers, and what a window is told.
void testMci(const std::filesystem::path &tmp) {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    x86::Win32Process &process = h.process;
    std::filesystem::create_directories(tmp);
    // Half a second of 8-bit sound, all 0x40 steps up from silence.
    audio::Sound tone;
    tone.rate = 8000;
    tone.channels = 1;
    tone.samples.assign(4000, 0x2000);
    CHECK(writeFile(tmp / "tone.wav", audio::encodePcmWav(tone)));
    CHECK(writeFile(tmp / "movie.avi", threeColourMovie()));
    CHECK(writeFile(tmp / "text.wav", std::vector<uint8_t>{'n', 'o'}));
    // Two quarter notes at 120 a minute: format 0, 96 ticks to each.
    const uint8_t music[] = {'M', 'T', 'h',  'd',  0,  0,  0,    6,    0,    0,    0,    1,    0,    96,
                             'M', 'T', 'r',  'k',  0,  0,  0,    20,   0x00, 0x90, 60,   64,   0x60, 0x80,
                             60,  0,   0x00, 0x90, 62, 64, 0x60, 0x80, 62,   0,    0x00, 0xff, 0x2f, 0};
    CHECK(writeFile(tmp / "song.mid", std::vector<uint8_t>(std::begin(music), std::end(music))));
    process.mapPath = [&](const std::string &path, bool) -> std::optional<std::filesystem::path> {
        return tmp / path.substr(path.rfind('\\') + 1);
    };
    uint32_t now = 1000;
    process.milliseconds = [&] { return now; };
    audio::Mixer mixer(8000);
    x86::CdAudio cd(process);
    cd.disc = [] {
        x86::CdAudio::Disc disc;
        disc.tracks = 2;
        disc.lengthMs = [](int track) { return track == 2 ? 61000u : 0u; };
        return disc;
    };
    x86::Mci mci(process, {&mixer, nullptr, &cd});

    const uint32_t out = process.memory().alloc(128);
    const uint32_t message = process.memory().alloc(28);
    const uint32_t notified =
        h.call("USER32.dll", "CreateWindowExA", {0, h.text("STATIC"), 0, 0x80000000, 0, 0, 10, 10, 0, 0, 0, 0});
    std::string said;
    const auto say = [&](const std::string &command) {
        const uint32_t error = h.call("WINMM.dll", "mciSendStringA", {h.text(command), out, 128, notified});
        said = cpu.string(out);
        return error;
    };
    const auto ask = [&](const std::string &command) { return say(command) == 0 ? said : "error"; };
    // The last MM_MCINOTIFY's answer and device; 0 if there's none.
    const auto told = [&] {
        uint32_t last = 0;
        while (h.call("USER32.dll", "PeekMessageA", {message, notified, 0x3b9, 0x3b9, 1}))
            last = cpu.read32(message + 8) << 16 | cpu.read32(message + 12);
        return last;
    };

    // What's wrong with a command.
    CHECK(say("") == 267 && say("jump tone") == 261 && say("play") == 292 && say("status tone mode") == 263);
    CHECK(say("open \"tone.wav") == 294 && say("open none.wav") == 275 && say("open text.wav") == 296);
    CHECK(say("open tone.xyz") == 281 && say("open waveaudio") == 304 && say("open tone.wav loudly") == 259);
    CHECK(h.call("WINMM.dll", "mciGetErrorStringA", {275, out, 128}) == 1 && !cpu.string(out).empty() &&
          h.call("WINMM.dll", "mciGetErrorStringA", {5, out, 128}) == 0);

    // A sound: its measures, a part of it played, then told at the end.
    CHECK(ask("open tone.wav type waveaudio alias Beep") == "1" && say("open song.mid alias beep") == 289);
    CHECK(ask("status beep length") == "500" && ask("status beep mode") == "stopped" &&
          ask("status beep bitspersample") == "16" && ask("status beep time format") == "milliseconds");
    CHECK(say("set beep time format samples") == 0 && ask("status beep length") == "4000" &&
          say("set beep time format frames") == 293 && say("set beep time format ms") == 0);
    CHECK(say("play beep from 100 to 200 notify") == 0 && ask("status beep mode") == "playing" && told() == 0);
    std::vector<int16_t> samples(2 * 1000);
    mixer.mix(samples.data(), 1000);
    CHECK(samples[0] == 0x2000 && samples[2 * 798] == 0x2000 && samples[2 * 801] == 0);
    now += 60;
    CHECK(ask("status beep position") == "160");
    now += 60;
    mci.update();
    CHECK(told() == (1u << 16 | 1) && ask("status beep position") == "200" && ask("status beep mode") == "stopped");
    // Paused it keeps its place, and what it has to tell; stopped, it tells so; and played anew.
    CHECK(say("play beep from 0 notify") == 0);
    now += 100;
    CHECK(say("pause beep") == 0 && ask("status beep mode") == "paused" && told() == 0);
    now += 1000;
    CHECK(ask("status beep position") == "100" && say("resume beep") == 0 && ask("status beep mode") == "playing");
    CHECK(say("play beep from 0 notify") == 0 && told() == (2u << 16 | 1));
    CHECK(say("stop beep") == 0 && told() == (4u << 16 | 1));
    CHECK(say("play beep from 600") == 282 && say("seek beep to end") == 0 && ask("status beep position") == "500");
    CHECK(ask("capability beep can record") == "false" && ask("capability beep device type") == "waveaudio" &&
          ask("info beep file") == "tone.wav" && ask("sysinfo waveaudio quantity open") == "1");
    CHECK(h.call("WINMM.dll", "mciGetDeviceIDA", {h.text("BEEP")}) == 1);

    // By numbers: MCI_STATUS's length; a device that isn't there.
    const uint32_t parameters = process.memory().alloc(32);
    cpu.write32(parameters + 8, 1);
    CHECK(h.call("WINMM.dll", "mciSendCommandA", {1, 0x814, 0x100, parameters}) == 0 &&
          cpu.read32(parameters + 4) == 500);
    CHECK(h.call("WINMM.dll", "mciSendCommandA", {9, 0x814, 0x100, parameters}) == 257 &&
          h.call("WINMM.dll", "mciSendCommandA", {1, 0x814, 0x100, 0xfffffff0}) == 273);
    // Played with no opening, it's gone at its end.
    CHECK(say("play tone.wav") == 0 && ask("sysinfo all quantity open") == "2");
    now += 600;
    mci.update();
    CHECK(ask("sysinfo all quantity open") == "1");

    // Music: in sixteenths, faster at another tempo.
    CHECK(ask("open sequencer!song.mid alias song") == "2");
    CHECK(ask("status song time format") == "song pointer" && ask("status song length") == "8" &&
          ask("status song tempo") == "120" && ask("status song port") == "mapper");
    CHECK(say("play song from 4") == 0 && say("set song tempo 240") == 0 && ask("status song tempo") == "240");
    now += 130;
    CHECK(ask("status song position") == "6");
    now += 130;
    CHECK(ask("status song mode") == "stopped" && say("close song") == 0 && say("close song") == 263);

    // A CD, one at a time unless it's shared.
    CHECK(ask("open cdaudio alias disc shareable") == "2" && say("open cdaudio alias other") == 291 &&
          ask("open cdaudio alias other shareable") == "3" && say("close other") == 0);
    CHECK(ask("status disc number of tracks") == "2" && say("set disc time format tmsf") == 0 &&
          ask("status disc length track 2") == "01:01:00" && ask("status disc type track 2") == "audio");
    CHECK(say("play disc from 2:00:30") == 0);
    now += 1000;
    CHECK(ask("status disc position") == "02:00:31:00" && ask("status disc mode") == "playing");
    CHECK(say("close disc") == 0 && cd.trackPlaying() == 0);

    // A movie, in its own window and then in the program's.
    std::vector<uint32_t> shown; // the last picture: its window, size and first pixel
    process.windowDrawn = [&](uint32_t window, const uint32_t *pixels, int width, int height) {
        shown = {window, uint32_t(width), uint32_t(height), pixels[0] & 0xffffff};
    };
    CHECK(ask("open movie.avi alias film") == "2" && ask("status film length") == "3" &&
          ask("where film source") == "0 0 8 4" && ask("status film nominal frame rate") == "10000");
    const uint32_t own = uint32_t(std::stoul(ask("status film window handle")));
    CHECK(shown.empty() && !process.window(own)->visible && say("play film") == 0 && process.window(own)->visible);
    CHECK((shown == std::vector<uint32_t>{own, 8, 4, 0xff0000}));
    now += 110;
    mci.update();
    CHECK(shown[3] == 0x00ff00 && ask("status film position") == "1");
    CHECK(say("window film handle " + std::to_string(notified)) == 0 && say("put film destination at 2 0 6 8") == 0 &&
          !process.window(own)->visible && shown[0] == notified);
    CHECK(ask("where film destination") == "2 0 6 8");
    CHECK(say("put film destination") == 0 && shown[3] == 0x00ff00);
    CHECK(say("step film by 1") == 0 && shown[3] == 0x0000ff && say("step film") == 282 &&
          say("seek film to start") == 0 && shown[3] == 0xff0000);
    CHECK(say("play film repeat") == 0);
    now += 310;
    CHECK(ask("status film mode") == "playing" && ask("status film position") == "0");
    CHECK(say("close all") == 0 && ask("sysinfo all quantity open") == "0" && !process.window(own));
}

// With threads, a command waits, and what has ended is told by itself.
void testMciThreads(const std::filesystem::path &tmp) {
    Harness h;
    x86::Win32Process &process = h.process;
    process.useHostThreads();
    std::filesystem::create_directories(tmp);
    audio::Sound tone;
    tone.rate = 8000;
    tone.channels = 1;
    tone.samples.assign(320, 100); // 40 ms
    CHECK(writeFile(tmp / "tone.wav", audio::encodePcmWav(tone)));
    process.mapPath = [&](const std::string &, bool) { return std::optional(tmp / "tone.wav"); };
    x86::Mci mci(process, {});
    process.provideStdcall("TEST.dll", "Main", 0, [&](x86::Cpu &) {
        const auto say = [&](const char *command, uint32_t window) {
            return h.call("WINMM.dll", "mciSendStringA", {h.text(command), 0, 0, window});
        };
        const uint32_t start = process.milliseconds();
        CHECK(say("play tone.wav wait", 0) == 0 && process.milliseconds() - start >= 40);
        const uint32_t window =
            h.call("USER32.dll", "CreateWindowExA", {0, h.text("STATIC"), 0, 0x80000000, 0, 0, 10, 10, 0, 0, 0, 0});
        CHECK(say("open tone.wav alias tone", 0) == 0 && say("play tone notify", window) == 0);
        const uint32_t message = process.memory().alloc(28);
        CHECK(h.call("USER32.dll", "GetMessageA", {message, window, 0x3b9, 0x3b9}) == 1);
        CHECK(h.cpu.read32(message + 8) == 1);
        return 0u;
    });
    x86::Win32Process::Module exe;
    exe.entry = process.provided("TEST.dll", "Main");
    uint32_t exitCode = 0;
    CHECK(!process.run(exe, exitCode));
}

// Sounds from a file and from memory, over and over, and one that gives way.
void testPlaySound(const std::filesystem::path &tmp) {
    Harness h;
    std::filesystem::create_directories(tmp);
    audio::Sound tone;
    tone.rate = 8000;
    tone.channels = 1;
    tone.samples.assign(80, 1000);
    const std::vector<uint8_t> wav = audio::encodePcmWav(tone);
    CHECK(writeFile(tmp / "ding.wav", wav));
    h.process.mapPath = [&](const std::string &path, bool) -> std::optional<std::filesystem::path> {
        return tmp / path.substr(path.rfind('\\') + 1);
    };
    uint32_t now = 0;
    h.process.milliseconds = [&] { return now; };
    audio::Mixer mixer(8000);
    const x86::PlaySound player(h.process, &mixer);
    std::vector<int16_t> samples(2 * 200);
    const auto heard = [&] { // in the next 200 samples
        mixer.mix(samples.data(), 200);
        int count = 0;
        for (size_t i = 0; i < samples.size(); i += 2)
            count += samples[i] == 1000;
        return count;
    };
    const auto play = [&](uint32_t name, uint32_t flags) {
        return h.call("WINMM.dll", "sndPlaySoundA", {name, flags});
    };
    CHECK(play(h.text("ding"), 1) == 1 && heard() == 80);
    CHECK(play(h.text("dong.wav"), 1) == 0 && heard() == 0);
    const uint32_t memory = h.process.memory().alloc(uint32_t(wav.size()));
    for (uint32_t i = 0; i < wav.size(); ++i)
        h.cpu.write8(memory + i, wav[i]);
    CHECK(play(memory, 1 | 4 | 8) == 1 && heard() == 200);
    now += 100000;
    CHECK(play(h.text("ding"), 1 | 0x10) == 0 && heard() == 200); // SND_NOSTOP, and it loops still
    CHECK(play(0, 0) == 1 && heard() == 0);
    h.cpu.write32(memory + 4, 0xfffffff0); // past the memory's end
    CHECK(play(memory, 1 | 4) == 0);
    CHECK(h.call("WINMM.dll", "PlaySoundA", {h.text("Beep"), 0, 0x40005}) == 0); // no such resource
    // One there is, as the stand-ins for resources would have it.
    h.cpu.write32(memory + 4, uint32_t(wav.size()) - 8);
    h.process.provideStdcall("KERNEL32.dll", "FindResourceA", 3,
                             [](x86::Cpu &c) { return c.string(c.arg(2)) == "WAVE" ? 1u : 0u; });
    h.process.provideStdcall("KERNEL32.dll", "LoadResource", 2, [](x86::Cpu &c) { return c.arg(1); });
    h.process.provideStdcall("KERNEL32.dll", "LockResource", 1, [&](x86::Cpu &c) { return c.arg(0) ? memory : 0; });
    h.process.provideStdcall("KERNEL32.dll", "SizeofResource", 2, [&](x86::Cpu &) { return uint32_t(wav.size()); });
    CHECK(h.call("WINMM.dll", "PlaySoundA", {h.text("Beep"), 0, 0x40005}) == 1 && heard() == 80);
}

// Without SND_ASYNC, the call takes as long as the sound.
void testPlaySoundWaits(const std::filesystem::path &tmp) {
    Harness h;
    std::filesystem::create_directories(tmp);
    audio::Sound tone;
    tone.rate = 8000;
    tone.channels = 1;
    tone.samples.assign(400, 1000);
    CHECK(writeFile(tmp / "ding.wav", audio::encodePcmWav(tone)));
    h.process.mapPath = [&](const std::string &, bool) -> std::optional<std::filesystem::path> {
        return tmp / "ding.wav";
    };
    h.process.useHostThreads();
    const x86::PlaySound player(h.process, nullptr);
    h.process.provideStdcall("TEST.dll", "Main", 0, [&](x86::Cpu &) {
        const uint32_t started = h.process.milliseconds();
        CHECK(h.call("WINMM.dll", "sndPlaySoundA", {h.text("ding.wav"), 0}) == 1);
        CHECK(h.process.milliseconds() - started >= 50);
        return 0u;
    });
    x86::Win32Process::Module exe;
    exe.entry = h.process.provided("TEST.dll", "Main");
    uint32_t exitCode = 0;
    CHECK(!h.process.run(exe, exitCode));
}

// A frame drawn by the program into WinG's bitmap, on an 8-bit display and a deep one.
void testWinG(int depth) {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.screenBits = depth;
    const x86::WinG wing(h.process);
    const char *w = "WING32.dll";
    const char *g = "GDI32.dll";
    const uint32_t info = h.process.memory().alloc(40 + 1024);
    CHECK(h.call(w, "WinGRecommendDIBFormat", {info}) == 1 && cpu.read16(info + 14) == 8);
    CHECK(h.call(w, "WinGRecommendDIBFormat", {0xfffffff0}) == 0);
    cpu.write32(info + 4, 8);
    cpu.write32(info + 8, cpu.read32(info + 8) * 4);
    const uint32_t out = h.process.memory().alloc(64);
    const uint32_t dc = h.call(w, "WinGCreateDC", {});
    const uint32_t bitmap = h.call(w, "WinGCreateBitmap", {dc, info, out});
    const uint32_t pixels = cpu.read32(out);
    const uint32_t before = h.call(g, "SelectObject", {dc, bitmap});
    CHECK(dc && bitmap && pixels && before);
    CHECK(h.call(w, "WinGGetDIBPointer", {bitmap, out}) == pixels && cpu.read32(out + 4) == 8 &&
          cpu.read32(out + 8) == 4 && cpu.read16(out + 14) == 8);
    CHECK(h.call(w, "WinGGetDIBPointer", {bitmap, 0}) == pixels && h.call(w, "WinGGetDIBPointer", {before, 0}) == 0 &&
          h.call(w, "WinGGetDIBPointer", {0x12345, 0}) == 0);
    cpu.write32(out, 0x112233);
    cpu.write32(out + 4, 0x445566);
    CHECK(h.call(w, "WinGSetDIBColorTable", {dc, 100, 2, out}) == 2);
    CHECK(h.call(w, "WinGGetDIBColorTable", {dc, 101, 1, out + 8}) == 1 && cpu.read32(out + 8) == 0x445566);
    CHECK(h.call(w, "WinGGetDIBColorTable", {dc, 255, 9, out}) == 1 &&
          h.call(w, "WinGGetDIBColorTable", {dc, 0xffffffff, 9, out}) == 0 &&
          h.call(w, "WinGGetDIBColorTable", {dc, 0, 9, 0xfffffff0}) == 0);

    // The top row's first pixels, onto a deep picture: as they are, and at twice the size.
    cpu.write8(pixels + 3 * 8, 100);
    cpu.write8(pixels + 3 * 8 + 1, 101);
    const uint32_t deep = h.process.memory().alloc(40);
    for (uint32_t at = 0; at < 40; at += 4)
        cpu.write32(deep + at, 0);
    cpu.write32(deep, 40);
    cpu.write32(deep + 4, 16);
    cpu.write32(deep + 8, uint32_t(-8));
    cpu.write16(deep + 12, 1);
    cpu.write16(deep + 14, 32);
    const uint32_t to = h.call(g, "CreateCompatibleDC", {0});
    h.call(g, "SelectObject", {to, h.call(g, "CreateDIBSection", {to, deep, 0, out, 0, 0})});
    const uint32_t drawn = cpu.read32(out);
    const auto at = [&](uint32_t x, uint32_t y) { return cpu.read32(drawn + y * 64 + x * 4) & 0xffffff; };
    CHECK(h.call(w, "WinGBitBlt", {to, 1, 1, 8, 4, dc, 0, 0}) != 0 && at(1, 1) == 0x112233 && at(2, 1) == 0x445566);
    const uint32_t mode = h.call(g, "SetStretchBltMode", {to, 1});
    CHECK(h.call(w, "WinGStretchBlt", {to, 0, 0, 16, 8, dc, 0, 0, 8, 4}) != 0 && at(1, 1) == 0x112233 &&
          at(3, 1) == 0x445566 && h.call(g, "SetStretchBltMode", {to, mode}) == 1);

    // The palette and a brush of it, whose dots are its colours on any display.
    const uint32_t palette = h.call(w, "WinGCreateHalftonePalette", {});
    CHECK(h.call(g, "GetPaletteEntries", {palette, 0, 1, out}) == 1 && cpu.read32(out) == 0 &&
          h.call(g, "GetPaletteEntries", {palette, 255, 1, out}) == 1 && cpu.read32(out) == 0xffffff);
    const uint32_t brush = h.call(w, "WinGCreateHalftoneBrush", {to, 25, 0});
    CHECK(brush != 0 && h.call(w, "WinGCreateHalftoneBrush", {to, 25, 3}) == 0);
    h.call(g, "SelectObject", {to, brush});
    CHECK(h.call(g, "PatBlt", {to, 0, 0, 16, 8, 0xf00021}) == 1);
    int red = 0;
    for (uint32_t i = 0; i < 128; ++i) {
        CHECK(at(i % 16, i / 16) == 0 || at(i % 16, i / 16) == 0x330000);
        red += at(i % 16, i / 16) != 0;
    }
    CHECK(red == 64);
    CHECK(h.call(g, "DeleteObject", {bitmap}) == 1 && h.call(w, "WinGGetDIBPointer", {bitmap, 0}) == 0);
}

const test::Suite
    kSuite("common.unit.windows_more",
           {
               {"kernel", [](const std::filesystem::path &tmp) { testKernel(tmp / "kernel"); }},
               {"user", [](const std::filesystem::path &) { testUser(); }},
               {"printing", [](const std::filesystem::path &) { testPrinting(); }},
               {"printer", [](const std::filesystem::path &) { testPrinter(); }},
               {"gdi", [](const std::filesystem::path &) { testGdi(); }},
               {"era gdi", [](const std::filesystem::path &) { testEraGdi(); }},
               {"shared palette", [](const std::filesystem::path &) { testSharedPalette(); }},
               {"mciwnd", [](const std::filesystem::path &tmp) { testMciWnd(tmp / "mciwnd"); }},
               {"mci", [](const std::filesystem::path &tmp) { testMci(tmp / "mci"); }},
               {"wing, 8-bit display", [](const std::filesystem::path &) { testWinG(8); }},
               {"wing, 32-bit display", [](const std::filesystem::path &) { testWinG(32); }},
               {"play sound", [](const std::filesystem::path &tmp) { testPlaySound(tmp / "sounds"); }},
               {"play sound waits", [](const std::filesystem::path &tmp) { testPlaySoundWaits(tmp / "waits"); }},
               {"mci with threads", [](const std::filesystem::path &tmp) { testMciThreads(tmp / "mci-threads"); }},
           });

} // namespace
