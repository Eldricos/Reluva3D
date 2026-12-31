// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// More of the Windows a program sees in the x86 emulator: atoms, INI
// files and messages; each thread's message queue; window properties and
// the display's mode; brushes, regions and DrawDib; MCIWnd's movies; the
// locale, text's size, pixels, text in Windows' TrueType fonts, the
// shell's allocator, no printers and no input method.
//
//   reluva-tests common.unit.windows_more

#include "common/stream.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/mciwnd.h"
#include "emulation/x86/win32.h"
#include "graphics/system_fonts.h"
#include "tests/support/test.h"

#include <bit>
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
}

// Brushes, FillRect and PatBlt in a clipping rectangle and a window
// origin, GetObjectA, and DrawDib.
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

    // DrawDibDraw: a 2 by 1 DIB of 8 bits, stretched to 4 by 2 (its source
    // the whole bitmap, by -1).
    const char *v = "MSVFW32.dll";
    const uint32_t small = h.process.memory().alloc(40 + 8);
    cpu.write32(small, 40);
    cpu.write32(small + 4, 2);
    cpu.write32(small + 8, 1);
    cpu.write16(small + 12, 1);
    cpu.write16(small + 14, 8);
    cpu.write32(small + 32, 2);
    cpu.write32(small + 40, 0x0000ff00); // RGBQUADs: green, then blue
    cpu.write32(small + 44, 0x000000ff);
    const uint32_t bits = h.process.memory().alloc(4);
    cpu.write16(bits, 0x0100);
    const uint32_t hdd = h.call(v, "DrawDibOpen", {});
    CHECK(hdd != 0 && h.call(v, "DrawDibSetPalette", {hdd, 0}) == 1);
    CHECK(h.call(v, "DrawDibDraw", {hdd, dc, 0, 0, 4, 2, small, bits, 0, 0, uint32_t(-1), uint32_t(-1), 0}) == 1);
    CHECK(at(0, 0) == 0x00ff00 && at(1, 1) == 0x00ff00 && at(2, 0) == 0x0000ff && at(3, 1) == 0x0000ff &&
          at(4, 0) != 0x0000ff);
    cpu.write32(small + 16, 1); // BI_RLE8: no codec here
    CHECK(h.call(v, "DrawDibDraw", {hdd, dc, 0, 0, 4, 2, small, bits, 0, 0, 2, 1, 0}) == 0);
    CHECK(h.call(v, "DrawDibClose", {hdd}) == 1 && h.call(v, "DrawDibClose", {hdd}) == 0);
    CHECK(h.call(g, "GdiSetBatchLimit", {1}) == 20 && h.call(g, "GdiSetBatchLimit", {0}) == 1);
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
    const std::vector<uint8_t> avi = threeColourMovie();
    std::ofstream(tmp / "movie.avi", std::ios::binary)
        .write(reinterpret_cast<const char *>(avi.data()), std::streamsize(avi.size()));
    process.mapPath = [&](const std::string &path, bool) -> std::optional<std::filesystem::path> {
        if (path == "C:\\MOVIE.AVI")
            return tmp / "movie.avi";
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

// An INI file written: a key changed, one added, one taken out, a section
// made and one taken out, the rest of the file as it was.
void testIniWrites(const std::filesystem::path &tmp) {
    Harness h;
    const char *k = "KERNEL32.dll";
    std::filesystem::create_directories(tmp);
    const std::string ini = "; kept\r\n[Settings]\r\nRoom=Title\r\nSpeed=2\r\n\r\n[Old]\r\nA=1\r\n";
    CHECK(writeFile(tmp / "game.ini", std::vector<uint8_t>(ini.begin(), ini.end())));
    h.process.mapPath = [&](const std::string &path, bool) -> std::optional<std::filesystem::path> {
        if (path == "C:\\GAME\\GAME.INI")
            return tmp / "game.ini";
        return std::nullopt;
    };
    const uint32_t file = h.text("C:\\GAME\\GAME.INI");
    const auto write = [&](const char *section, const char *key, const char *value) {
        return h.call(k, "WritePrivateProfileStringA",
                      {section ? h.text(section) : 0, key ? h.text(key) : 0, value ? h.text(value) : 0, file});
    };
    CHECK(write("settings", "ROOM", "Hall") == 1);
    CHECK(write("Settings", "Volume", "7") == 1);
    CHECK(write("Settings", "Speed", nullptr) == 1);
    CHECK(write("Old", nullptr, nullptr) == 1);
    CHECK(write("New", "B", "2") == 1);
    CHECK(write("None", "C", nullptr) == 1);
    std::vector<uint8_t> bytes;
    CHECK(readFile(tmp / "game.ini", bytes));
    CHECK(std::string(bytes.begin(), bytes.end()) ==
          "; kept\r\n[Settings]\r\nROOM=Hall\r\nVolume=7\r\n\r\n[New]\r\nB=2\r\n");
    // Read back as GetPrivateProfileStringA reads it.
    const uint32_t out = h.process.memory().alloc(16);
    CHECK(h.call(k, "GetPrivateProfileStringA", {h.text("Settings"), h.text("room"), 0, out, 16, file}) == 4 &&
          h.cpu.string(out) == "Hall");
    // Where nothing can be written, it fails.
    CHECK(h.call(k, "WritePrivateProfileStringA", {h.text("A"), h.text("B"), h.text("C"), h.text("D:\\X.INI")}) == 0);
}

// The locale and keyboard of US English, characters made lower case, and
// window classes' fields.
void testLocaleAndClasses() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const char *k = "KERNEL32.dll";
    const char *u = "USER32.dll";
    CHECK(h.call(k, "GetSystemDefaultLangID", {}) == 0x409 && h.call(k, "GetUserDefaultLCID", {}) == 0x409);
    CHECK(h.call(u, "GetKeyboardLayout", {0}) == 0x04090409);
    std::vector<std::string> locales;
    const uint32_t each = cpu.addNative("test!EachLocale", [&](x86::Cpu &c) {
        locales.push_back(c.string(c.arg(0)));
        c.reg[x86::Cpu::EAX] = 1;
        return 4u;
    });
    CHECK(h.call(k, "EnumSystemLocalesA", {each, 1}) == 1 && locales == std::vector<std::string>{"00000409"});

    // A string where it is, and a character by itself; code page 1252's
    // letters, not its multiplication sign.
    const uint32_t word = h.text("Scooby \xC9\xD7!");
    CHECK(h.call(u, "CharLowerA", {word}) == word && cpu.string(word) == "scooby \xE9\xD7!");
    CHECK(h.call(u, "CharLowerA", {'Q'}) == 'q' && h.call(u, "CharLowerA", {'7'}) == '7');

    const uint32_t wc = h.process.memory().alloc(40);
    const uint32_t proc = cpu.addNative("test!ClassProc", [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = c.arg(1) == 0x81 ? 1 : 0;
        return 16u;
    });
    cpu.write32(wc, 0x8);       // CS_DBLCLKS
    cpu.write32(wc + 4, proc);  // the procedure
    cpu.write32(wc + 24, 0x77); // the cursor
    cpu.write32(wc + 36, h.text("Mystery"));
    CHECK(h.call(u, "RegisterClassA", {wc}) != 0);
    const uint32_t w = h.call("USER32.dll", "CreateWindowExA", {0, h.text("Mystery"), 0, 0, 0, 0, 8, 8, 0, 0, 0, 0});
    CHECK(h.call(u, "GetClassLongA", {w, uint32_t(-26)}) == 0x8 &&
          h.call(u, "GetClassLongA", {w, uint32_t(-24)}) == proc &&
          h.call(u, "GetClassLongA", {w, uint32_t(-12)}) == 0x77 &&
          h.call(u, "GetClassLongA", {0x1234, uint32_t(-26)}) == 0);
    // Not while a window of it is there.
    CHECK(h.call(u, "UnregisterClassA", {h.text("MYSTERY"), 0}) == 0);
    h.call(u, "DestroyWindow", {w});
    CHECK(h.call(u, "UnregisterClassA", {h.text("MYSTERY"), 0}) == 1);
    CHECK(h.call(u, "UnregisterClassA", {h.text("Mystery"), 0}) == 0);
    CHECK(h.call(u, "RegisterClassA", {wc}) != 0);

    const uint32_t was = h.call(u, "SetCursor", {0x55});
    CHECK(h.call(u, "GetCursor", {}) == 0x55);
    h.call(u, "SetCursor", {was});
    CHECK(h.call(u, "GetWindowRgn", {w, 0}) == 0);
}

