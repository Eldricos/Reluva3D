// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/wing.h"

#include "emulation/x86/win32.h"
#include "graphics/halftone.h"

#include <array>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr const char *kDll = "WING32.dll";
constexpr uint32_t kHeaderSize = 40; // a BITMAPINFOHEADER's
constexpr uint32_t kDibSectionSize = 84;
constexpr uint32_t kCopy = 0xcc0020; // SRCCOPY
constexpr uint32_t kDeleteScans = 3; // STRETCH_DELETESCANS

} // namespace

WinG::WinG(Win32Process &process) {
    process.useEraGdi();
    // Calls one of GDI's functions.
    const auto gdi = [&process](Cpu &c, const char *name, const std::vector<uint32_t> &arguments) {
        uint32_t result = 0;
        if (Error e = c.call(process.standIn("GDI32.dll", name), arguments, result))
            c.abort(e.message);
        return result;
    };

    process.provideStdcall(kDll, "WinGCreateDC", 0, [gdi](Cpu &c) { return gdi(c, "CreateCompatibleDC", {0}); });
    // WinGRecommendDIBFormat(BITMAPINFO*): 8 bits, bottom up. No other depth
    // could be made under Win32s, and here none is faster.
    process.provideStdcall(kDll, "WinGRecommendDIBFormat", 1, [](Cpu &c) {
        const uint32_t out = c.arg(0);
        if (!c.valid(out, kHeaderSize))
            return 0u;
        for (uint32_t at = 0; at < kHeaderSize; at += 4)
            c.write32(out + at, 0);
        c.write32(out, kHeaderSize);
        c.write32(out + 4, 1);
        c.write32(out + 8, 1);
        c.write16(out + 12, 1);
        c.write16(out + 14, 8);
        return 1u;
    });
    // WinGCreateBitmap(dc, BITMAPINFO*, void **bits)
    process.provideStdcall(kDll, "WinGCreateBitmap", 3, [gdi](Cpu &c) {
        return gdi(c, "CreateDIBSection", {c.arg(0), c.arg(1), 0 /* DIB_RGB_COLORS */, c.arg(2), 0, 0});
    });
    // WinGGetDIBPointer(bitmap, BITMAPINFO*): its pixels, and its header.
    process.provideStdcall(kDll, "WinGGetDIBPointer", 2, [&process, gdi](Cpu &c) {
        const uint32_t header = c.arg(1);
        const uint32_t section = process.memory().alloc(kDibSectionSize);
        uint32_t bits = 0;
        // Less is written for a bitmap that isn't a DIB section, and for other objects.
        if (section && gdi(c, "GetObjectA", {c.arg(0), kDibSectionSize, section}) == kDibSectionSize) {
            bits = c.read32(section + 20);
            if (header && c.valid(header, kHeaderSize))
                for (uint32_t at = 0; at < kHeaderSize; at += 4)
                    c.write32(header + at, c.read32(section + 24 + at));
        }
        process.memory().free(section);
        return bits;
    });
    for (const auto &[name, function] : {std::array{"WinGGetDIBColorTable", "GetDIBColorTable"},
                                         std::array{"WinGSetDIBColorTable", "SetDIBColorTable"}})
        process.provideStdcall(kDll, name, 4, [gdi, function = function](Cpu &c) {
            return gdi(c, function, {c.arg(0), c.arg(1), c.arg(2), c.arg(3)});
        });

    // WinGBitBlt(to, x, y, width, height, from, x, y)
    process.provideStdcall(kDll, "WinGBitBlt", 8, [gdi](Cpu &c) {
        return gdi(c, "BitBlt",
                   {c.arg(0), c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), c.arg(6), c.arg(7), kCopy});
    });
    // WinGStretchBlt(to, x, y, width, height, from, x, y, width, height)
    process.provideStdcall(kDll, "WinGStretchBlt", 10, [gdi](Cpu &c) {
        std::vector<uint32_t> arguments;
        for (int i = 0; i < 10; ++i)
            arguments.push_back(c.arg(i));
        arguments.push_back(kCopy);
        const uint32_t to = c.arg(0);
        const uint32_t mode = gdi(c, "SetStretchBltMode", {to, kDeleteScans});
        const uint32_t result = gdi(c, "StretchBlt", arguments);
        if (mode)
            gdi(c, "SetStretchBltMode", {to, mode});
        return result;
    });

    process.provideStdcall(kDll, "WinGCreateHalftonePalette", 0, [&process, gdi](Cpu &c) {
        const std::array<uint32_t, 256> &colors = halftonePalette();
        const uint32_t logical = process.memory().alloc(4 + 256 * 4); // a LOGPALETTE
        if (!logical)
            return 0u;
        c.write32(logical, 0x300 | 256 << 16);
        for (uint32_t i = 0; i < 256; ++i)
            c.write32(logical + 4 + i * 4, colors[i]);
        const uint32_t palette = gdi(c, "CreatePalette", {logical});
        process.memory().free(logical);
        return palette;
    });
    // WinGCreateHalftoneBrush(dc, color, dither): a pattern, whatever the display's depth.
    process.provideStdcall(kDll, "WinGCreateHalftoneBrush", 3, [&process, gdi](Cpu &c) {
        constexpr uint32_t kTable = kHeaderSize;
        constexpr uint32_t kPixels = kTable + 256 * 4;
        if (c.arg(2) > uint32_t(HalftoneDither::kClustered4x4))
            return 0u;
        const uint32_t dib = process.memory().alloc(kPixels + 64);
        if (!dib)
            return 0u;
        for (uint32_t at = 0; at < kHeaderSize; at += 4)
            c.write32(dib + at, 0);
        c.write32(dib, kHeaderSize);
        c.write32(dib + 4, 8);
        c.write32(dib + 8, uint32_t(-8));
        c.write16(dib + 12, 1);
        c.write16(dib + 14, 8);
        for (uint32_t i = 0; i < 256; ++i) {
            const uint32_t ref = halftonePalette()[i]; // a RGBQUAD has its blue first
            c.write32(dib + kTable + i * 4, (ref & 0xff) << 16 | (ref & 0xff00) | ref >> 16);
        }
        const std::array<uint8_t, 64> pattern = halftonePattern(c.arg(1) & 0xffffff, HalftoneDither(c.arg(2)));
        for (uint32_t i = 0; i < 64; ++i)
            c.write8(dib + kPixels + i, pattern[i]);
        const uint32_t brush = gdi(c, "CreateDIBPatternBrushPt", {dib, 0});
        process.memory().free(dib);
        return brush;
    });
}

} // namespace reluva::x86
