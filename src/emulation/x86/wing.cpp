// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/wing.h"

#include "emulation/x86/win32.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kSrcCopy = 0xcc0020;
constexpr int kShades = 6; // of each of red, green and blue in the halftone palette
constexpr int kShadeStep = 255 / (kShades - 1);

// WING_DITHER_TYPE's.
enum Dither : uint32_t { kDispersed4, kDispersed8, kClustered4 };

// How much of its neighbourhood a brush's pixel stands for, 0 to 1: the more
// of the pixels, the brighter the shade.
double threshold(uint32_t dither, int x, int y) {
    // Dots grown from the middle.
    static const int kClustered[4][4] = {{12, 5, 6, 13}, {4, 0, 1, 7}, {11, 3, 2, 8}, {15, 10, 9, 14}};
    if (dither == kClustered4)
        return (kClustered[y % 4][x % 4] + 0.5) / 16;
    // Bayer's order: each halving of the square puts the four quarters'
    // numbers the farthest apart.
    int at = 0;
    const int side = dither == kDispersed8 ? 8 : 4;
    for (int bit = 1; bit < side; bit *= 2)
        at = 4 * at + 2 * ((x ^ y) & bit ? 1 : 0) + (y & bit ? 1 : 0);
    return (at + 0.5) / (side * side);
}

} // namespace

std::array<uint32_t, 256> WinG::halftonePalette() {
    static const std::array<uint32_t, 10> kFirst{0x000000, 0x000080, 0x008000, 0x008080, 0x800000,
                                                 0x800080, 0x808000, 0xc0c0c0, 0xc0dcc0, 0xf0caa6};
    static const std::array<uint32_t, 10> kLast{0xf0fbff, 0xa4a0a0, 0x808080, 0x0000ff, 0x00ff00,
                                                0x00ffff, 0xff0000, 0xff00ff, 0xffff00, 0xffffff};
    constexpr uint32_t kGreys = 14; // at each end of the cube
    std::array<uint32_t, 256> out{};
    std::copy(kFirst.begin(), kFirst.end(), out.begin());
    std::copy(kLast.begin(), kLast.end(), out.end() - ptrdiff_t(kLast.size()));
    for (uint32_t i = 0; i < kGreys; ++i) {
        const uint32_t grey = (8 * i + 9) * 0x010101; // none of them the cube's
        out[kFirst.size() + i] = grey;
        out[255 - kFirst.size() - i] = ~grey & 0xffffff;
    }
    size_t next = kFirst.size() + kGreys;
    for (int i = 0; i < kShades * kShades * kShades; ++i) {
        const int red = i % kShades;
        const int green = i / kShades % kShades;
        const int blue = i / (kShades * kShades);
        const auto end = [](int shade) { return shade == 0 || shade == kShades - 1; };
        if (end(red) && end(green) && end(blue))
            continue; // the cube's corners are among Windows' own
        out[next++] =
            uint32_t(red * kShadeStep) | uint32_t(green * kShadeStep) << 8 | uint32_t(blue * kShadeStep) << 16;
    }
    return out;
}

