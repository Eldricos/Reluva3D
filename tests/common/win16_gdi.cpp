// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows 3.1's GDI for 16-bit programs, on the desktop's context: what each
// function draws, and what it gives back.
//
//   reluva-tests common.unit.win16_gdi

#include "tests/support/test.h"
#include "tests/support/win16_drawing.h"

#include <cstdint>
#include <filesystem>
#include <string>

namespace {

using namespace reluva;
using test::Long;
using x86::FarPointer;
using x86::wordPair;

constexpr uint32_t kGray = 0xc0c0c0; // the desktop's
constexpr uint32_t kRed = 0x0000ff;
constexpr uint32_t kBlue = 0xff0000;

using Gdi = test::Win16Drawing;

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

    // GetObject gives as much as there's room for, or how much there is.
    const FarPointer about = g.room(50);
    const auto pen = uint16_t(g.gdiCall("CreatePen", 2, 3, Long{0x123456}));
    CHECK(g.gdiCall("GetObject", pen, 0, Long{0}) == 10 && g.gdiCall("GetObject", pen, 4, Long{about}) == 4);
    CHECK(g.cpu.read16(about) == 2 && g.cpu.read16(about + 2) == 3 && g.cpu.read32(about + 6) == 0);
    const FarPointer face = g.words({-13, 0, 0, 0, 700, 0x100, 0, 0, 0, 'B' | 'o' << 8, 'x'});
    const auto font = uint16_t(g.gdiCall("CreateFontIndirect", Long{face}));
    CHECK(font && g.gdiCall("GetObject", font, 50, Long{about}) == 50);
    CHECK(g.cpu.read16(about) == uint16_t(-13) && g.cpu.read16(about + 10) == 0x100 &&
          g.cpu.string(about + 18) == "Box");
    CHECK(g.gdiCall("SelectObject", g.dc, font) == g.gdiCall("GetStockObject", 13));
    CHECK(g.gdiCall("GetTextFace", g.dc, 50, Long{about}) == 3 && g.cpu.string(about) == "Box");
    CHECK(!g.gdiCall("GetObject", 0x7777, 50, Long{about}));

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
    CHECK(g.gdiCall("MoveTo", g.dc, 0, 0) == wordPair(15, 6));

    const FarPointer points = g.room(12);
    const Point corners[] = {{50, 50}, {70, 50}, {50, 70}};
    for (uint32_t i = 0; i < 3; ++i)
        x86::writePoint16(g.cpu, points + i * 4, corners[i]);
    const auto brush = uint16_t(g.gdiCall("CreateSolidBrush", Long{kRed}));
    g.gdiCall("SelectObject", g.dc, brush);
    CHECK(g.gdiCall("Polygon", g.dc, Long{points}, 3));
    CHECK(g.pixel(50, 50) == kBlue && g.pixel(54, 54) == kRed && g.pixel(68, 68) == kGray);
    CHECK(!g.gdiCall("Polygon", g.dc, Long{points}, 1));

    // A rectangle's right and bottom edges are inside the corner given.
    CHECK(g.gdiCall("Rectangle", g.dc, 100, 100, 110, 108));
    CHECK(g.pixel(100, 100) == kBlue && g.pixel(109, 107) == kBlue && g.pixel(101, 101) == kRed);
    CHECK(g.pixel(108, 106) == kRed && g.pixel(110, 100) == kGray && g.pixel(100, 108) == kGray);
    CHECK(g.gdiCall("GetCurrentPosition", g.dc) == 0);
}