// A font made from a LOGFONTA, its metrics and how much text fits;
// pixels set and read, a region moved, and no printers.
void testTextAndPixels() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const char *g = "GDI32.dll";
    const uint32_t info = h.process.memory().alloc(40);
    cpu.write32(info, 40);
    cpu.write32(info + 4, 8);
    cpu.write32(info + 8, uint32_t(-4));
    cpu.write16(info + 12, 1);
    cpu.write16(info + 14, 32);
    const uint32_t bitsOut = h.process.memory().alloc(4);
    const uint32_t dc = h.call(g, "CreateCompatibleDC", {0});
    const uint32_t dib = h.call(g, "CreateDIBSection", {dc, info, 0, bitsOut, 0, 0});
    h.call(g, "SelectObject", {dc, dib});
    const uint32_t pixels = cpu.read32(bitsOut);

    const uint32_t logFont = h.process.memory().alloc(60);
    cpu.write32(logFont, uint32_t(-16));
    cpu.write32(logFont + 16, 700);
    cpu.writeString(logFont + 28, "Arial", 32);
    const uint32_t font = h.call(g, "CreateFontIndirectA", {logFont});
    CHECK(font != 0);
    h.call(g, "SelectObject", {dc, font});
    const uint32_t size = h.process.memory().alloc(8);
    CHECK(h.call(g, "GetTextExtentPoint32A", {dc, h.text("abcd"), 4, size}) == 1);
    const uint32_t width = cpu.read32(size) / 4;
    const uint32_t height = cpu.read32(size + 4);
    const uint32_t metrics = h.process.memory().alloc(56);
    CHECK(h.call(g, "GetTextMetricsA", {dc, metrics}) == 1 && cpu.read32(metrics) == height &&
          cpu.read32(metrics + 4) + cpu.read32(metrics + 8) == height && cpu.read32(metrics + 20) == width &&
          cpu.read32(metrics + 28) == 700);
    const uint32_t fit = h.process.memory().alloc(4);
    const uint32_t ends = h.process.memory().alloc(16);
    CHECK(h.call(g, "GetTextExtentExPointA", {dc, h.text("abcd"), 4, width * 2 + 1, fit, ends, size}) == 1 &&
          cpu.read32(fit) == 2 && cpu.read32(ends) == width && cpu.read32(ends + 12) == width * 4 &&
          cpu.read32(size) == width * 4);

    // A pixel set reads back as the colour; outside the bitmap or the clip, CLR_INVALID.
    CHECK(h.call(g, "SetPixel", {dc, 3, 2, 0x0000ff}) == 0x0000ff &&
          (cpu.read32(pixels + 2 * 32 + 12) & 0xffffff) == 0xff0000);
    CHECK(h.call(g, "GetPixel", {dc, 3, 2}) == 0x0000ff && h.call(g, "GetPixel", {dc, 8, 0}) == 0xffffffff);
    const uint32_t region = h.call(g, "CreateRectRgn", {0, 0, 2, 2});
    CHECK(h.call(g, "OffsetRgn", {region, 4, 1}) == 2);
    CHECK(h.call(g, "SelectClipRgn", {dc, region}) == 2);
    CHECK(h.call(g, "SetPixel", {dc, 3, 2, 0}) == 0xffffffff &&
          h.call(g, "SetPixel", {dc, 5, 2, 0xffffff}) == 0xffffff);
    CHECK(h.call(g, "OffsetRgn", {0x1, 1, 1}) == 0);

    CHECK(h.call(g, "CreateDCA", {0, h.text("Printer"), 0, 0}) == 0);
    CHECK(h.call(g, "StartDocA", {dc, 0}) == 0xffffffff);
    const uint32_t counts = h.process.memory().alloc(8);
    CHECK(h.call("WINSPOOL.DRV", "EnumPrintersA", {2, 0, 2, 0, 0, counts, counts + 4}) == 1 &&
          cpu.read32(counts) == 0 && cpu.read32(counts + 4) == 0);
    CHECK(h.call("WINSPOOL.DRV", "OpenPrinterA", {h.text("Printer"), counts, 0}) == 0);
}

