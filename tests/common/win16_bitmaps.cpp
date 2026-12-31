// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows 3.1's bitmaps for 16-bit programs: contexts in memory that draw on
// them, copies between those and the screen, patterns, DIBs, and bitmaps from
// a program's resources.
//
//   reluva-tests common.unit.win16_bitmaps

#include "tests/support/test.h"
#include "tests/support/win16_drawing.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>

namespace {

using namespace reluva;
using test::Long;
using test::Win16Drawing;
using x86::FarPointer;

constexpr uint32_t kGray = 0xc0c0c0; // the desktop's
constexpr uint32_t kRed = 0x0000ff;
constexpr uint32_t kBlue = 0xff0000;
constexpr uint32_t kWhite = 0xffffff;
constexpr uint32_t kCopy = 0x00cc0020; // SRCCOPY
const Rect kWhole(0, 0, 320, 240);

struct Canvas : Win16Drawing {
    using Win16Drawing::Win16Drawing;

    uint16_t brush(uint32_t color) { return uint16_t(gdiCall("CreateSolidBrush", Long{color})); }
    void fill(uint16_t to, const Rect &r, uint32_t color) {
        const uint16_t b = brush(color);
        userCall("FillRect", to, Long{rect(r.left, r.top, r.right, r.bottom)}, b);
        gdiCall("DeleteObject", b);
    }
    /** A context in memory, on a bitmap as the screen or of two colours. */
    std::pair<uint16_t, uint16_t> inMemory(int width, int height, bool mono) {
        const auto memory = uint16_t(gdiCall("CreateCompatibleDC", dc));
        const auto bitmap = uint16_t(gdiCall("CreateCompatibleBitmap", mono ? memory : dc, width, height));
        CHECK(memory && bitmap && gdiCall("SelectObject", memory, bitmap));
        return {memory, bitmap};
    }
    void show(uint16_t from, int x, int y, int width, int height, uint32_t op = kCopy) {
        CHECK(gdiCall("BitBlt", dc, x, y, width, height, from, 0, 0, Long{op}));
    }
};

void testInMemory() {
    Canvas g;
    // One pixel of two colours until it has a bitmap; that's in one context
    // at a time, and isn't deleted while it is.
    const auto memory = uint16_t(g.gdiCall("CreateCompatibleDC", 0));
    const FarPointer box = g.room(8);
    CHECK(g.gdiCall("GetClipBox", memory, Long{box}) == 2 && x86::readRect16(g.cpu, box) == Rect(0, 0, 1, 1));
    const auto bitmap = uint16_t(g.gdiCall("CreateCompatibleBitmap", g.dc, 20, 10));
    const auto before = uint16_t(g.gdiCall("SelectObject", memory, bitmap));
    const auto other = uint16_t(g.gdiCall("CreateCompatibleDC", g.dc));
    CHECK(before && !g.gdiCall("SelectObject", other, bitmap) && !g.gdiCall("SelectObject", g.dc, bitmap));
    CHECK(!g.gdiCall("DeleteObject", bitmap));
    CHECK(g.gdiCall("GetClipBox", memory, Long{box}) == 2 && x86::readRect16(g.cpu, box) == Rect(0, 0, 20, 10));

    // What's drawn on it shows once it's copied.
    g.fill(memory, Rect(-5, -5, 100, 100), kBlue);
    g.fill(memory, Rect(2, 2, 4, 4), kRed);
    CHECK(g.count(kWhole, kGray) == 320 * 240);
    g.show(memory, 50, 60, 20, 10);
    CHECK(g.count(kWhole, kBlue) == 196 && g.count(Rect(52, 62, 54, 64), kRed) == 4 && g.pixel(50, 60) == kBlue);

    // SaveDC keeps which one it was.
    CHECK(g.gdiCall("SaveDC", memory) == 1 && g.gdiCall("SelectObject", memory, before) == bitmap);
    CHECK(g.gdiCall("RestoreDC", memory, -1) && g.gdiCall("SelectObject", memory, before) == bitmap);
    const FarPointer about = g.room(14);
    CHECK(g.gdiCall("GetObject", bitmap, 14, Long{about}) == 14);
    CHECK(g.cpu.read16(about + 2) == 20 && g.cpu.read16(about + 4) == 10 && g.cpu.read16(about + 6) == 20);
    CHECK(g.cpu.read8(about + 8) == 1 && g.cpu.read8(about + 9) == 8);
    CHECK(g.gdiCall("DeleteObject", bitmap) && !g.gdiCall("SelectObject", memory, bitmap));
    CHECK(g.gdiCall("DeleteDC", memory) && !g.gdiCall("DeleteDC", memory) && !g.gdiCall("DeleteDC", g.dc));
}

void testCopies() {
    Canvas g;
    // Over itself, as if from a copy.
    for (int i = 0; i < 4; ++i)
        g.fill(g.dc, Rect(10 + i, 10, 11 + i, 11), i % 2 ? kRed : kBlue);
    CHECK(g.gdiCall("BitBlt", g.dc, 11, 10, 4, 1, g.dc, 10, 10, Long{kCopy}));
    CHECK(g.pixel(10, 10) == kBlue && g.pixel(11, 10) == kBlue && g.pixel(12, 10) == kRed);
    CHECK(g.pixel(13, 10) == kBlue && g.pixel(14, 10) == kRed);

    // From two colours, 0 is the text's and 1 the background's.
    const auto [mask, bits] = g.inMemory(8, 2, true);
    const FarPointer about = g.room(14);
    CHECK(g.gdiCall("GetObject", bits, 14, Long{about}) && g.cpu.read16(about + 6) == 2 && g.cpu.read8(about + 9) == 1);
    g.fill(mask, Rect(0, 0, 8, 2), kWhite);
    g.fill(mask, Rect(0, 0, 4, 2), 0);
    g.gdiCall("SetTextColor", g.dc, Long{kRed});
    g.gdiCall("SetBkColor", g.dc, Long{kBlue});
    g.show(mask, 100, 100, 8, 2);
    CHECK(g.count(Rect(100, 100, 104, 102), kRed) == 8 && g.count(Rect(104, 100, 108, 102), kBlue) == 8);

    // To two colours, only the background's is 1: a mask made as programs do,
    // and used to cut the picture out of what's behind it.
    const auto [picture, colors] = g.inMemory(8, 2, false);
    g.fill(picture, Rect(0, 0, 8, 2), kWhite);
    g.fill(picture, Rect(2, 0, 5, 2), kRed);
    g.gdiCall("SetBkColor", picture, Long{kWhite});
    g.gdiCall("BitBlt", mask, 0, 0, 8, 2, picture, 0, 0, Long{kCopy});
    g.gdiCall("SetTextColor", g.dc, Long{0});
    g.gdiCall("SetBkColor", g.dc, Long{kWhite});
    g.show(mask, 100, 110, 8, 2);
    CHECK(g.count(Rect(102, 110, 105, 112), 0) == 6 && g.count(Rect(100, 110, 108, 112), kWhite) == 10);
    constexpr uint32_t kAnd = 0x008800c6;
    constexpr uint32_t kPaint = 0x00ee0086;
    g.fill(g.dc, Rect(100, 120, 108, 122), kBlue);
    g.show(mask, 100, 120, 8, 2, kAnd);
    CHECK(g.count(Rect(102, 120, 105, 122), 0) == 6 && g.count(Rect(100, 120, 108, 122), kBlue) == 10);
    g.gdiCall("SetTextColor", picture, Long{kWhite});
    g.gdiCall("SetBkColor", picture, Long{0});
    g.gdiCall("BitBlt", picture, 0, 0, 8, 2, mask, 0, 0, Long{kAnd}); // black where the mask is 1
    g.show(picture, 100, 120, 8, 2, kPaint);
    CHECK(g.count(Rect(102, 120, 105, 122), kRed) == 6 && g.count(Rect(100, 120, 108, 122), kBlue) == 10);

    // A plain copy is white past the source's edges, others draw nothing there;
    // and with no source needed, none is asked for.
    g.gdiCall("BitBlt", g.dc, 200, 200, 8, 2, picture, 6, 1, Long{kCopy});
    CHECK(g.pixel(200, 200) != kWhite && g.count(Rect(200, 200, 208, 202), kWhite) == 14);
    CHECK(g.pixel(208, 200) == kGray && g.pixel(200, 202) == kGray);
    g.gdiCall("BitBlt", g.dc, 200, 210, 8, 2, picture, 6, 1, Long{kPaint});
    CHECK(g.pixel(202, 210) == kGray && g.pixel(200, 211) == kGray);
    CHECK(g.gdiCall("BitBlt", g.dc, 0, 0, 5, 5, 0, 0, 0, Long{0x00000042})); // BLACKNESS
    CHECK(g.count(Rect(0, 0, 5, 5), 0) == 25 && !g.gdiCall("BitBlt", g.dc, 0, 0, 5, 5, 0, 0, 0, Long{kCopy}));
    CHECK(colors);
}

void testPatterns() {
    Canvas g;
    // Every other pixel, from rows of whole words with the highest bit first.
    const FarPointer rows = g.room(16);
    for (uint32_t i = 0; i < 8; ++i)
        g.cpu.write16(rows + i * 2, i % 2 ? 0x55 : 0xaa);
    const auto bitmap = uint16_t(g.gdiCall("CreateBitmap", 8, 8, 1, 1, Long{rows}));
    const auto brush = uint16_t(g.gdiCall("CreatePatternBrush", bitmap));
    CHECK(bitmap && brush && g.gdiCall("DeleteObject", bitmap)); // the brush has its own
    g.gdiCall("SetTextColor", g.dc, Long{kRed});
    g.gdiCall("SetBkColor", g.dc, Long{kBlue});
    g.userCall("FillRect", g.dc, Long{g.rect(3, 3, 19, 19)}, brush);
    CHECK(g.count(Rect(3, 3, 19, 19), kRed) == 128 && g.count(Rect(3, 3, 19, 19), kBlue) == 128);
    // It starts at the screen's corner, not the rectangle's.
    CHECK(g.pixel(4, 4) == kBlue && g.pixel(3, 4) == kRed && g.pixel(3, 3) == kBlue);
    CHECK(!g.gdiCall("CreatePatternBrush", uint16_t(g.gdiCall("CreateBitmap", 4, 4, 1, 1, Long{0}))));

    uint32_t result = 0;
    const Error e = g.tryCall(result, "GDI", "CreateBitmap", 8, 8, 4, 1, Long{0});
    CHECK(e && e.message.find("4 planes of 1 bits") != std::string::npos);
}

// 4 by 2, a byte each, the bottom row first: red and blue, and below white and black.
struct Picture {
    FarPointer header;
    FarPointer bits;
    explicit Picture(Canvas &g) : header(g.header(4, 2, 8, 4)), bits(g.words({0x0202, 0x0303, 0x0000, 0x0101})) {
        const uint32_t colors[] = {0xff0000, 0x0000ff, 0xffffff, 0}; // as a DIB has them, blue lowest
        for (uint32_t i = 0; i < 4; ++i)
            g.cpu.write32(header + 40 + i * 4, colors[i]);
    }
};

void testDibs() {
    Canvas g;
    const Picture p(g);
    const auto made =
        uint16_t(g.gdiCall("CreateDIBitmap", g.dc, Long{p.header}, Long{4}, Long{p.bits}, Long{p.header}, 0));
    const auto memory = uint16_t(g.gdiCall("CreateCompatibleDC", g.dc));
    CHECK(made && g.gdiCall("SelectObject", memory, made));
    g.show(memory, 10, 10, 4, 2);
    CHECK(g.count(Rect(10, 10, 12, 11), kRed) == 2 && g.count(Rect(12, 10, 14, 11), kBlue) == 2);
    CHECK(g.count(Rect(10, 11, 12, 12), kWhite) == 2 && g.count(Rect(12, 11, 14, 12), 0) == 2);

    // One row of it, the second from the bottom, into a bitmap of the program's.
    const auto [other, bitmap] = g.inMemory(4, 2, false);
    g.fill(other, Rect(0, 0, 4, 2), kGray);
    const FarPointer second = p.bits + 4;
    CHECK(g.gdiCall("SetDIBits", g.dc, bitmap, 1, 1, Long{second}, Long{p.header}, 0) == 1);
    g.show(other, 20, 10, 4, 2);
    CHECK(g.count(Rect(20, 10, 22, 11), kRed) == 2 && g.count(Rect(20, 11, 24, 12), kGray) == 4);

    // Twice as large; then only its right half, by its place from the bottom.
    const auto stretch = [&](const Rect &to, const Rect &from) {
        return g.gdiCall("StretchDIBits", g.dc, to.left, to.top, to.width(), to.height(), from.left, from.top,
                         from.width(), from.height(), Long{p.bits}, Long{p.header}, 0, Long{kCopy});
    };
    CHECK(stretch(Rect(40, 40, 48, 44), Rect(0, 0, 4, 2)) == 2);
    CHECK(g.count(Rect(40, 40, 44, 42), kRed) == 8 && g.count(Rect(44, 42, 48, 44), 0) == 8);
    stretch(Rect(60, 40, 62, 41), Rect(2, 1, 4, 2));
    CHECK(g.count(Rect(60, 40, 62, 41), kBlue) == 2 && g.count(Rect(60, 40, 64, 44), kGray) == 14);

    // Turned over, from the row above its top one down, as SimFarm asks.
    stretch(Rect(80, 40, 84, 42), Rect(0, 3, 4, 1));
    CHECK(g.count(Rect(80, 40, 82, 41), kWhite) == 2 && g.count(Rect(82, 40, 84, 41), 0) == 2);
    CHECK(g.count(Rect(80, 41, 82, 42), kRed) == 2 && g.count(Rect(82, 41, 84, 42), kBlue) == 2);
    CHECK(g.count(Rect(78, 38, 86, 44), kGray) == 48 - 8);
}

// Resources: a DIB without its file header.
test::Bytes resourceOf(uint32_t first, uint32_t second) {
    test::Bytes b(40);
    b[0] = 40;
    b[4] = 8;
    b[8] = 1;
    b[12] = 1;
    b[14] = 1;
    for (const uint32_t color : {first, second})
        for (int shift = 0; shift < 32; shift += 8)
            b.push_back(uint8_t(color >> shift));
    b.insert(b.end(), {0x0f, 0, 0, 0});
    return b;
}

void testResources() {
    constexpr uint16_t kBitmap = 2;
    Canvas g({{kBitmap, 7, resourceOf(0, 0xffffff)}, {kBitmap, 8, resourceOf(0xff0000, 0xffffff)}});
    const auto memory = uint16_t(g.gdiCall("CreateCompatibleDC", g.dc));
    g.gdiCall("SetTextColor", g.dc, Long{kBlue});
    const auto show = [&](int id) {
        const uint16_t bitmap = g.userCall("LoadBitmap", int(g.instance()), Long{uint32_t(id)});
        CHECK(bitmap && g.gdiCall("SelectObject", memory, bitmap));
        g.show(memory, 0, 0, 8, 1);
    };
    // Black and white take the context's colours; any others are their own.
    show(7);
    CHECK(g.count(Rect(0, 0, 4, 1), kBlue) == 4 && g.count(Rect(4, 0, 8, 1), kWhite) == 4);
    show(8);
    CHECK(g.count(Rect(0, 0, 4, 1), kRed) == 4 && g.count(Rect(4, 0, 8, 1), kWhite) == 4);
    CHECK(!g.userCall("LoadBitmap", int(g.instance()), Long{9}));
    uint32_t result = 0;
    CHECK(g.tryCall(result, "USER", "LoadBitmap", 0, Long{32754})); // Windows' own
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.win16_bitmaps",
                                        {
                                            {"in memory", [](const std::filesystem::path &) { testInMemory(); }},
                                            {"copies", [](const std::filesystem::path &) { testCopies(); }},
                                            {"patterns", [](const std::filesystem::path &) { testPatterns(); }},
                                            {"DIBs", [](const std::filesystem::path &) { testDibs(); }},
                                            {"resources", [](const std::filesystem::path &) { testResources(); }},
                                        });
