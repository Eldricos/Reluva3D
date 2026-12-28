// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DCI (DCIMAN32.dll): the screen's memory drawn in, and windows watched.
//
//   reluva-tests common.unit.dciman

#include "emulation/x86/dciman.h"

#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <vector>

using namespace reluva;

namespace {

struct Program : test::ComProgram {
    x86::DirectX directX{process};
    x86::DciMan dciMan{process};

    explicit Program(int bits) {
        process.screenWidth = 64;
        process.screenHeight = 48;
        process.screenBits = bits;
    }
    uint32_t dci(const char *name, const std::vector<uint32_t> &args) { return run("DCIMAN32.dll", name, args); }
    uint32_t run(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        return at(process.provided(dll, name), args);
    }
    uint32_t at(uint32_t function, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(function, args, r));
        return r;
    }
    // The primary surface's DCISURFACEINFO.
    uint32_t primary() {
        const uint32_t out = memory(4);
        const uint32_t dc = dci("DCIOpenProvider", {});
        CHECK(dc != 0);
        CHECK(dci("DCICreatePrimary", {dc, out}) == 0);
        return cpu.read32(out);
    }
    uint32_t window(int x, int y, int width, int height) {
        CHECK(process.registerWindowClass("Watched", process.provided("USER32.dll", "DefWindowProcA")));
        const uint32_t name = memory(8);
        const char *const text = "Watched";
        for (uint32_t i = 0; text[i]; ++i)
            cpu.write8(name + i, uint8_t(text[i]));
        const uint32_t made = run("USER32.dll", "CreateWindowExA",
                                  {0, name, name, 0x90000000u, uint32_t(x), uint32_t(y), uint32_t(width),
                                   uint32_t(height), 0, 0, 0, 0}); // WS_POPUP | WS_VISIBLE
        CHECK(made != 0);
        return made;
    }
};

void testPrimary() {
    Program p(32);
    const uint32_t info = p.primary();
    CHECK(p.cpu.read32(info) == 72);
    CHECK(p.cpu.read32(info + 4) == 0x10); // DCI_PRIMARY | DCI_VISIBLE
    CHECK(p.cpu.read32(info + 12) == 0xff0000);
    CHECK(p.cpu.read32(info + 24) == 64);
    CHECK(p.cpu.read32(info + 28) == 48);
    CHECK(p.cpu.read32(info + 36) == 32);
    const uint32_t stride = p.cpu.read32(info + 32);
    const uint32_t pixels = p.cpu.read32(info + 40);

    CHECK(p.dci("DCIBeginAccess", {info, 2, 3, 10, 10}) == 0);
    p.cpu.write32(pixels + 3 * stride + 2 * 4, 0x123456);
    const uint64_t before = p.directX.frame().number;
    CHECK(p.dci("DCIEndAccess", {info}) == 0);
    CHECK(p.directX.frame().number > before);
    CHECK(p.directX.frame().width == 64);
    CHECK(p.directX.frame().pixels[3 * 64 + 2] == 0xff123456);

    // The same by the structure's own functions, as the header's macros call them.
    const uint32_t rect = p.memory(16);
    p.cpu.write32(rect + 8, 64);
    p.cpu.write32(rect + 12, 48);
    CHECK(p.at(p.cpu.read32(info + 60), {info, rect}) == 0);
    p.cpu.write32(pixels, 0xabcdef);
    p.at(p.cpu.read32(info + 64), {info});
    CHECK(p.directX.frame().pixels[0] == 0xffabcdef);

    CHECK(int32_t(p.dci("DCIBeginAccess", {info, 60, 0, 10, 10})) == -6); // past the edge
    p.process.screenBits = 16;
    CHECK(int32_t(p.dci("DCIBeginAccess", {info, 0, 0, 1, 1})) == -3); // the mode changed
    p.at(p.cpu.read32(info + 68), {info});
    CHECK(int32_t(p.dci("DCIBeginAccess", {info, 0, 0, 1, 1})) == -3);
}

// An 8-bit screen shows the colours the program realized with GDI.
void testPalette() {
    Program p(8);
    const uint32_t info = p.primary();
    CHECK(p.cpu.read32(info + 36) == 8);
    const uint32_t log = p.memory(4 + 4 * 256);
    p.cpu.write16(log, 0x300);
    p.cpu.write16(log + 2, 256);
    p.cpu.write32(log + 4 + 4 * 77, 0x01302010); // PC_RESERVED, blue 0x30
    const uint32_t palette = p.run("GDI32.dll", "CreatePalette", {log});
    const uint32_t dc = p.run("USER32.dll", "GetDC", {0});
    p.run("GDI32.dll", "SelectPalette", {dc, palette, 0});
    p.run("GDI32.dll", "RealizePalette", {dc});
    CHECK(p.dci("DCIBeginAccess", {info, 0, 0, 64, 48}) == 0);
    p.cpu.write8(p.cpu.read32(info + 40), 77);
    p.dci("DCIEndAccess", {info});
    CHECK(p.directX.frame().pixels[0] == 0xff102030);

    p.cpu.write32(log + 4, 0x01605040);
    p.run("GDI32.dll", "AnimatePalette", {palette, 77, 1, log + 4});
    p.dci("DCIBeginAccess", {info, 0, 0, 64, 48});
    p.dci("DCIEndAccess", {info});
    CHECK(p.directX.frame().pixels[0] == 0xff405060);
}

