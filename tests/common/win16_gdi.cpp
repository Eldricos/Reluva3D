// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows 3.1's GDI for 16-bit programs, on the desktop's context: what each
// function draws, and what it gives back.
//
//   reluva-tests common.unit.win16_gdi

#include "common/text.h"
#include "tests/support/test.h"
#include "tests/support/win16_desktop.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using test::Long;
using test::Win16Desktop;
using x86::FarPointer;

constexpr uint32_t kGray = 0xc0c0c0; // the desktop's
constexpr uint32_t kRed = 0x0000ff;
constexpr uint32_t kBlue = 0xff0000;

struct Gdi : Win16Desktop {
    uint16_t dc = userCall("GetDC", int(call("USER", "GetDesktopWindow")));

    template<typename... A>
    uint32_t gdiCall(const char *name, const A &...arguments) {
        return call("GDI", name, arguments...);
    }
    FarPointer rect(int left, int top, int right, int bottom) {
        const FarPointer r = room(8);
        x86::writeRect16(cpu, r, Rect(left, top, right, bottom));
        return r;
    }
};

void testObjects() {
    Gdi g;
    const auto brush = uint16_t(g.gdiCall("CreateSolidBrush", Long{kRed}));
    CHECK(brush && g.userCall("FillRect", g.dc, Long{g.rect(10, 10, 20, 20)}, brush));
    CHECK(g.pixel(10, 10) == kRed && g.pixel(19, 19) == kRed && g.pixel(20, 19) == kGray && g.pixel(9, 10) == kGray);

    // An object can't be deleted while it's selected.
    const auto before = uint16_t(g.gdiCall("SelectObject", g.dc, brush));
    CHECK(before == g.gdiCall("GetStockObject", 0) && !g.gdiCall("DeleteObject", brush));
    CHECK(g.gdiCall("SelectObject", g.dc, before) == brush && g.gdiCall("DeleteObject", brush));
    CHECK(!g.gdiCall("SelectObject", g.dc, brush));
    CHECK(!g.gdiCall("GetStockObject", 9) && !g.gdiCall("GetStockObject", 17));

    // Each of Windows' colours has its opposite at the other end of the
    // palette: red's is dark cyan. Twice gives back what was there.
    const FarPointer all = g.rect(0, 0, 320, 240);
    g.userCall("InvertRect", g.dc, Long{all});
    CHECK(g.pixel(10, 10) == 0x808000);
    g.userCall("InvertRect", g.dc, Long{all});
    CHECK(g.pixel(10, 10) == kRed);
}

void testLines() {
    Gdi g;
    const auto pen = uint16_t(g.gdiCall("CreatePen", 0, 1, Long{kBlue}));
    g.gdiCall("SelectObject", g.dc, pen);
    CHECK(g.gdiCall("MoveTo", g.dc, 5, 6) == 0);
    g.gdiCall("LineTo", g.dc, 15, 6);
    // The last point isn't drawn, but it's where the next line starts.
    CHECK(g.pixel(5, 6) == kBlue && g.pixel(14, 6) == kBlue && g.pixel(15, 6) == kGray);
    CHECK(g.gdiCall("MoveTo", g.dc, 0, 0) == x86::wordPair(15, 6));

    const FarPointer points = g.room(12);
    const Point corners[] = {{50, 50}, {70, 50}, {50, 70}};
    for (uint32_t i = 0; i < 3; ++i)
        x86::writePoint16(g.cpu, points + i * 4, corners[i]);
    const auto brush = uint16_t(g.gdiCall("CreateSolidBrush", Long{kRed}));
    g.gdiCall("SelectObject", g.dc, brush);
    CHECK(g.gdiCall("Polygon", g.dc, Long{points}, 3));
    CHECK(g.pixel(50, 50) == kBlue && g.pixel(54, 54) == kRed && g.pixel(68, 68) == kGray);
    CHECK(!g.gdiCall("Polygon", g.dc, Long{points}, 1));
}

void testClipping() {
    Gdi g;
    CHECK(g.gdiCall("SaveDC", g.dc) == 1);
    CHECK(g.gdiCall("IntersectClipRect", g.dc, 10, 10, 20, 20) == 2); // a rectangle
    const auto black = uint16_t(g.gdiCall("GetStockObject", 4));
    g.userCall("FillRect", g.dc, Long{g.rect(0, 0, 40, 40)}, black);
    CHECK(g.pixel(10, 10) == 0 && g.pixel(9, 10) == kGray && g.pixel(20, 10) == kGray);
    CHECK(g.gdiCall("RestoreDC", g.dc, -1) && !g.gdiCall("RestoreDC", g.dc, -1));
    g.userCall("FillRect", g.dc, Long{g.rect(0, 0, 5, 5)}, black);
    CHECK(g.pixel(4, 4) == 0);

    // A region is copied, so it can go; and none takes the clipping away.
    const auto region = uint16_t(g.gdiCall("CreateRectRgn", 100, 100, 110, 110));
    CHECK(g.gdiCall("RectInRegion", region, Long{g.rect(109, 109, 200, 200)}));
    CHECK(!g.gdiCall("RectInRegion", region, Long{g.rect(110, 100, 200, 200)}));
    CHECK(g.gdiCall("SelectClipRgn", g.dc, region) == 2 && g.gdiCall("DeleteObject", region));
    g.userCall("FillRect", g.dc, Long{g.rect(90, 90, 120, 120)}, black);
    CHECK(g.pixel(100, 100) == 0 && g.pixel(99, 100) == kGray);
    CHECK(g.gdiCall("SelectClipRgn", g.dc, 0) == 2);
    g.userCall("FillRect", g.dc, Long{g.rect(90, 90, 120, 120)}, black);
    CHECK(g.pixel(99, 100) == 0);
}