// A 1-bit DIB section, as a text mask is drawn in: its two colours from
// the table, its leftmost pixel a byte's top bit, and text drawn into it.
void testMonochromeSection() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const char *g = "GDI32.dll";
    const uint32_t info = h.process.memory().alloc(48);
    cpu.write32(info, 40);
    cpu.write32(info + 4, 64);
    cpu.write32(info + 8, uint32_t(-16));
    cpu.write16(info + 12, 1);
    cpu.write16(info + 14, 1);
    cpu.write32(info + 40, 0x000000);
    cpu.write32(info + 44, 0xffffff);
    const uint32_t bitsOut = h.process.memory().alloc(4);
    const uint32_t dc = h.call(g, "CreateCompatibleDC", {0});
    const uint32_t dib = h.call(g, "CreateDIBSection", {dc, info, 0, bitsOut, 0, 0});
    CHECK(dib != 0);
    const uint32_t pixels = cpu.read32(bitsOut);
    h.call(g, "SelectObject", {dc, dib});
    CHECK(h.call(g, "SetPixel", {dc, 0, 1, 0xffffff}) == 0xffffff && cpu.read8(pixels + 8) == 0x80);
    CHECK(h.call(g, "SetPixel", {dc, 9, 1, 0xf0f0f0}) == 0xffffff && cpu.read8(pixels + 9) == 0x40);
    CHECK(h.call(g, "GetPixel", {dc, 1, 1}) == 0 && h.call(g, "GetPixel", {dc, 9, 1}) == 0xffffff);
    h.call(g, "SetTextColor", {dc, 0xffffff});
    h.call(g, "SetBkMode", {dc, 1});
    CHECK(h.call(g, "TextOutA", {dc, 0, 4, h.text("I"), 1}) == 1);
    bool inked = false;
    for (uint32_t i = 4 * 8; i < 16 * 8; ++i)
        inked = inked || cpu.read8(pixels + i) != 0;
    CHECK(inked);
}

