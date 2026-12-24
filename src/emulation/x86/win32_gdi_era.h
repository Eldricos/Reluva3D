// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What win32_gdi.cpp and win32_gdi_era.cpp share: Win32Process's own.

#include "emulation/x86/win32.h"
#include "graphics/shapes.h"
#include "graphics/system_palette.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace reluva::x86 {

namespace gdi {

constexpr uint32_t kDibPalColors = 1; // a colour table of indices into the palette selected
constexpr uint32_t kBiRgb = 0;
constexpr int64_t kLargestBitmap = 64 << 20; // bytes

/** A pixel's value in a bitmap. */
///@{
uint32_t readPixel(const Cpu &c, const Win32Process::GdiBitmap &b, int x, int y);
void writePixel(Cpu &c, const Win32Process::GdiBitmap &b, int x, int y, uint32_t v);
///@}
/** The bytes of a row of a DIB: whole DWORDs. */
int strideOf(int width, int bits);

/** A BITMAPINFOHEADER's fields that say how its pixels are laid out. */
struct DibHeader {
    uint32_t size = 0;
    int width = 0;
    int height = 0; // negative: top down
    int bits = 0;
    uint32_t compression = 0;
    uint32_t colorsUsed = 0;
};
/** Reads a header; the masks of its channels; and whether such a DIB is taken, of 1 and 4 bits too if `era`. */
///@{
DibHeader readDibHeader(const Cpu &c, uint32_t info);
std::array<uint32_t, 3> dibMasks(const Cpu &c, uint32_t info, const DibHeader &h);
bool supportedDib(const DibHeader &h, bool era);
///@}

/** What a blit takes from its context. */
struct BlitOptions {
    std::optional<std::array<int, 4>> clip; // left, top, right, bottom; none: the bitmap
    /** The brush at a pixel, as the bitmap's own value; nothing where it draws nothing. Unset, no patterns. */
    std::function<std::optional<uint32_t>(int x, int y)> pattern;
    /** A source pixel's value as the destination's, where it isn't by colour. */
    std::function<uint32_t(uint32_t value)> convert;
};
/**
 * Copies the source rectangle (sx, sy, sw, sh) to the destination's,
 * scaled to it by the nearest pixel, and mirrored where the signs of the
 * widths or of the heights differ, as StretchBlt does; no source reads as
 * black. False for an operation that needs a pattern there is none for.
 */
bool blit(Cpu &c, const Win32Process::GdiBitmap &to, int dx, int dy, int dw, int dh,
          const Win32Process::GdiBitmap *from, int sx, int sy, int sw, int sh, uint32_t rop,
          const BlitOptions &options = {});

} // namespace gdi

/** A hatched brush, or one with a bitmap for a pattern. */
struct Win32Process::PatternBrush : SolidBrush {
    /** One of a style (LOGBRUSH's), and a colour for a hatched one. */
    PatternBrush(uint32_t brushStyle, uint32_t rgb) : SolidBrush(rgb) { style = brushStyle; }
    std::array<uint8_t, 8> hatch{};
    int width = 0;
    int height = 0;
    std::vector<uint32_t> pixels; // COLORREFs, top row first
    bool monochrome = false;      // pixels of 0 and 1: the text and background colours
};

/** What GDI does for a process that asked for useEraGdi(). */
struct Win32Process::EraGdi {
    /** For that process. */
    explicit EraGdi(Win32Process &owner);

    /** Takes over from, and adds to, the stand-ins there are. */
    ///@{
    void addShapes();
    void addBrushes();
    void addBitmaps();
    void addContexts();
    void addPalettes();
    void addText();
    ///@}

    /** Whether the display has a palette. */
    bool palettized() const { return process.screenBits == 8; }
    /** Makes a bitmap of 8 bits one of the display's: its pixels slots of the palette. */
    void shareColors(GdiBitmapObject &o) const;
    /** Every window drawn again in the palette's new colours. */
    void colorsChanged();

    /** A COLORREF of any kind as red, green and blue, and as a bitmap's pixel. */
    ///@{
    uint32_t resolve(const DeviceContext &dc, uint32_t ref) const;
    uint32_t pixelFor(const DeviceContext &dc, const GdiBitmap &b, uint32_t ref) const;
    ///@}
    /** A logical point in the bitmap's pixels. */
    ///@{
    static int toX(const DeviceContext &dc, int x) { return within(int64_t(x) - dc.originX + dc.viewportX); }
    static int toY(const DeviceContext &dc, int y) { return within(int64_t(y) - dc.originY + dc.viewportY); }
    ///@}
    /** A coordinate kept where sizes can be added to it. */
    static int within(int64_t v) { return int(std::clamp<int64_t>(v, -(1 << 28), 1 << 28)); }
    /** What may be drawn on: the clipping rectangle within the bitmap. */
    static Rect area(const DeviceContext &dc);
    /** What a brush draws, as a bitmap's pixels; nothing for the null brush. */
    std::function<std::optional<uint32_t>(int x, int y)> brushAt(const DeviceContext &dc, uint32_t brush) const;
    /** For a blit into a context, from one (or from a DIB, null). */
    gdi::BlitOptions optionsFor(const DeviceContext &to, const DeviceContext *from) const;
    /** The slots a DIB's DIB_PAL_COLORS table comes to; unset where the display has no palette. */
    std::function<uint32_t(uint32_t)> paletteSlots(Cpu &c, const DeviceContext &dc, uint32_t info,
                                                   const gdi::DibHeader &h) const;
    /** Where text goes: its top left for SetTextAlign's point, in the bitmap's pixels. */
    static Point placeText(DeviceContext &dc, int x, int y, int width, int height, int ascent);

    /** Paints pixels with a brush, in a raster operation. */
    void paint(Cpu &c, const DeviceContext &dc, const shapes::Region &region,
               const std::function<std::optional<uint32_t>(int, int)> &colorAt, uint8_t op,
               const shapes::Region *except = nullptr) const;
    /** An outline with the pen, or a figure with the brush inside. Points in the bitmap's pixels. */
    ///@{
    void outline(Cpu &c, uint32_t dc, std::span<const Point> points, bool closed);
    void figure(Cpu &c, uint32_t dc, std::span<const Point> points, std::span<const int> counts);
    ///@}

    Win32Process &process;
    SystemPalette palette;
    std::shared_ptr<std::vector<uint32_t>> colors;        // the palette's, for every bitmap of the display's
    std::map<uint32_t, std::vector<uint8_t>> slots;       // where a realized palette's entries are
    std::map<uint32_t, std::vector<DeviceContext>> saved; // SaveDC's

private:
    struct PenLook {
        shapes::PenStyle style = shapes::PenStyle::kSolid;
        int width = 1;
        uint32_t color = 0;
    };
    PenLook penOf(const DeviceContext &dc) const;
    std::function<std::optional<uint32_t>(int, int)> solid(const DeviceContext &dc, uint32_t ref) const;

    bool _telling = false; // of a change of colours
};

} // namespace reluva::x86