void testText() {
    Gdi g;
    const uint32_t extent = g.gdiCall("GetTextExtent", g.dc, "Hello", 5);
    const int width = int(extent & 0xffff);
    const FarPointer metrics = g.room(31);
    CHECK(g.gdiCall("GetTextMetrics", g.dc, Long{metrics}));
    const int height = g.cpu.read16(metrics);
    CHECK(width > 20 && int(extent >> 16) == height && height == 16);
    CHECK(g.cpu.read16(metrics + 2) == 13 && g.cpu.read16(metrics + 14) == 400);

    CHECK(g.gdiCall("SetTextColor", g.dc, Long{kRed}) == 0);
    CHECK(g.gdiCall("SetBkColor", g.dc, Long{kBlue}) == 0xffffff);
    const auto count = [&](const Rect &r, uint32_t color) {
        int n = 0;
        for (int y = r.top; y < r.bottom; ++y)
            for (int x = r.left; x < r.right; ++x)
                n += g.pixel(x, y) == color;
        return n;
    };
    const Rect whole(0, 0, 320, 240);
    g.gdiCall("TextOut", g.dc, 100, 50, "Hello", 5);
    const int ink = count(whole, kRed);
    CHECK(ink > 20 && ink + count(whole, kBlue) == width * height);
    CHECK(ink == count(Rect(100, 50, 100 + width, 50 + height), kRed));

    // With nothing behind it, right-aligned on its baseline.
    CHECK(g.gdiCall("SetBkMode", g.dc, 1) == 2 && g.gdiCall("SetTextAlign", g.dc, 2 | 24) == 0);
    g.gdiCall("TextOut", g.dc, 300, 200, "Hello", 5);
    CHECK(count(Rect(300 - width, 200 - 13, 300, 200 + 3), kRed) == ink && count(whole, kRed) == 2 * ink);
    CHECK(count(Rect(300 - width, 200 - 13, 300, 200 + 3), kBlue) == 0);

    // Bold is wider; a fixed font's characters are all as wide.
    const auto font = [&](int size, int weight, int pitch) {
        const auto f = uint16_t(g.gdiCall("CreateFont", size, 0, 0, 0, weight, 0, 0, 0, 0, 0, 0, 0, pitch, "Nothing"));
        g.gdiCall("SelectObject", g.dc, f);
    };
    font(32, 400, 0);
    CHECK((g.gdiCall("GetTextExtent", g.dc, "Hello", 5) >> 16) == 32);
    font(16, 400, 1);
    CHECK((g.gdiCall("GetTextExtent", g.dc, "iii", 3) & 0xffff) ==
          (g.gdiCall("GetTextExtent", g.dc, "WWW", 3) & 0xffff));
}

// A byte past ASCII is the code page's letter: 0xc6 is Windows-1252's Æ and Windows-1251's Ж.
void testTextCodePage() {
    const auto drawn = [](std::optional<text::CodePage> codePage, const std::string &s) {
        Gdi g;
        if (codePage)
            g.gdi.codePage = *codePage;
        g.gdiCall("SetTextColor", g.dc, Long{kRed});
        g.gdiCall("TextOut", g.dc, 10, 10, s.c_str(), int(s.size()));
        std::vector<bool> ink;
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 60; ++x)
                ink.push_back(g.pixel(x, y) == kRed);
        return ink;
    };
    const auto western = drawn(std::nullopt, "A\xc6");
    const auto cyrillic = drawn(text::CodePage::kWindows1251, "A\xc6");
    CHECK(std::ranges::count(cyrillic, true) > 0 && western != cyrillic);
    CHECK(drawn(std::nullopt, "A") == drawn(text::CodePage::kWindows1251, "A"));
    CHECK(western == drawn(text::CodePage::kWindows1252, "A\xc6"));
}

// A DIB's header for SetDIBitsToDevice, with room for its colours.
FarPointer header(Gdi &g, int width, int height, int bits, int colors) {
    const FarPointer h = g.room(uint16_t(40 + colors * 4));
    g.cpu.write32(h, 40);
    g.cpu.write32(h + 4, uint32_t(width));
    g.cpu.write32(h + 8, uint32_t(height));
    g.cpu.write16(h + 12, 1);
    g.cpu.write16(h + 14, uint16_t(bits));
    g.cpu.write32(h + 32, uint32_t(colors));
    return h;
}