WinG::WinG(Win32Process &process) {
    const auto gdi = [&process](Cpu &c, const char *name, const std::vector<uint32_t> &arguments) {
        uint32_t result = 0;
        if (Error error = c.call(process.standIn("GDI32.dll", name), arguments, result))
            c.abort(error.message);
        return result;
    };
    const auto provide = [&process](const char *name, int args, std::function<uint32_t(Cpu &)> fn) {
        process.provideStdcall("WING32.dll", name, args, std::move(fn));
    };
    provide("WinGCreateDC", 0, [gdi](Cpu &c) { return gdi(c, "CreateCompatibleDC", {0}); });
    // (BITMAPINFO*): the format to blit fastest, its height only a sign. They
    // are all as fast here: 8 bits, as every game with WinG can draw, and
    // the top row first.
    provide("WinGRecommendDIBFormat", 1, [](Cpu &c) {
        const uint32_t info = c.arg(0);
        if (!c.valid(info, 40))
            return 0u;
        std::fill_n(c.memory().data() + info, 40, uint8_t(0));
        c.write32(info, 40);
        c.write32(info + 4, 1);
        c.write32(info + 8, uint32_t(-1));
        c.write16(info + 12, 1);
        c.write16(info + 14, 8);
        return 1u;
    });
    provide("WinGCreateBitmap", 3, [gdi](Cpu &c) { // (dc, BITMAPINFO*, where its pixels' address goes)
        return gdi(c, "CreateDIBSection", {c.arg(0), c.arg(1), 0, c.arg(2), 0, 0});
    });
    // (bitmap, BITMAPINFO*): its pixels' address, and its header, if asked for.
    provide("WinGGetDIBPointer", 2, [gdi, &process](Cpu &c) {
        constexpr uint32_t kDibSection = 84; // a BITMAP of 24 bytes, a BITMAPINFOHEADER, and more
        const uint32_t header = c.arg(1);
        const uint32_t section = process.memory().alloc(kDibSection);
        if (!section)
            return 0u;
        uint32_t pixels = 0;
        if (gdi(c, "GetObjectA", {c.arg(0), kDibSection, section}) == kDibSection)
            pixels = c.read32(section + 20);
        if (pixels && c.valid(header, 40))
            for (uint32_t i = 0; i < 40; i += 4)
                c.write32(header + i, c.read32(section + 24 + i));
        process.memory().free(section);
        return pixels;
    });
    provide("WinGGetDIBColorTable", 4, [gdi](Cpu &c) { // (dc, first, count, RGBQUADs)
        return gdi(c, "GetDIBColorTable", {c.arg(0), c.arg(1), c.arg(2), c.arg(3)});
    });
    provide("WinGSetDIBColorTable", 4,
            [gdi](Cpu &c) { return gdi(c, "SetDIBColorTable", {c.arg(0), c.arg(1), c.arg(2), c.arg(3)}); });
    provide("WinGCreateHalftonePalette", 0, [gdi, &process](Cpu &c) {
        const uint32_t palette = process.memory().alloc(4 + 4 * 256); // a LOGPALETTE
        if (!palette)
            return 0u;
        c.write16(palette, 0x300);
        c.write16(palette + 2, 256);
        const std::array<uint32_t, 256> entries = halftonePalette();
        for (uint32_t i = 0; i < entries.size(); ++i)
            c.write32(palette + 4 + 4 * i, entries[i]);
        const uint32_t made = gdi(c, "CreatePalette", {palette});
        process.memory().free(palette);
        return made;
    });
    // (dc, colour, dither): a brush of the halftone palette's colours, mixed
    // to look like the one asked for.
    provide("WinGCreateHalftoneBrush", 3, [gdi, &process](Cpu &c) {
        constexpr uint32_t kSide = 8;
        const uint32_t color = c.arg(1);
        if (c.arg(2) > kClustered4)
            return 0u;
        const uint32_t dib = process.memory().alloc(40 + 4 * kSide * kSide);
        if (!dib)
            return 0u;
        std::fill_n(c.memory().data() + dib, 40, uint8_t(0));
        c.write32(dib, 40);
        c.write32(dib + 4, kSide);
        c.write32(dib + 8, uint32_t(-int(kSide)));
        c.write16(dib + 12, 1);
        c.write16(dib + 14, 32);
        for (uint32_t i = 0; i < kSide * kSide; ++i) {
            const double above = 1 - threshold(c.arg(2), int(i % kSide), int(i / kSide));
            uint32_t pixel = 0;
            for (int channel = 0; channel < 3; ++channel) { // red, green, blue
                const int value = int(color >> (8 * channel) & 0xff);
                const int shade = value / kShadeStep + (double(value % kShadeStep) / kShadeStep > above ? 1 : 0);
                pixel |= uint32_t(shade * kShadeStep) << (8 * (2 - channel));
            }
            c.write32(dib + 40 + 4 * i, pixel);
        }
        const uint32_t brush = gdi(c, "CreateDIBPatternBrushPt", {dib, 0});
        process.memory().free(dib);
        return brush;
    });
    provide("WinGBitBlt", 8, [gdi](Cpu &c) { // (to, x, y, width, height, from, x, y)
        return gdi(c, "BitBlt",
                   {c.arg(0), c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), c.arg(6), c.arg(7), kSrcCopy});
    });
    provide("WinGStretchBlt", 10, [gdi](Cpu &c) { // (to, x, y, width, height, from, x, y, width, height)
        std::vector<uint32_t> arguments;
        for (int i = 0; i < 10; ++i)
            arguments.push_back(c.arg(i));
        arguments.push_back(kSrcCopy);
        return gdi(c, "StretchBlt", arguments);
    });
}

} // namespace reluva::x86