// Raster operations: a pen's or brush's bits with those that are there.
void testOperations() {
    Gdi g;
    constexpr uint32_t kInvert = 0x00550009;  // DSTINVERT
    constexpr uint32_t kPattern = 0x00f00021; // PATCOPY
    const auto brush = uint16_t(g.gdiCall("CreateSolidBrush", Long{kRed}));
    g.gdiCall("SelectObject", g.dc, brush);
    CHECK(g.gdiCall("PatBlt", g.dc, 30, 30, -10, -5, Long{kPattern}));
    CHECK(g.count(Rect(0, 0, 320, 240), kRed) == 50 && g.pixel(20, 25) == kRed && g.pixel(29, 29) == kRed);
    g.gdiCall("PatBlt", g.dc, 20, 25, 1, 1, Long{kInvert});
    CHECK(g.pixel(20, 25) == 0x808000);
    g.gdiCall("SelectObject", g.dc, int(g.gdiCall("GetStockObject", 5)));
    g.gdiCall("PatBlt", g.dc, 0, 0, 320, 240, Long{kPattern}); // with no brush, nothing
    CHECK(g.count(Rect(0, 0, 320, 240), kRed) == 49);

    // R2_NOT turns what's there over, and once more back.
    CHECK(g.gdiCall("SetROP2", g.dc, 6) == 13 && g.gdiCall("GetROP2", g.dc) == 6);
    CHECK(!g.gdiCall("SetROP2", g.dc, 17));
    for (const uint32_t expected : {0x808000u, kRed}) {
        g.gdiCall("MoveTo", g.dc, 21, 27);
        g.gdiCall("LineTo", g.dc, 29, 27);
        CHECK(g.pixel(21, 27) == expected && g.pixel(28, 27) == expected && g.pixel(29, 27) == kRed);
    }

    const auto mulDiv = [&g](int a, int b, int c) { return x86::signedWord(uint16_t(g.gdiCall("MulDiv", a, b, c))); };
    CHECK(mulDiv(7, 3, 2) == 11 && mulDiv(-7, 3, 2) == -11 && mulDiv(300, 300, 300) == 300);
    CHECK(mulDiv(1, 1, 0) == -0x8000 && mulDiv(30000, 30000, 2) == -0x8000);
}