// Text in the TrueType fonts the font mapper would choose (useSystemFonts):
// the System font's metrics, which programs copy into a font of their own;
// a face named; one by its pitch and family, where a fixed pitch asked for
// outweighs the family. The fonts' files are this computer's, so where it
// hasn't one its checks are left out.
void testTrueTypeText() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const char *g = "GDI32.dll";
    h.process.useSystemFonts(true);
    const uint32_t info = h.process.memory().alloc(48);
    cpu.write32(info, 40);
    cpu.write32(info + 4, 256);
    cpu.write32(info + 8, uint32_t(-64));
    cpu.write16(info + 12, 1);
    cpu.write16(info + 14, 1);
    cpu.write32(info + 44, 0xffffff);
    const uint32_t bitsOut = h.process.memory().alloc(4);
    const uint32_t dc = h.call(g, "CreateCompatibleDC", {0});
    h.call(g, "SelectObject", {dc, h.call(g, "CreateDIBSection", {dc, info, 0, bitsOut, 0, 0})});
    const uint32_t pixels = cpu.read32(bitsOut);
    const uint32_t metrics = h.process.memory().alloc(56);
    const uint32_t size = h.process.memory().alloc(8);

    // The System font, a bitmap font: bold, its pitch varying (the bit is
    // set), sans serif.
    const uint32_t first = h.call(g, "SelectObject", {dc, h.call(g, "GetStockObject", {13})});
    CHECK(h.call(g, "GetTextMetricsA", {dc, metrics}) == 1 && cpu.read32(metrics + 28) == 700 &&
          cpu.read8(metrics + 51) == 0x21);
    h.call(g, "SelectObject", {dc, first});

    auto font = [&](int32_t height, uint8_t pitchAndFamily, const char *face) {
        const uint32_t logFont = h.process.memory().alloc(60);
        cpu.write32(logFont, uint32_t(height));
        cpu.write32(logFont + 16, 700);
        cpu.write8(logFont + 27, pitchAndFamily);
        cpu.writeString(logFont + 28, face, 32);
        return h.call(g, "CreateFontIndirectA", {logFont});
    };
    auto width = [&](const char *s) {
        h.call(g, "GetTextExtentPoint32A", {dc, h.text(s), uint32_t(std::string(s).size()), size});
        return cpu.read32(size);
    };

    if (ttf::loadSystemFont("Arial", true)) {
        h.call(g, "SelectObject", {dc, font(-40, 0, "Arial")});
        CHECK(width("i") < width("W") && cpu.read32(size + 4) > 40);
        CHECK(h.call(g, "GetTextMetricsA", {dc, metrics}) == 1 && cpu.read32(metrics + 28) == 700 &&
              cpu.read8(metrics + 51) == 0x27 &&
              cpu.read32(metrics + 4) + cpu.read32(metrics + 8) == cpu.read32(metrics));
    }
    if (ttf::loadSystemFont("Courier New", true)) {
        // A cell 60 high, asked for as the System font's metrics have it:
        // FIXED_PITCH and FF_SWISS, so a fixed pitch over the family.
        h.call(g, "SelectObject", {dc, font(60, 0x21, "")});
        CHECK(width("i") == width("W") && cpu.read32(size + 4) == 60);
        CHECK(h.call(g, "GetTextMetricsA", {dc, metrics}) == 1 && cpu.read32(metrics) == 60 &&
              cpu.read8(metrics + 51) == 0x36);
        const uint32_t fit = h.process.memory().alloc(4);
        const uint32_t ends = h.process.memory().alloc(12);
        const uint32_t w = width("i");
        CHECK(h.call(g, "GetTextExtentExPointA", {dc, h.text("abc"), 3, w * 2, fit, ends, size}) == 1 &&
              cpu.read32(fit) == 2 && cpu.read32(ends + 8) == w * 3);
        h.call(g, "SetTextColor", {dc, 0xffffff});
        h.call(g, "SetBkMode", {dc, 1});
        CHECK(h.call(g, "TextOutA", {dc, 0, 0, h.text("W"), 1}) == 1);
        int inked = 0;
        for (uint32_t i = 0; i < 32 * 64; ++i)
            inked += std::popcount(cpu.read8(pixels + i));
        CHECK(inked > 100 && inked < int(w) * 60);
    }
}

