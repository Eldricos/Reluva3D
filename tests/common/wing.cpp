// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// WinG (WinG32.dll), and the parts of GDI's palettes and pattern brushes it
// stands on.
//
//   reluva-tests common.unit.wing

#include "emulation/x86/wing.h"

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <vector>

using namespace reluva;

namespace {

struct Program : test::ComProgram {
    x86::WinG winG{process};

    uint32_t wing(const char *name, const std::vector<uint32_t> &args) { return run("WING32.dll", name, args); }
    uint32_t gdi(const char *name, const std::vector<uint32_t> &args) { return run("GDI32.dll", name, args); }
    uint32_t run(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    // A 32-bit picture in memory to draw into: its context, and its pixels' address.
    uint32_t screen(uint32_t width, uint32_t height, uint32_t &pixels) {
        const uint32_t info = memory(40);
        cpu.write32(info, 40);
        cpu.write32(info + 4, width);
        cpu.write32(info + 8, uint32_t(-int32_t(height)));
        cpu.write16(info + 12, 1);
        cpu.write16(info + 14, 32);
        const uint32_t out = memory(4);
        const uint32_t dc = gdi("CreateCompatibleDC", {0});
        CHECK(gdi("SelectObject", {dc, gdi("CreateDIBSection", {dc, info, 0, out, 0, 0})}) != 0);
        pixels = cpu.read32(out);
        return dc;
    }
    uint32_t pixel(uint32_t address) { return cpu.read32(address) & 0xffffff; }
};

// What WinG's own guide has a program do: ask for the format, make the
// bitmap, draw in its memory, and show it.
void testBitmap() {
    Program p;
    const uint32_t info = p.memory(40 + 4 * 256);
    CHECK(p.wing("WinGRecommendDIBFormat", {info}) != 0);
    CHECK(p.cpu.read32(info) == 40);
    CHECK(p.cpu.read16(info + 14) == 8);
    const int32_t way = int32_t(p.cpu.read32(info + 8));
    CHECK(way == -1);
    p.cpu.write32(info + 4, 6);                   // 6 wide, so its rows take 8 bytes
    p.cpu.write32(info + 8, uint32_t(way * 4));   // 4 high
    p.cpu.write32(info + 40 + 4 * 1, 0x00102030); // RGBQUAD: red 0x10
    const uint32_t out = p.memory(4);
    const uint32_t dc = p.wing("WinGCreateDC", {});
    const uint32_t bitmap = p.wing("WinGCreateBitmap", {dc, info, out});
    CHECK(bitmap != 0);
    const uint32_t bits = p.cpu.read32(out);
    const uint32_t mono = p.gdi("SelectObject", {dc, bitmap});
    CHECK(mono != 0);

    const uint32_t header = p.memory(40);
    CHECK(p.wing("WinGGetDIBPointer", {bitmap, header}) == bits);
    CHECK(p.cpu.read32(header + 4) == 6);
    CHECK(int32_t(p.cpu.read32(header + 8)) == -4);
    CHECK(p.wing("WinGGetDIBPointer", {bitmap, 0}) == bits);
    p.cpu.write32(header, 7);
    CHECK(p.wing("WinGGetDIBPointer", {mono, header}) == 0);
    CHECK(p.cpu.read32(header) == 7);

    const uint32_t colors = p.memory(4 * 256);
    p.cpu.write32(colors, 0x00ff8040);
    CHECK(p.wing("WinGSetDIBColorTable", {dc, 2, 1, colors}) == 1);
    CHECK(p.wing("WinGGetDIBColorTable", {dc, 1, 2, colors}) == 2);
    CHECK(p.cpu.read32(colors) == 0x00102030);
    CHECK(p.cpu.read32(colors + 4) == 0x00ff8040);
    CHECK(p.wing("WinGGetDIBColorTable", {dc, 250, 100, colors}) == 6); // no more than there are

    p.cpu.write8(bits + 8 + 1, 1); // the second row's second
    p.cpu.write8(bits + 8 + 2, 2);
    uint32_t pixels = 0;
    const uint32_t screen = p.screen(8, 8, pixels);
    CHECK(p.wing("WinGBitBlt", {screen, 3, 2, 2, 1, dc, 1, 1}) != 0);
    CHECK(p.pixel(pixels + 4 * (2 * 8 + 3)) == 0x102030);
    CHECK(p.pixel(pixels + 4 * (2 * 8 + 4)) == 0xff8040);
    CHECK(p.wing("WinGStretchBlt", {screen, 0, 4, 4, 2, dc, 1, 1, 2, 1}) != 0);
    CHECK(p.pixel(pixels + 4 * (5 * 8 + 1)) == 0x102030);
    CHECK(p.pixel(pixels + 4 * (5 * 8 + 2)) == 0xff8040);

    p.gdi("SelectObject", {dc, mono});
    CHECK(p.gdi("DeleteObject", {bitmap}) != 0);
    CHECK(p.gdi("DeleteDC", {dc}) != 0);
}

void testHalftonePalette() {
    const auto entries = x86::WinG::halftonePalette();
    const std::set<uint32_t> colors(entries.begin(), entries.end());
    for (uint32_t i = 0; i < 216; ++i)
        CHECK(colors.count(i % 6 * 51 | i / 6 % 6 * 51 << 8 | i / 36 * 51 << 16) != 0);
    // Opposites, but for Windows' own twenty, which it chose.
    for (uint32_t i = 10; i < 128; ++i)
        CHECK((entries[i] ^ entries[255 - i]) == 0xffffff);

    Program p;
    p.process.screenBits = 8;
    const uint32_t palette = p.wing("WinGCreateHalftonePalette", {});
    CHECK(palette != 0);
    CHECK(p.gdi("GetPaletteEntries", {palette, 0, 0, 0}) == 256);
    const uint32_t out = p.memory(4 * 256);
    CHECK(p.gdi("GetPaletteEntries", {palette, 9, 300, out}) == 247);
    CHECK(p.cpu.read32(out) == entries[9]);
    // On the screen once realized, and as it's set only when it is again.
    const uint32_t dc = p.run("USER32.dll", "GetDC", {0});
    p.gdi("SelectPalette", {dc, palette, 0});
    CHECK(p.gdi("RealizePalette", {dc}) == 256);
    CHECK(p.gdi("GetSystemPaletteEntries", {dc, 100, 1, out}) == 1);
    CHECK(p.cpu.read32(out) == entries[100]);
    p.cpu.write32(out, 0x04010203); // PC_NOCOLLAPSE
    CHECK(p.gdi("SetPaletteEntries", {palette, 100, 1, out}) == 1);
    p.gdi("GetSystemPaletteEntries", {dc, 100, 1, out});
    CHECK(p.cpu.read32(out) == entries[100]);
    p.gdi("RealizePalette", {dc});
    p.gdi("GetSystemPaletteEntries", {dc, 100, 1, out});
    CHECK(p.cpu.read32(out) == 0x010203);
}

// Each dither's brush averages to its colour, in the palette's shades alone.
void testHalftoneBrush() {
    Program p;
    uint32_t pixels = 0;
    const uint32_t dc = p.screen(16, 16, pixels);
    constexpr uint32_t kColor = 0x00c86414; // blue 200, green 100, red 20
    for (uint32_t dither = 0; dither < 3; ++dither) {
        const uint32_t brush = p.wing("WinGCreateHalftoneBrush", {dc, kColor, dither});
        CHECK(brush != 0);
        const uint32_t before = p.gdi("SelectObject", {dc, brush});
        CHECK(p.gdi("PatBlt", {dc, 0, 0, 16, 16, 0xf00021}) != 0);
        int sums[3]{};
        for (uint32_t i = 0; i < 256; ++i)
            for (int channel = 0; channel < 3; ++channel) { // blue, green, red
                const int value = int(p.pixel(pixels + 4 * i) >> (8 * channel) & 0xff);
                CHECK(value % 51 == 0);
                sums[channel] += value;
            }
        CHECK(std::abs(sums[0] / 256 - 200) <= 2);
        CHECK(std::abs(sums[1] / 256 - 100) <= 2);
        CHECK(std::abs(sums[2] / 256 - 20) <= 2);
        p.gdi("SelectObject", {dc, before});
        CHECK(p.gdi("DeleteObject", {brush}) != 0);
    }
    CHECK(p.wing("WinGCreateHalftoneBrush", {dc, kColor, 3}) == 0);
}

// A bitmap as a brush lines up with the corner of what's drawn into.
void testPatternBrush() {
    Program p;
    uint32_t from = 0;
    const uint32_t info = p.memory(40);
    p.cpu.write32(info, 40);
    p.cpu.write32(info + 4, 2);
    p.cpu.write32(info + 8, uint32_t(-2));
    p.cpu.write16(info + 12, 1);
    p.cpu.write16(info + 14, 32);
    const uint32_t out = p.memory(4);
    const uint32_t bitmap = p.gdi("CreateDIBSection", {0, info, 0, out, 0, 0});
    from = p.cpu.read32(out);
    for (uint32_t i = 0; i < 4; ++i)
        p.cpu.write32(from + 4 * i, 0x111111 * (i + 1));
    const uint32_t brush = p.gdi("CreatePatternBrush", {bitmap});
    CHECK(brush != 0);
    const uint32_t logBrush = p.memory(12);
    CHECK(p.gdi("GetObjectA", {brush, 12, logBrush}) == 12);
    CHECK(p.cpu.read32(logBrush) == 3); // BS_PATTERN

    uint32_t pixels = 0;
    const uint32_t dc = p.screen(8, 8, pixels);
    const uint32_t rect = p.memory(16);
    p.cpu.write32(rect, 1);
    p.cpu.write32(rect + 4, 1);
    p.cpu.write32(rect + 8, 4);
    p.cpu.write32(rect + 12, 4);
    CHECK(p.run("USER32.dll", "FillRect", {dc, rect, brush}) != 0);
    CHECK(p.pixel(pixels) == 0);
    CHECK(p.pixel(pixels + 4 * (8 + 1)) == 0x444444);
    CHECK(p.pixel(pixels + 4 * (8 + 2)) == 0x333333);
    CHECK(p.pixel(pixels + 4 * (16 + 1)) == 0x222222);
    CHECK(p.gdi("CreatePatternBrush", {brush}) == 0);
}

const test::Suite kSuite("common.unit.wing",
                         {{"bitmap", [](const std::filesystem::path &) { testBitmap(); }},
                          {"halftone_palette", [](const std::filesystem::path &) { testHalftonePalette(); }},
                          {"halftone_brush", [](const std::filesystem::path &) { testHalftoneBrush(); }},
                          {"pattern_brush", [](const std::filesystem::path &) { testPatternBrush(); }}});

} // namespace