// The program's points, moved to the display's by the two origins.
void testOrigins() {
    Gdi g;
    CHECK(g.gdiCall("SetWindowOrg", g.dc, 100, 50) == 0 && g.gdiCall("SetViewportOrg", g.dc, 10, 20) == 0);
    CHECK(g.gdiCall("OffsetViewportOrg", g.dc, 5, -5) == wordPair(10, 20));
    CHECK(g.gdiCall("GetViewportOrg", g.dc) == wordPair(15, 15) &&
          g.gdiCall("GetWindowOrg", g.dc) == wordPair(100, 50));
    const auto black = uint16_t(g.gdiCall("GetStockObject", 4));
    g.userCall("FillRect", g.dc, Long{g.rect(100, 50, 103, 53)}, black);
    CHECK(g.count(Rect(0, 0, 320, 240), 0) == 9 && g.pixel(15, 15) == 0);

    const FarPointer points = g.words({100, 50, 0, 0});
    CHECK(g.gdiCall("LPtoDP", g.dc, Long{points}, 2));
    CHECK(x86::readPoint16(g.cpu, points) == Point(15, 15) && x86::readPoint16(g.cpu, points + 4) == Point(-85, -35));
    CHECK(g.gdiCall("DPtoLP", g.dc, Long{points}, 2));
    CHECK(x86::readPoint16(g.cpu, points) == Point(100, 50) && x86::readPoint16(g.cpu, points + 4) == Point());

    // What may be drawn on is in the program's points too.
    g.gdiCall("IntersectClipRect", g.dc, 100, 50, 120, 60);
    const FarPointer box = g.room(8);
    CHECK(g.gdiCall("GetClipBox", g.dc, Long{box}) == 2 && x86::readRect16(g.cpu, box) == Rect(100, 50, 120, 60));
    CHECK(g.gdiCall("PtVisible", g.dc, 119, 59) && !g.gdiCall("PtVisible", g.dc, 120, 59));
    CHECK(g.gdiCall("RectVisible", g.dc, Long{g.rect(0, 0, 101, 51)}));
    CHECK(!g.gdiCall("RectVisible", g.dc, Long{g.rect(0, 0, 100, 51)}));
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
    CHECK(g.cpu.read16(metrics + 2) == 13 && g.cpu.read16(metrics + 14) == 700);

    CHECK(g.gdiCall("SetTextColor", g.dc, Long{kRed}) == 0);
    CHECK(g.gdiCall("SetBkColor", g.dc, Long{kBlue}) == 0xffffff);
    const Rect whole(0, 0, 320, 240);
    g.gdiCall("TextOut", g.dc, 100, 50, "Hello", 5);
    const int ink = g.count(whole, kRed);
    CHECK(ink > 20 && ink + g.count(whole, kBlue) == width * height);
    CHECK(ink == g.count(Rect(100, 50, 100 + width, 50 + height), kRed));

    // With nothing behind it, right-aligned on its baseline.
    CHECK(g.gdiCall("SetBkMode", g.dc, 1) == 2 && g.gdiCall("SetTextAlign", g.dc, 2 | 24) == 0);
    g.gdiCall("TextOut", g.dc, 300, 200, "Hello", 5);
    CHECK(g.count(Rect(300 - width, 200 - 13, 300, 200 + 3), kRed) == ink && g.count(whole, kRed) == 2 * ink);
    CHECK(g.count(Rect(300 - width, 200 - 13, 300, 200 + 3), kBlue) == 0);

    // Bold is wider; a fixed font's characters are all as wide.
    const auto font = [&](int size, int weight, int pitch) {
        const auto f = uint16_t(g.gdiCall("CreateFont", size, 0, 0, 0, weight, 0, 0, 0, 0, 0, 0, 0, pitch, "Nothing"));
        g.gdiCall("SelectObject", g.dc, f);
    };
    const auto across = [&](const char *s) {
        return int(g.gdiCall("GetTextExtent", g.dc, s, int(std::string(s).size())) & 0xffff);
    };
    font(16, 400, 0);
    const int thin = across("Hello");
    const int thinW = across("W");
    font(16, 700, 0);
    CHECK(across("Hello") == thin + 5 && across("W") > thinW + 1); // which would fill in
    font(32, 400, 0);
    CHECK((g.gdiCall("GetTextExtent", g.dc, "Hello", 5) >> 16) == 32);
    font(16, 400, 1);
    CHECK((g.gdiCall("GetTextExtent", g.dc, "iii", 3) & 0xffff) ==
          (g.gdiCall("GetTextExtent", g.dc, "WWW", 3) & 0xffff));
    const FarPointer widths = g.room(8);
    CHECK(g.gdiCall("GetCharWidth", g.dc, 'i', 'k', Long{widths}) && !g.gdiCall("GetCharWidth", g.dc, 0, 256, Long{0}));
    CHECK(g.cpu.read16(widths) * 3 == (g.gdiCall("GetTextExtent", g.dc, "iii", 3) & 0xffff));
    CHECK(g.cpu.read16(widths) == g.cpu.read16(widths + 4) && !g.cpu.read16(widths + 6));
}