// The shell's IMalloc, which allocates in the process's memory; nothing to
// open files with, and no input method.
void testShell() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t out = h.process.memory().alloc(4);
    CHECK(h.call("SHELL32.dll", "SHGetMalloc", {out}) == 0);
    const uint32_t malloc = cpu.read32(out);
    CHECK(h.call("SHELL32.dll", "SHGetMalloc", {out}) == 0 && cpu.read32(out) == malloc);
    const uint32_t vtable = cpu.read32(malloc);
    const auto method = [&](uint32_t index, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(cpu.read32(vtable + 4 * index), args, r));
        return r;
    };
    const uint32_t block = method(3, {malloc, 10});
    CHECK(block != 0 && method(6, {malloc, block}) >= 10 && method(7, {malloc, block}) == 1);
    cpu.writeString(block, "Velma", 10);
    const uint32_t moved = method(4, {malloc, block, 100});
    CHECK(moved != 0 && cpu.string(moved) == "Velma" && method(6, {malloc, moved}) >= 100);
    method(5, {malloc, moved});
    CHECK(method(7, {malloc, moved}) == 0);

    CHECK(h.call("SHELL32.dll", "ShellExecuteA", {0, 0, h.text("ReadMe.txt"), 0, 0, 1}) <= 32);
    CHECK(h.call("IMM32.dll", "ImmIsIME", {0x04090409}) == 0 && h.call("IMM32.dll", "ImmGetContext", {0}) == 0);
}

const test::Suite kSuite("common.unit.windows_more",
                         {
                             {"kernel", [](const std::filesystem::path &tmp) { testKernel(tmp / "kernel"); }},
                             {"user", [](const std::filesystem::path &) { testUser(); }},
                             {"gdi", [](const std::filesystem::path &) { testGdi(); }},
                             {"mciwnd", [](const std::filesystem::path &tmp) { testMciWnd(tmp / "mciwnd"); }},
                             {"ini writes", [](const std::filesystem::path &tmp) { testIniWrites(tmp / "ini"); }},
                             {"locale and classes", [](const std::filesystem::path &) { testLocaleAndClasses(); }},
                             {"text and pixels", [](const std::filesystem::path &) { testTextAndPixels(); }},
                             {"a 1-bit section", [](const std::filesystem::path &) { testMonochromeSection(); }},
                             {"TrueType text", [](const std::filesystem::path &) { testTrueTypeText(); }},
                             {"shell", [](const std::filesystem::path &) { testShell(); }},
                         });

} // namespace