void testRefused() {
    Program p(32);
    const uint32_t out = p.memory(4);
    p.cpu.write32(out, 1);
    const uint32_t dc = p.dci("DCIOpenProvider", {});
    CHECK(int32_t(p.dci("DCICreateOffscreen", {dc, 0, 0, 0, 0, 8, 8, 0, 32, out})) == -4);
    CHECK(p.cpu.read32(out) == 0);
    CHECK(int32_t(p.dci("DCICreateOverlay", {dc, 0, out})) == -4);
    CHECK(int32_t(p.dci("DCIEnum", {dc, 0, 0, 0, 0})) == -4);
    CHECK(p.dci("DCICloseProvider", {dc}) != 0);
    // A PC without DirectDraw.
    x86::Cpu cpu{48u << 20, 2 * x86::Cpu::kUsualNatives};
    x86::Win32Process process{cpu};
    const x86::DciMan alone{process};
    const uint32_t at = process.memory().alloc(4);
    uint32_t result = 0;
    CHECK(!cpu.call(process.provided("DCIMAN32.dll", "DCICreatePrimary"), {1, at}, result));
    CHECK(int32_t(result) == -4);
}

void testWindows() {
    Program p(32);
    const uint32_t window = p.window(5, 6, 20, 10);
    const uint32_t watch = p.dci("WinWatchOpen", {window});
    CHECK(watch != 0);
    CHECK(p.dci("WinWatchDidStatusChange", {watch}) == 0);
    p.run("USER32.dll", "MoveWindow", {window, 7, 6, 20, 10, 0});
    CHECK(p.dci("WinWatchDidStatusChange", {watch}) == 1);

    const uint32_t rect = p.memory(16);
    const uint32_t size = p.dci("WinWatchGetClipList", {watch, 0, 0, 0});
    CHECK(size == 48);
    const uint32_t region = p.memory(size);
    CHECK(p.dci("WinWatchGetClipList", {watch, rect, size, region}) == size);
    CHECK(p.dci("WinWatchDidStatusChange", {watch}) == 0);
    const uint32_t expected[4] = {7, 6, 27, 16};
    for (uint32_t i = 0; i < 4; ++i) {
        CHECK(p.cpu.read32(rect + 4 * i) == expected[i]);
        CHECK(p.cpu.read32(region + 16 + 4 * i) == expected[i]);
        CHECK(p.cpu.read32(region + 32 + 4 * i) == expected[i]);
    }
    CHECK(p.cpu.read32(region + 8) == 1);
    CHECK(p.dci("WinWatchGetClipList", {watch, rect, 40, region}) == 0); // too little room
    CHECK(p.dci("GetWindowRegionData", {window, size, region}) == size);
    CHECK(p.cpu.read32(region + 32) == 7);
    CHECK(p.dci("GetDCRegionData", {p.run("USER32.dll", "GetDC", {window}), size, region}) == size);
    CHECK(p.cpu.read32(region + 32) == 7);
    CHECK(p.dci("GetDCRegionData", {p.dci("DCIOpenProvider", {}), size, region}) == size);
    CHECK(p.cpu.read32(region + 40) == 64);
    p.dci("WinWatchClose", {watch});
    CHECK(p.dci("WinWatchGetClipList", {watch, rect, size, region}) == 0);

    // What's shown is the window in front's part of the screen.
    const uint32_t info = p.primary();
    CHECK(p.dci("DCIBeginAccess", {info, 7, 6, 20, 10}) == 0);
    p.cpu.write32(p.cpu.read32(info + 40) + 6 * p.cpu.read32(info + 32) + 7 * 4, 0x00ff00);
    p.dci("DCIEndAccess", {info});
    CHECK(p.directX.frame().width == 20);
    CHECK(p.directX.frame().x == 7);
    CHECK(p.directX.frame().pixels[0] == 0xff00ff00);
}

const test::Suite kSuite("common.unit.dciman", {{"primary", [](const std::filesystem::path &) { testPrimary(); }},
                                                {"palette", [](const std::filesystem::path &) { testPalette(); }},
                                                {"refused", [](const std::filesystem::path &) { testRefused(); }},
                                                {"windows", [](const std::filesystem::path &) { testWindows(); }}});

} // namespace