void testTextBoxes() {
    Gdi g;
    const Rect whole(0, 0, 320, 240);
    g.gdiCall("SetTextColor", g.dc, Long{kRed});
    g.gdiCall("SetBkColor", g.dc, Long{kBlue});
    g.gdiCall("SetBkMode", g.dc, 1);
    // ETO_OPAQUE fills the rectangle even with nothing behind the text, and
    // ETO_CLIPPED keeps the text in it.
    g.gdiCall("ExtTextOut", g.dc, 10, 10, 2, Long{g.rect(10, 10, 14, 26)}, "HH", 2, Long{0});
    const int all = g.count(whole, kRed);
    CHECK(g.count(Rect(10, 10, 14, 26), kRed) + g.count(whole, kBlue) == 4 * 16 && all > 0);
    g.gdiCall("ExtTextOut", g.dc, 110, 10, 4, Long{g.rect(110, 10, 114, 26)}, "HH", 2, Long{0});
    CHECK(g.count(Rect(110, 10, 114, 26), kRed) == g.count(Rect(10, 10, 14, 26), kRed));
    CHECK(g.count(Rect(114, 0, 320, 240), kRed) == 0);
    // Each character may be given its own width.
    g.gdiCall("ExtTextOut", g.dc, 10, 100, 0, Long{0}, "HH", 2, Long{g.words({50, 50})});
    CHECK(g.count(Rect(10, 100, 60, 116), kRed) == all / 2 && g.count(Rect(60, 100, 110, 116), kRed) == all / 2);

    // DrawText: in lines, by words, measured, and one line in the middle.
    const auto draw = [&g](const char *s, const Rect &r, int flags, Rect *measured = nullptr) {
        const FarPointer at = g.rect(r.left, r.top, r.right, r.bottom);
        const int height = g.userCall("DrawText", g.dc, s, -1, Long{at}, flags);
        if (measured)
            *measured = x86::readRect16(g.cpu, at);
        return height;
    };
    const auto wide = [&g](const char *s) {
        return int(g.gdiCall("GetTextExtent", g.dc, s, int(std::string(s).size())) & 0xffff);
    };
    Rect r;
    CHECK(draw("Two\r\nlines", Rect(5, 5, 6, 6), 0x400, &r) == 32 && r == Rect(5, 5, 5 + wide("lines"), 37));
    CHECK(draw("Some words", Rect(0, 0, wide("words") + 1, 0), 0x410, &r) == 32 && r.width() == wide("words"));
    CHECK(draw("&Open", Rect(0, 0, 0, 0), 0x420, &r) == 16 && r.width() == wide("Open"));
    CHECK(draw("&Open", Rect(0, 0, 0, 0), 0xc20, &r) == 16 && r.width() == wide("&Open"));
    CHECK(draw("H", Rect(200, 100, 300, 200), 0x25) == 16);
    const int left = 200 + (100 - wide("H")) / 2;
    CHECK(g.count(Rect(left, 142, left + wide("H"), 158), kRed) == all / 2 && g.count(whole, kRed) > 0);
    draw("HHHHHHHH", Rect(200, 200, 204, 230), 0x20);
    CHECK(g.count(Rect(200, 200, 204, 230), kRed) > 0 && g.count(Rect(204, 200, 320, 240), kRed) == 0);
    uint32_t result = 0;
    CHECK(g.tryCall(result, "USER", "DrawText", g.dc, "Tab", -1, Long{g.rect(0, 0, 9, 9)}, 0x40));
}

void testPictures() {
    Gdi g;
    // 3 by 2, 4 bits: the bottom row first, each made up to 4 bytes.
    const FarPointer h = g.header(3, 2, 4, 3);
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
    const FarPointer mono = g.header(9, 1, 1, 2);
    g.cpu.write32(mono + 44, 0xffffff);
    const FarPointer row = g.room(4);
    g.cpu.write16(row, 0x8081);
    g.gdiCall("SetDIBitsToDevice", g.dc, 0, 0, 9, 1, 0, 0, 0, 1, Long{row}, Long{mono}, 0);
    CHECK(g.pixel(0, 0) == 0xffffff && g.pixel(1, 0) == 0 && g.pixel(7, 0) == 0xffffff && g.pixel(8, 0) == 0xffffff);

    uint32_t result = 0;
    const Error e = g.tryCall(result, "GDI", "SetDIBitsToDevice", g.dc, 0, 0, 3, 2, 0, 0, 0, 2, Long{bits},
                              Long{g.header(3, 2, 24, 0)}, 0);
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
    const FarPointer h = g.header(1, 1, 8, 2);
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

static const reluva::test::Suite kSuite("common.unit.win16_gdi",
                                        {
                                            {"objects", [](const std::filesystem::path &) { testObjects(); }},
                                            {"lines", [](const std::filesystem::path &) { testLines(); }},
                                            {"operations", [](const std::filesystem::path &) { testOperations(); }},
                                            {"origins", [](const std::filesystem::path &) { testOrigins(); }},
                                            {"clipping", [](const std::filesystem::path &) { testClipping(); }},
                                            {"text", [](const std::filesystem::path &) { testText(); }},
                                            {"text in boxes", [](const std::filesystem::path &) { testTextBoxes(); }},
                                            {"pictures", [](const std::filesystem::path &) { testPictures(); }},
                                            {"palettes", [](const std::filesystem::path &) { testPalettes(); }},
                                        });