void testPictures() {
    Gdi g;
    // 3 by 2, 4 bits: the bottom row first, each made up to 4 bytes.
    const FarPointer h = header(g, 3, 2, 4, 3);
    g.cpu.write32(h + 40, 0x000000);
    g.cpu.write32(h + 44, 0xff0000); // red, as a DIB has it
    g.cpu.write32(h + 48, 0x0000ff);
    const FarPointer bits = g.room(8);
    g.cpu.write16(bits, 0x2010);     // 1 0 2
    g.cpu.write16(bits + 4, 0x1022); // 2 2 1
    CHECK(g.gdiCall("SetDIBitsToDevice", g.dc, 40, 30, 3, 2, 0, 0, 0, 2, Long{bits}, Long{h}, 0) == 2);
    CHECK(g.pixel(40, 31) == kRed && g.pixel(41, 31) == 0 && g.pixel(42, 31) == kBlue);
    CHECK(g.pixel(40, 30) == kBlue && g.pixel(41, 30) == kBlue && g.pixel(42, 30) == kRed);
    CHECK(g.pixel(43, 30) == kGray && g.pixel(40, 32) == kGray);

    // Its top row alone, and one column in.
    g.gdiCall("SetDIBitsToDevice", g.dc, 80, 80, 2, 1, 1, 1, 0, 2, Long{bits}, Long{h}, 0);
    CHECK(g.pixel(80, 80) == kBlue && g.pixel(81, 80) == kRed && g.pixel(82, 80) == kGray);
    CHECK(g.pixel(80, 81) == kGray && g.pixel(80, 79) == kGray);

    // One bit a pixel, the highest first.
    const FarPointer mono = header(g, 9, 1, 1, 2);
    g.cpu.write32(mono + 44, 0xffffff);
    const FarPointer row = g.room(4);
    g.cpu.write16(row, 0x8081);
    g.gdiCall("SetDIBitsToDevice", g.dc, 0, 0, 9, 1, 0, 0, 0, 1, Long{row}, Long{mono}, 0);
    CHECK(g.pixel(0, 0) == 0xffffff && g.pixel(1, 0) == 0 && g.pixel(7, 0) == 0xffffff && g.pixel(8, 0) == 0xffffff);

    uint32_t result = 0;
    const Error e = g.tryCall(result, "GDI", "SetDIBitsToDevice", g.dc, 0, 0, 3, 2, 0, 0, 0, 2, Long{bits},
                              Long{header(g, 3, 2, 24, 0)}, 0);
    CHECK(e && e.message.find("24 bits") != std::string::npos);
}

void testPalettes() {
    Gdi g;
    constexpr uint32_t kOrange = 0x1060e0;
    const FarPointer log = g.room(12);
    g.cpu.write16(log, 0x300);
    g.cpu.write16(log + 2, 2);
    g.cpu.write32(log + 4, kOrange);
    g.cpu.write32(log + 8, kRed);
    const auto palette = uint16_t(g.gdiCall("CreatePalette", Long{log}));
    CHECK(palette && g.userCall("SelectPalette", g.dc, palette, 0));
    CHECK(g.userCall("RealizePalette", g.dc) > 0);

    // By its place in the palette, by the nearest there, and as Windows' own nearest.
    const auto fill = [&](uint32_t color) {
        const auto brush = uint16_t(g.gdiCall("CreateSolidBrush", Long{color}));
        g.userCall("FillRect", g.dc, Long{g.rect(0, 0, 4, 4)}, brush);
        g.gdiCall("DeleteObject", brush);
        return g.pixel(0, 0);
    };
    CHECK(fill(0x01000000) == kOrange && fill(0x01000001) == kRed && fill(0x02000000 | kOrange) == kOrange);
    CHECK(fill(kOrange) != kOrange);

    // A DIB may name the palette's entries.
    const FarPointer h = header(g, 1, 1, 8, 2);
    g.cpu.write16(h + 40, 1);
    g.cpu.write16(h + 42, 0);
    const FarPointer bits = g.room(4);
    g.cpu.write16(bits, 1);
    g.gdiCall("SetDIBitsToDevice", g.dc, 9, 9, 1, 1, 0, 0, 0, 1, Long{bits}, Long{h}, 1);
    CHECK(g.pixel(9, 9) == kOrange);
    CHECK(g.gdiCall("GetDeviceCaps", g.dc, 104) == 256 && g.gdiCall("GetDeviceCaps", g.dc, 8) == 320);
    CHECK(!g.gdiCall("CreatePalette", Long{g.room(8)}));

    uint32_t result = 0;
    CHECK(g.tryCall(result, "GDI", "SetMapMode", g.dc, 8));
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.win16_gdi", {
                                        {"objects", [](const std::filesystem::path &) { testObjects(); }},
                                        {"lines", [](const std::filesystem::path &) { testLines(); }},
                                        {"clipping", [](const std::filesystem::path &) { testClipping(); }},
                                        {"text", [](const std::filesystem::path &) { testText(); }},
                                        {"text code page", [](const std::filesystem::path &) { testTextCodePage(); }},
                                        {"pictures", [](const std::filesystem::path &) { testPictures(); }},
                                        {"palettes", [](const std::filesystem::path &) { testPalettes(); }},
                                    });
