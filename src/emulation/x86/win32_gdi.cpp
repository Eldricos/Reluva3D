// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GDI32's device contexts, fonts and text, bitmaps, DIB sections, blits and
// palettes, as Microsoft's API documentation describes them. Text is drawn
// in Reluva's built-in bitmap font, scaled to the font's height: the shapes
// aren't the font's. Bitmaps are of 8, 16, 24 or 32 bits; a window's device
// context draws nowhere, and reads as black. What useEraGdi() adds is in
// win32_gdi_era.cpp.

#include "emulation/x86/win32.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32_gdi_era.h"

#include "common/text.h"
#include "graphics/font.h"
#include "graphics/truetype.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace reluva::x86 {

using namespace gdi;

namespace {

constexpr uint32_t kTransparent = 1; // SetBkMode's

// A call's text given with its length, 4096 at most; empty if it isn't all there.
std::string guestText(Cpu &c, uint32_t text, uint32_t count) {
    count = std::min(count, 4096u);
    if (!c.valid(text, count))
        return {};
    return {reinterpret_cast<const char *>(c.memory().data() + text), count};
}
constexpr uint32_t kBiBitFields = 3;
constexpr uint32_t kPcReserved = 0x01;
constexpr uint32_t kClrInvalid = 0xffffffffu;
// GetStockObject(DEFAULT_PALETTE), as win32_user.cpp hands stock objects out.
constexpr uint32_t kDefaultPalette = 0x28000 + 15;
// The bitmap a memory device context starts with (1 by 1 and monochrome on
// Windows): nothing to draw into here.
constexpr uint32_t kDefaultBitmap = 0x2ff00;
// GetStockObject(WHITE_BRUSH) (win32_user.cpp): a context's brush at first.
constexpr uint32_t kWhiteBrush = 0x28000;
// The stock pens: WHITE_PEN, BLACK_PEN, NULL_PEN.
constexpr uint32_t kWhitePen = 0x28006;
constexpr uint32_t kBlackPen = 0x28007;
constexpr uint32_t kNullPen = 0x28008;

// The built-in font's scale for a font whose cell is `height` pixels high.
int scaleFor(int height) {
    return std::max(1, (height + font::kLineHeight / 2) / font::kLineHeight);
}

} // namespace

int gdi::strideOf(int width, int bits) {
    return (width * bits + 31) / 32 * 4;
}

namespace {

// A COLORREF's channels (red, green, blue) packed by masks, each scaled to
// its mask's width; and unpacked.
uint32_t pack(const std::array<uint32_t, 3> &masks, uint32_t ref) {
    uint32_t v = 0;
    for (int i = 0; i < 3; ++i) {
        const uint32_t m = masks[size_t(i)];
        if (!m)
            continue;
        const int shift = std::countr_zero(m);
        const uint32_t top = m >> shift;
        const uint32_t channel = (ref >> (8 * i)) & 0xff;
        v |= ((channel * top + 127) / 255) << shift & m;
    }
    return v;
}

uint32_t unpack(const std::array<uint32_t, 3> &masks, uint32_t pixel) {
    uint32_t ref = 0;
    for (int i = 0; i < 3; ++i) {
        const uint32_t m = masks[size_t(i)];
        if (!m)
            continue;
        const int shift = std::countr_zero(m);
        const uint64_t top = m >> shift;
        const uint64_t v = (pixel & m) >> shift;
        ref |= uint32_t((v * 255 + top / 2) / top) << (8 * i);
    }
    return ref;
}

// The entry of `colors` (COLORREFs, or PALETTEENTRYs) nearest a COLORREF.
uint32_t nearest(const std::vector<uint32_t> &colors, uint32_t ref) {
    uint32_t best = 0;
    int bestDistance = 1 << 30;
    for (size_t i = 0; i < colors.size(); ++i) {
        int distance = 0;
        for (int k = 0; k < 3; ++k) {
            const int d = int((colors[i] >> (8 * k)) & 0xff) - int((ref >> (8 * k)) & 0xff);
            distance += d * d;
        }
        if (distance < bestDistance) {
            bestDistance = distance;
            best = uint32_t(i);
        }
    }
    return best;
}

} // namespace

uint32_t gdi::readPixel(const Cpu &c, const Win32Process::GdiBitmap &b, int x, int y) {
    if (b.bits < 8) {
        const uint32_t at = b.memory + uint32_t(y * b.pitch) + uint32_t(x * b.bits / 8);
        return uint32_t(c.read8(at)) >> (8 - b.bits - x * b.bits % 8) & ((1u << b.bits) - 1);
    }
    const uint32_t bytes = uint32_t(b.bits / 8);
    const uint32_t at = b.memory + uint32_t(y * b.pitch) + uint32_t(x) * bytes;
    uint32_t v = 0;
    for (uint32_t i = 0; i < bytes; ++i)
        v |= uint32_t(c.read8(at + i)) << (8 * i);
    return v;
}

void gdi::writePixel(Cpu &c, const Win32Process::GdiBitmap &b, int x, int y, uint32_t v) {
    if (b.bits < 8) {
        const uint32_t at = b.memory + uint32_t(y * b.pitch) + uint32_t(x * b.bits / 8);
        const int shift = 8 - b.bits - x * b.bits % 8;
        const uint32_t mask = ((1u << b.bits) - 1) << shift;
        c.write8(at, uint8_t((c.read8(at) & ~mask) | (v << shift & mask)));
        return;
    }
    const uint32_t bytes = uint32_t(b.bits / 8);
    const uint32_t at = b.memory + uint32_t(y * b.pitch) + uint32_t(x) * bytes;
    for (uint32_t i = 0; i < bytes; ++i)
        c.write8(at + i, uint8_t(v >> (8 * i)));
}

namespace {

// Whether pixels can be copied from one bitmap to the other as they are:
// the same depth, and the same colours for the values tried.
bool sameFormat(const Win32Process::GdiBitmap &from, const Win32Process::GdiBitmap &to) {
    if (from.bits != to.bits)
        return false;
    if (from.system && to.system)
        return true;
    if (!from.colorOf || !to.pixelOf)
        return true;
    std::vector<uint32_t> tried;
    if (from.bits <= 8) {
        for (uint32_t i = 0; i < 1u << from.bits; ++i)
            tried.push_back(i);
    } else {
        tried = {0, 0x1f, 0x3e0, 0x7c00, 0x7e0, 0xf800, 0xff, 0xff00, 0xff0000, 0xffffff};
    }
    const uint32_t mask = from.bits == 32 ? 0xffffffu : (1u << from.bits) - 1;
    return std::all_of(tried.begin(), tried.end(), [&](uint32_t v) {
        v &= mask;
        return to.pixelOf(from.colorOf(v)) == v;
    });
}

// Ternary raster operations (the second byte of a ROP code: a truth table
// indexed by pattern 4, source 2, destination 1) that don't use the
// pattern.
bool usesPattern(uint8_t op) {
    return (op >> 4) != (op & 0xf);
}

uint32_t rasterOp(uint8_t op, uint32_t source, uint32_t destination) {
    uint32_t r = 0;
    for (int i = 0; i < 4; ++i)
        if (op >> i & 1)
            r |= (i & 2 ? source : ~source) & (i & 1 ? destination : ~destination);
    return r;
}

} // namespace

bool gdi::blit(Cpu &c, const Win32Process::GdiBitmap &to, int dx, int dy, int dw, int dh,
               const Win32Process::GdiBitmap *from, int sx, int sy, int sw, int sh, uint32_t rop,
               const BlitOptions &options) {
    const uint8_t op = uint8_t(rop >> 16);
    const bool patterned = usesPattern(op);
    if (patterned && !options.pattern)
        return false;
    bool flipX = false;
    bool flipY = false;
    if (dw < 0) {
        dx += dw;
        dw = -dw;
        flipX = !flipX;
    }
    if (dh < 0) {
        dy += dh;
        dh = -dh;
        flipY = !flipY;
    }
    if (sw < 0) {
        sx += sw;
        sw = -sw;
        flipX = !flipX;
    }
    if (sh < 0) {
        sy += sh;
        sh = -sh;
        flipY = !flipY;
    }
    if (!dw || !dh || !to.bits)
        return true;
    const uint32_t mask = to.bits == 32 ? 0xffffffffu : (1u << to.bits) - 1;
    const uint32_t black = to.pixelOf ? to.pixelOf(0) : 0;
    const uint32_t white = to.pixelOf ? to.pixelOf(0xffffff) : mask;
    const std::array<int, 4> clip = options.clip.value_or(std::array<int, 4>{0, 0, to.width, to.height});
    const bool raw = !options.convert && from && sameFormat(*from, to);
    std::unordered_map<uint32_t, uint32_t> converted;
    // A bitmap copied onto itself is read whole before it's written.
    std::vector<uint32_t> before;
    if (from && from->memory == to.memory) {
        before.reserve(size_t(from->width) * size_t(from->height));
        for (int y = 0; y < from->height; ++y)
            for (int x = 0; x < from->width; ++x)
                before.push_back(readPixel(c, *from, x, y));
    }
    auto sourceValue = [&](int x, int y) {
        if (!from || x < 0 || y < 0 || x >= from->width || y >= from->height)
            return black;
        const uint32_t v =
            before.empty() ? readPixel(c, *from, x, y) : before[size_t(y) * size_t(from->width) + size_t(x)];
        if (raw || (!options.convert && (!from->colorOf || !to.pixelOf)))
            return v;
        auto [it, added] = converted.try_emplace(v, 0);
        if (added)
            it->second = options.convert ? options.convert(v) : to.pixelOf(from->colorOf(v));
        return it->second;
    };
    for (int j = 0; j < dh; ++j) {
        const int ty = dy + j;
        if (ty < std::max(clip[1], 0) || ty >= std::min(clip[3], to.height))
            continue;
        const int y = sy + int(int64_t(flipY ? dh - 1 - j : j) * sh / dh);
        for (int i = 0; i < dw; ++i) {
            const int tx = dx + i;
            if (tx < std::max(clip[0], 0) || tx >= std::min(clip[2], to.width))
                continue;
            const std::optional<uint32_t> pattern = patterned ? options.pattern(tx, ty) : 0u;
            if (!pattern)
                continue;
            uint32_t v;
            if (op == 0x00) {
                v = black;
            } else if (op == 0xff) {
                v = white;
            } else {
                const int x = sx + int(int64_t(flipX ? dw - 1 - i : i) * sw / dw);
                const uint32_t s = sw && sh ? sourceValue(x, y) : black;
                if (op == 0xcc)
                    v = s;
                else if (patterned)
                    v = shapes::rasterOp3(op, *pattern, s, readPixel(c, to, tx, ty)) & mask;
                else
                    v = rasterOp(op, s, readPixel(c, to, tx, ty)) & mask;
            }
            writePixel(c, to, tx, ty, v);
        }
    }
    return true;
}

DibHeader gdi::readDibHeader(const Cpu &c, uint32_t p) {
    DibHeader h;
    h.size = c.read32(p);
    h.width = int32_t(c.read32(p + 4));
    h.height = int32_t(c.read32(p + 8));
    h.bits = c.read16(p + 14);
    h.compression = c.read32(p + 16);
    h.colorsUsed = c.read32(p + 32);
    return h;
}

// A DIB's masks: BI_BITFIELDS's, after a BITMAPINFOHEADER (or in a later
// header, at the same place); otherwise 5-5-5 for 16 bits, 8-8-8 above.
std::array<uint32_t, 3> gdi::dibMasks(const Cpu &c, uint32_t info, const DibHeader &h) {
    if (h.compression == kBiBitFields)
        return {c.read32(info + 40), c.read32(info + 44), c.read32(info + 48)};
    if (h.bits == 16)
        return {0x7c00, 0x03e0, 0x001f};
    return {0xff0000, 0xff00, 0xff};
}

bool gdi::supportedDib(const DibHeader &h, bool era) {
    const bool depth =
        (era && (h.bits == 1 || h.bits == 4)) || h.bits == 8 || h.bits == 16 || h.bits == 24 || h.bits == 32;
    const bool layout = h.compression == kBiRgb || (h.compression == kBiBitFields && h.bits > 8 && h.bits != 24);
    return depth && layout && h.width > 0 && h.height != 0 && h.width <= 0x8000 && std::abs(h.height) <= 0x8000;
}

Win32Process::GdiBitmapObject Win32Process::makeBitmap(int width, int height, int bits, bool bottomUp,
                                                       std::array<uint32_t, 3> masks, std::vector<uint32_t> colors,
                                                       uint32_t memory) {
    GdiBitmapObject o;
    const int stride = strideOf(width, bits);
    if (!memory) {
        o.block = _arena->alloc(uint32_t(stride) * uint32_t(height));
        memory = o.block;
    }
    GdiBitmap &b = o.bitmap;
    b.memory = bottomUp ? memory + uint32_t(stride) * uint32_t(height - 1) : memory;
    b.width = width;
    b.height = height;
    b.pitch = bottomUp ? -stride : stride;
    b.bits = bits;
    if (bits <= 8) {
        colors.resize(size_t(1) << bits);
        o.colors = std::make_shared<std::vector<uint32_t>>(std::move(colors));
        b.pixelOf = [table = o.colors](uint32_t ref) { return nearest(*table, ref); };
        b.colorOf = [table = o.colors](uint32_t v) { return (*table)[v & (table->size() - 1)] & 0xffffff; };
    } else {
        b.pixelOf = [masks](uint32_t ref) { return pack(masks, ref); };
        b.colorOf = [masks](uint32_t v) { return unpack(masks, v); };
    }
    return o;
}

Win32Process::DeviceContext &Win32Process::deviceContext(uint32_t dc) {
    DeviceContext &d = _deviceContexts[dc];
    // A window's: a surface the size of its client area, made anew when
    // the window's size has changed. The desktop's (GetDC(0)) has none.
    if (dc > kWindowDeviceContexts && dc <= kWindowDeviceContexts + 0xffff) {
        const uint32_t window = 0x10000 | (dc & 0xffff);
        const auto area = clientArea(window);
        if (!area || (*area)[2] <= 0 || (*area)[3] <= 0)
            return d;
        auto it = _windowSurfaces.find(window);
        if (it == _windowSurfaces.end() || it->second.bitmap.width != (*area)[2] ||
            it->second.bitmap.height != (*area)[3]) {
            if (it != _windowSurfaces.end())
                _arena->free(it->second.block);
            it = _windowSurfaces
                     .insert_or_assign(window, makeBitmap((*area)[2], (*area)[3], _era && _era->palettized() ? 8 : 32,
                                                          false, {0xff0000, 0xff00, 0xff}, {}))
                     .first;
            GdiBitmap &made = it->second.bitmap;
            std::memset(_cpu.memory().data() + it->second.block, 0, size_t(made.pitch) * size_t(made.height));
            if (made.bits == 8)
                _era->shareColors(it->second);
        }
        d.target = it->second.bitmap;
    }
    return d;
}

void Win32Process::drawnOn(uint32_t dc) {
    if (!windowDrawn || dc <= kWindowDeviceContexts || dc > kWindowDeviceContexts + 0xffff)
        return;
    const uint32_t window = 0x10000 | (dc & 0xffff);
    auto it = _windowSurfaces.find(window);
    if (it == _windowSurfaces.end())
        return;
    const GdiBitmap &b = it->second.bitmap;
    if (b.bits == 8) {
        std::vector<uint32_t> pixels;
        pixels.reserve(size_t(b.width) * size_t(b.height));
        for (int y = 0; y < b.height; ++y)
            for (int x = 0; x < b.width; ++x) {
                const uint32_t ref = b.colorOf(readPixel(_cpu, b, x, y));
                pixels.push_back((ref & 0xff) << 16 | (ref & 0xff00) | ref >> 16);
            }
        windowDrawn(window, pixels.data(), b.width, b.height);
        return;
    }
    windowDrawn(window, reinterpret_cast<const uint32_t *>(_cpu.memory().data() + b.memory), b.width, b.height);
}

bool Win32Process::drawIntoWindow(uint32_t window, int x, int y, int width, int height, const uint32_t *pixels) {
    const uint32_t dc = kWindowDeviceContexts | (window & 0xffff);
    const DeviceContext &d = deviceContext(dc);
    if (!d.target)
        return false;
    // A window's surface is 32 bits a pixel, 0x00rrggbb, or 8 on a display
    // with a palette (deviceContext).
    const GdiBitmap &b = *d.target;
    const int left = std::max(0, x);
    const int right = std::min(b.width, x + width);
    for (int row = std::max(0, y); row < std::min(b.height, y + height) && left < right; ++row) {
        if (b.bits == 8) {
            for (int at = left; at < right; ++at) {
                const uint32_t rgb = pixels[size_t(row - y) * size_t(width) + size_t(at - x)];
                writePixel(_cpu, b, at, row, b.pixelOf((rgb & 0xff) << 16 | (rgb & 0xff00) | (rgb >> 16 & 0xff)));
            }
            continue;
        }
        uint8_t *to = _cpu.memory().data() + b.memory + size_t(row) * size_t(b.pitch) + size_t(left) * 4;
        std::memcpy(to, pixels + size_t(row - y) * size_t(width) + size_t(left - x), size_t(right - left) * 4);
    }
    drawnOn(dc);
    return true;
}

Win32Process::TextSize Win32Process::textSize(const DeviceContext &dc, std::string_view text, bool utf8) {
    float pixels = 0;
    if (ttf::Font *font = trueTypeFace(dc, pixels))
        return {font->width(utf8 ? std::string(text) : text::windows1252ToUtf8(text), pixels), int(std::lround(pixels)),
                font->ascent(pixels)};
    const std::string ansi = utf8 ? toWindows1252(text) : std::string(text);
    const auto it = _fonts.find(dc.font);
    const int scale = scaleFor(it == _fonts.end() ? 16 : it->second.height);
    return {int(ansi.size()) * font::kAdvance * scale, font::kLineHeight * scale, font::kCapHeight * scale};
}

bool Win32Process::textPicture(const DeviceContext &dc, std::string_view text, Surface &out, bool utf8) {
    const TextSize size = textSize(dc, text, utf8);
    out.create(std::max(1, size.width), std::max(1, size.height), PixelFormat::kRGBA32);
    const std::string ansi = utf8 ? toWindows1252(text) : std::string(text);
    float pixels = 0;
    if (ttf::Font *font = trueTypeFace(dc, pixels)) {
        font->draw(out, 0, 0, utf8 ? std::string(text) : text::windows1252ToUtf8(text), pixels, {255, 255, 255});
        const uint8_t quality = _fonts.at(dc.font).quality;
        return quality == 4 || quality == 5; // ANTIALIASED_QUALITY, CLEARTYPE_QUALITY
    }
    const auto it = _fonts.find(dc.font);
    font::drawText(out, 0, 0, ansi, {255, 255, 255}, scaleFor(it == _fonts.end() ? 16 : it->second.height));
    return false;
}

Win32Process::Glyph Win32Process::glyph(uint32_t dc, uint32_t character) {
    const auto it = _fonts.find(deviceContext(dc).font);
    const int scale = scaleFor(it == _fonts.end() ? 16 : it->second.height);
    Glyph g;
    g.width = font::kAdvance * scale;
    g.height = font::kLineHeight * scale;
    g.descent = (font::kLineHeight - font::kCapHeight) * scale;
    Surface cell;
    cell.create(g.width, g.height, PixelFormat::kRGBA32);
    const char text = char(character);
    font::drawText(cell, 0, 0, {&text, 1}, {255, 255, 255}, scale);
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x)
            g.set.push_back(cell.pixels[size_t(y * g.width + x) * 4 + 3] != 0);
    return g;
}

uint32_t Win32Process::createDeviceContext(GdiBitmap bitmap) {
    const uint32_t dc = _nextGdiObject++;
    _deviceContexts[dc].target = std::move(bitmap);
    return dc;
}

void Win32Process::deleteDeviceContext(uint32_t dc) {
    _deviceContexts.erase(dc);
}

uint32_t Win32Process::patternBrush(const GdiBitmap &from) {
    constexpr int kSide = 8; // as Windows 95 has them, whatever the bitmap's size
    auto brush = std::make_shared<PatternBrush>(3 /* BS_PATTERN */, 0);
    brush->width = std::min(from.width, kSide);
    brush->height = std::min(from.height, kSide);
    if (!from.colorOf || brush->width <= 0 || brush->height <= 0)
        return 0;
    for (int y = 0; y < brush->height; ++y)
        for (int x = 0; x < brush->width; ++x)
            brush->pixels.push_back(from.colorOf(readPixel(_cpu, from, x, y)));
    return addHandle(std::move(brush));
}

bool Win32Process::fillRect(Cpu &c, uint32_t dc, int left, int top, int right, int bottom,
                            std::optional<uint32_t> color, const PatternBrush *pattern) {
    const DeviceContext &d = deviceContext(dc);
    if (!d.target)
        return true; // the desktop's, or a window without a client area: drawn nowhere
    const GdiBitmap &b = *d.target;
    const std::array<int, 4> area = d.clip.value_or(std::array<int, 4>{0, 0, b.width, b.height});
    const int x0 = std::max({left - d.originX, area[0], 0});
    const int y0 = std::max({top - d.originY, area[1], 0});
    const int x1 = std::min({right - d.originX, area[2], b.width});
    const int y1 = std::min({bottom - d.originY, area[3], b.height});
    if (!b.pixelOf || (!color && !pattern && !b.colorOf))
        return false;
    std::vector<uint32_t> cells; // the pattern's pixels
    if (pattern)
        for (const uint32_t each : pattern->pixels)
            cells.push_back(b.pixelOf(each));
    const uint32_t fill = color ? b.pixelOf(*color) : 0;
    const auto pixel = [&](int x, int y) {
        if (pattern)
            return cells[size_t(y % pattern->height * pattern->width + x % pattern->width)];
        return color ? fill : b.pixelOf(~b.colorOf(readPixel(c, b, x, y)) & 0xffffff);
    };
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            writePixel(c, b, x, y, pixel(x, y));
    if (x0 < x1 && y0 < y1)
        drawnOn(dc);
    return true;
}

// With the opaque background mode, on the background colour.
void Win32Process::drawGdiText(Cpu &c, DeviceContext &dc, int x0, int y0, const std::string &chars, bool utf8,
                               std::array<int, 4> clip) {
    if (!dc.target)
        return;
    const GdiBitmap &b = *dc.target;
    clip = {std::max(clip[0], 0), std::max(clip[1], 0), std::min(clip[2], b.width), std::min(clip[3], b.height)};
    if (_era) {
        const TextSize size = textSize(dc, chars, utf8);
        const Point at = EraGdi::placeText(dc, x0, y0, size.width, size.height, size.ascent);
        x0 = at.x;
        y0 = at.y;
        const Rect area = EraGdi::area(dc);
        clip = {std::max(clip[0], area.left), std::max(clip[1], area.top), std::min(clip[2], area.right),
                std::min(clip[3], area.bottom)};
    }
    Surface glyphs;
    const bool smooth = textPicture(dc, chars, glyphs, utf8) && b.bits >= 16 && b.colorOf;
    const uint32_t ink = _era ? _era->pixelFor(dc, b, dc.textColor) : b.pixelOf(dc.textColor);
    const uint32_t paper = _era ? _era->pixelFor(dc, b, dc.backColor) : b.pixelOf(dc.backColor);
    for (int y = 0; y < glyphs.h; ++y) {
        const int ty = y0 + y;
        if (ty < clip[1] || ty >= clip[3])
            continue;
        for (int x = 0; x < glyphs.w; ++x) {
            const int tx = x0 + x;
            if (tx < clip[0] || tx >= clip[2])
                continue;
            const int coverage = glyphs.row(y)[x * 4 + 3];
            // Without smoothing, a pixel is ink if the outline covers
            // half of it or more.
            const bool set = smooth ? coverage == 255 : coverage >= 128;
            if (!set && dc.backMode == kTransparent && (!smooth || coverage == 0))
                continue;
            const uint32_t at = b.memory + uint32_t(ty * b.pitch + tx * b.bits / 8);
            if (!c.valid(at, uint32_t(std::max(1, b.bits / 8))))
                continue;
            if (set || !smooth || coverage == 0) {
                writePixel(c, b, tx, ty, set ? ink : paper);
                continue;
            }
            // An edge: the text's colour over what's under it, by how
            // much of the pixel the outline covers.
            const uint32_t under = dc.backMode == kTransparent ? b.colorOf(readPixel(c, b, tx, ty)) : dc.backColor;
            uint32_t mixed = 0;
            for (int shift = 0; shift < 24; shift += 8) {
                const int from = int(under >> shift & 255);
                const int to = int(dc.textColor >> shift & 255);
                const int step = (to - from) * coverage;
                mixed |= uint32_t(from + (step + (step < 0 ? -127 : 127)) / 255) << shift;
            }
            writePixel(c, b, tx, ty, _era ? _era->pixelFor(dc, b, mixed) : b.pixelOf(mixed));
        }
    }
}

uint32_t Win32Process::extTextOut(Cpu &c, const std::string &text, bool utf8) {
    constexpr std::array<int, 4> kAnywhere = {0, 0, 1 << 30, 1 << 30};
    DeviceContext &dc = deviceContext(c.arg(0));
    const uint32_t options = c.arg(3);
    std::array<int, 4> clip = kAnywhere;
    if (c.arg(4) && c.valid(c.arg(4), 16)) {
        std::array<int, 4> rect{};
        for (uint32_t i = 0; i < 4; ++i)
            rect[i] = int32_t(c.read32(c.arg(4) + 4 * i));
        if (_era)
            rect = {EraGdi::toX(dc, rect[0]), EraGdi::toY(dc, rect[1]), EraGdi::toX(dc, rect[2]),
                    EraGdi::toY(dc, rect[3])};
        if ((options & 0x2) && dc.target) {
            const GdiBitmap &b = *dc.target;
            const uint32_t paper = _era ? _era->pixelFor(dc, b, dc.backColor) : b.pixelOf(dc.backColor);
            const Rect area = _era ? EraGdi::area(dc) : Rect(0, 0, b.width, b.height);
            for (int y = std::max(rect[1], area.top); y < std::min(rect[3], area.bottom); ++y)
                for (int x = std::max(rect[0], area.left); x < std::min(rect[2], area.right); ++x)
                    writePixel(c, b, x, y, paper);
        }
        if (options & 0x4)
            clip = rect;
    }
    drawGdiText(c, dc, int32_t(c.arg(1)), int32_t(c.arg(2)), text, utf8, clip);
    if (_era)
        drawnOn(c.arg(0));
    return 1u;
}

void Win32Process::addGdiStandIns() {
    const char *g = "GDI32.dll";

    // CreateFontA(height, width, escapement, orientation, weight, italic,
    // underline, strike out, charset, precision, clip precision, quality,
    // pitch and family, face): a negative height is the characters', a
    // positive one the cell's; 0 is a default.
    stdcall(g, "CreateFontA", 14, [this](Cpu &c) {
        const int32_t h = int32_t(c.arg(0));
        GdiFont f;
        f.height = h == 0 ? 16 : h < 0 ? -h * 5 / 4 : h;
        f.requested = h;
        f.weight = int(c.arg(4));
        f.quality = uint8_t(c.arg(11));
        f.face = c.arg(13) ? c.string(c.arg(13)) : std::string();
        const uint32_t handle = _nextGdiObject++;
        _fonts[handle] = f;
        return handle;
    });
    // SelectObject(dc, object): fonts are kept; the font selected before is
    // returned. A bitmap goes into a memory device context only, which then
    // draws into it; the one before is returned (0 for any other context).
    // Other objects are taken and the same handed back.
    stdcall(g, "SelectObject", 2, [this](Cpu &c) {
        DeviceContext &dc = deviceContext(c.arg(0));
        const uint32_t object = c.arg(1);
        if (_fonts.count(object)) {
            const uint32_t was = dc.font;
            dc.font = object;
            return was ? was : object;
        }
        auto bitmap = _bitmaps.find(object);
        if (bitmap != _bitmaps.end() || object == kDefaultBitmap) {
            if (!dc.memory)
                return 0u;
            const uint32_t was = dc.bitmap ? dc.bitmap : kDefaultBitmap;
            dc.bitmap = object == kDefaultBitmap ? 0 : object;
            if (bitmap != _bitmaps.end())
                dc.target = bitmap->second.bitmap;
            else
                dc.target.reset();
            return was;
        }
        if (isBrush(object)) {
            const uint32_t was = dc.brush ? dc.brush : kWhiteBrush;
            dc.brush = object;
            return was;
        }
        if (_era && (this->object<Pen>(object) || (object >= kWhitePen && object <= kNullPen))) {
            const uint32_t was = dc.pen ? dc.pen : kBlackPen;
            dc.pen = object;
            return was;
        }
        return object;
    });
    const uint32_t deleteBrushOrPen = provided(g, "DeleteObject");
    stdcall(g, "DeleteObject", 1, [this, deleteBrushOrPen](Cpu &c) {
        const uint32_t object = c.arg(0);
        _fonts.erase(object);
        _palettes.erase(object);
        _regions.erase(object);
        if (auto it = _bitmaps.find(object); it != _bitmaps.end()) {
            if (it->second.block)
                _arena->free(it->second.block);
            _bitmaps.erase(it);
        } else if (deleteBrushOrPen && _handles.contains(object)) {
            uint32_t ignored = 0;
            if (Error error = c.call(deleteBrushOrPen, {object}, ignored))
                c.abort(error.message);
        }
        return 1u;
    });
    stdcall(g, "SetTextColor", 2, [this](Cpu &c) {
        DeviceContext &dc = deviceContext(c.arg(0));
        return std::exchange(dc.textColor, c.arg(1) & 0xffffff);
    });
    stdcall(g, "SetBkColor", 2, [this](Cpu &c) {
        DeviceContext &dc = deviceContext(c.arg(0));
        return std::exchange(dc.backColor, c.arg(1) & 0xffffff);
    });
    stdcall(g, "SetBkMode", 2, [this](Cpu &c) {
        DeviceContext &dc = deviceContext(c.arg(0));
        return std::exchange(dc.backMode, c.arg(1));
    });
    stdcall(g, "GdiFlush", 0, [](Cpu &) { return 1u; });

    // GetTextExtentPoint32A and GetTextExtentPointA(dc, text, count, SIZE*)
    auto extent = [this](Cpu &c) {
        const uint32_t count = std::min(c.arg(2), 4096u);
        if (!c.valid(c.arg(3), 8) || (count && !c.valid(c.arg(1), count)))
            return 0u;
        const auto *chars = reinterpret_cast<const char *>(c.memory().data() + c.arg(1));
        const TextSize size = textSize(deviceContext(c.arg(0)), {count ? chars : "", count});
        c.write32(c.arg(3), uint32_t(size.width));
        c.write32(c.arg(3) + 4, uint32_t(size.height));
        return 1u;
    };
    stdcall(g, "GetTextExtentPoint32A", 4, extent);
    stdcall(g, "GetTextExtentPointA", 4, extent);
    constexpr std::array<int, 4> kAnywhere = {0, 0, 1 << 30, 1 << 30};
    // TextOutA(dc, x, y, text, count)
    stdcall(g, "TextOutA", 5, [this, kAnywhere](Cpu &c) {
        drawGdiText(c, deviceContext(c.arg(0)), int32_t(c.arg(1)), int32_t(c.arg(2)), guestText(c, c.arg(3), c.arg(4)),
                    false, kAnywhere);
        if (_era)
            drawnOn(c.arg(0));
        return 1u;
    });
    // ExtTextOutA(dc, x, y, options, RECT*, text, count, spacing): the
    // rectangle filled with the background colour first (ETO_OPAQUE, 2),
    // and the text clipped to it if asked (ETO_CLIPPED, 4).
    stdcall(g, "ExtTextOutA", 8, [this](Cpu &c) { return extTextOut(c, guestText(c, c.arg(5), c.arg(6)), false); });

    // Memory device contexts, and bitmaps.

    auto paletteOf = [this](uint32_t dc) -> const std::vector<uint32_t> * {
        auto it = _deviceContexts.find(dc);
        if (it == _deviceContexts.end())
            return nullptr;
        auto p = _palettes.find(it->second.palette);
        return p == _palettes.end() ? nullptr : &p->second;
    };
    // The colours a device context's new 8-bit bitmap takes: its palette's,
    // else those of what it draws into, else greys.
    auto deviceColors = [this, paletteOf](uint32_t dc) {
        std::vector<uint32_t> colors(256);
        const DeviceContext &d = deviceContext(dc);
        for (uint32_t i = 0; i < 256; ++i)
            colors[i] = i | i << 8 | i << 16;
        if (const std::vector<uint32_t> *palette = paletteOf(dc)) {
            for (size_t i = 0; i < colors.size() && i < palette->size(); ++i)
                colors[i] = (*palette)[i] & 0xffffff;
        } else if (d.target && d.target->bits == 8 && d.target->colorOf) {
            for (uint32_t i = 0; i < 256; ++i)
                colors[i] = d.target->colorOf(i);
        }
        return colors;
    };
    // A DIB's colour table, after its header: RGBQUADs (blue, green, red),
    // or with DIB_PAL_COLORS 16-bit indices into the context's palette.
    auto dibColors = [paletteOf](Cpu &c, uint32_t info, const DibHeader &h, uint32_t usage, uint32_t dc) {
        std::vector<uint32_t> colors;
        if (h.bits > 8)
            return colors;
        const uint32_t most = 1u << h.bits;
        const uint32_t count = h.colorsUsed && h.colorsUsed < most ? h.colorsUsed : most;
        const uint32_t table = info + h.size;
        const std::vector<uint32_t> *palette = paletteOf(dc);
        for (uint32_t i = 0; i < count; ++i) {
            if (usage == kDibPalColors) {
                const uint32_t index = c.read16(table + 2 * i);
                colors.push_back(palette && index < palette->size() ? (*palette)[index] & 0xffffff : 0);
            } else {
                const uint32_t q = c.read32(table + 4 * i);
                colors.push_back((q >> 16 & 0xff) | (q & 0xff00) | (q & 0xff) << 16);
            }
        }
        return colors;
    };
    auto keep = [this](GdiBitmapObject o) {
        const uint32_t handle = _nextGdiObject++;
        _bitmaps[handle] = std::move(o);
        return handle;
    };

    // CreateCompatibleDC(dc): a memory device context, drawing into the
    // bitmap selected into it.
    stdcall(g, "CreateCompatibleDC", 1, [this](Cpu &) {
        const uint32_t dc = _nextGdiObject++;
        _deviceContexts[dc].memory = true;
        return dc;
    });
    stdcall(g, "DeleteDC", 1, [this](Cpu &c) { return _deviceContexts.erase(c.arg(0)) ? 1u : 0u; });
    // CreateCompatibleBitmap(dc, width, height): of the depth and colours
    // of what the context draws into, else of the desktop's depth (where
    // Windows would make a memory context's monochrome, after the bitmap it
    // starts with); 16 bits are 5-6-5.
    stdcall(g, "CreateCompatibleBitmap", 3, [this, deviceColors, keep](Cpu &c) {
        const DeviceContext &dc = deviceContext(c.arg(0));
        const int width = std::max(1, int(int32_t(c.arg(1))));
        const int height = std::max(1, int(int32_t(c.arg(2))));
        int bits = dc.target ? dc.target->bits : screenBits;
        if (_era && dc.memory && !dc.target)
            bits = 1; // as the bitmap Windows starts such a context with
        else if (bits != 8 && bits != 16 && bits != 24 && !(_era && bits < 8))
            bits = 32;
        if (int64_t(strideOf(width, bits)) * height > kLargestBitmap)
            return 0u;
        const std::array<uint32_t, 3> masks = bits == 16 ? std::array<uint32_t, 3>{0xf800, 0x07e0, 0x001f}
                                                         : std::array<uint32_t, 3>{0xff0000, 0xff00, 0xff};
        GdiBitmapObject o = makeBitmap(width, height, bits, false, masks,
                                       bits == 1 ? std::vector<uint32_t>{0, 0xffffff} : deviceColors(c.arg(0)));
        if (!o.block)
            return 0u;
        if (bits == 1)
            o.bitmap.monochrome = true;
        else if (bits == 8 && _era && _era->palettized() && (!dc.target || dc.target->system))
            _era->shareColors(o);
        if (bits > 8 && dc.target && dc.target->pixelOf && dc.target->colorOf) {
            o.bitmap.pixelOf = dc.target->pixelOf;
            o.bitmap.colorOf = dc.target->colorOf;
        }
        return keep(std::move(o));
    });
    // CreateDIBSection(dc, info, usage, bits, section, offset): a DIB of 8,
    // 16, 24 or 32 bits, BI_RGB or BI_BITFIELDS, in memory of its own, its
    // address written to `bits`. A file mapping given is ignored: the
    // pixels aren't shared with it.
    stdcall(g, "CreateDIBSection", 6, [this, dibColors, keep](Cpu &c) {
        const uint32_t info = c.arg(1);
        const uint32_t bitsOut = c.arg(3);
        if (bitsOut)
            c.write32(bitsOut, 0);
        if (!c.valid(info, 40))
            return 0u;
        const DibHeader h = readDibHeader(c, info);
        const int height = std::abs(h.height);
        if (!supportedDib(h, _era != nullptr) || int64_t(strideOf(h.width, h.bits)) * height > kLargestBitmap)
            return 0u;
        GdiBitmapObject o = makeBitmap(h.width, height, h.bits, h.height > 0, dibMasks(c, info, h),
                                       dibColors(c, info, h, c.arg(2), c.arg(0)));
        if (!o.block)
            return 0u;
        o.dibSection = true;
        if (bitsOut)
            c.write32(bitsOut, o.block);
        return keep(std::move(o));
    });
    // GetDIBits(dc, bitmap, first, lines, bits, info, usage): with no
    // `bits`, the bitmap's own format (if the header's bit count is 0) or
    // the image's size and colour table; else its scan lines from `first`
    // (the bottom one first, for a bottom-up DIB) in the header's format.
    // 8 bits only from an 8-bit bitmap: colours aren't reduced to a table.
    stdcall(g, "GetDIBits", 7, [this](Cpu &c) {
        auto it = _bitmaps.find(c.arg(1));
        const uint32_t info = c.arg(5);
        const uint32_t out = c.arg(4);
        if (it == _bitmaps.end() || !c.valid(info, 52))
            return 0u;
        const GdiBitmap &b = it->second.bitmap;
        DibHeader h = readDibHeader(c, info);
        auto writeTable = [&] {
            if (b.bits != 8 || h.bits != 8 || !b.colorOf)
                return;
            for (uint32_t i = 0; i < 256; ++i) {
                if (c.arg(6) == kDibPalColors) {
                    c.write16(info + h.size + 2 * i, uint16_t(i));
                } else {
                    const uint32_t ref = b.colorOf(i);
                    c.write32(info + h.size + 4 * i, (ref >> 16 & 0xff) | (ref & 0xff00) | (ref & 0xff) << 16);
                }
            }
        };
        if (!out && h.bits == 0) {
            const std::array<uint32_t, 3> masks = {b.pixelOf(0xff), b.pixelOf(0xff00), b.pixelOf(0xff0000)};
            const bool fields = (b.bits == 16 && masks != std::array<uint32_t, 3>{0x7c00, 0x03e0, 0x001f}) ||
                                (b.bits == 32 && masks != std::array<uint32_t, 3>{0xff0000, 0xff00, 0xff});
            c.write32(info + 4, uint32_t(b.width));
            c.write32(info + 8, uint32_t(b.height));
            c.write16(info + 12, 1);
            c.write16(info + 14, uint16_t(b.bits));
            c.write32(info + 16, fields ? kBiBitFields : kBiRgb);
            c.write32(info + 20, uint32_t(strideOf(b.width, b.bits) * b.height));
            c.write32(info + 32, 0);
            if (fields)
                for (uint32_t i = 0; i < 3; ++i)
                    c.write32(info + 40 + 4 * i, masks[i]);
            return 1u;
        }
        h.width = b.width;
        if (!supportedDib(h, false) || (h.bits == 8 && b.bits != 8))
            return 0u;
        if (!out) {
            c.write32(info + 20, uint32_t(strideOf(b.width, h.bits) * b.height));
            writeTable();
            return 1u;
        }
        const std::array<uint32_t, 3> masks = dibMasks(c, info, h);
        const uint32_t stride = uint32_t(strideOf(b.width, h.bits));
        const uint32_t bytes = uint32_t(h.bits / 8);
        uint32_t copied = 0;
        for (; copied < c.arg(3); ++copied) {
            const uint32_t scan = c.arg(2) + copied;
            const uint32_t row = out + copied * stride;
            if (scan >= uint32_t(b.height) || !c.valid(row, stride))
                break;
            const int y = h.height > 0 ? b.height - 1 - int(scan) : int(scan);
            for (int x = 0; x < b.width; ++x) {
                uint32_t v = readPixel(c, b, x, y);
                if (h.bits != 8)
                    v = pack(masks, b.colorOf ? b.colorOf(v) : v);
                for (uint32_t i = 0; i < bytes; ++i)
                    c.write8(row + uint32_t(x) * bytes + i, uint8_t(v >> (8 * i)));
            }
        }
        writeTable();
        return copied;
    });

    // Blits. Scaling takes the nearest pixel, as COLORONCOLOR does, whatever
    // the stretch mode; raster operations that use a brush's pattern fail.

    // What a device context draws into, to read from: a window's own
    // surface for a window's.
    auto sourceOf = [this](uint32_t dc) -> const GdiBitmap * {
        if (dc == kWindowDeviceContexts && desktopPixels) {
            std::vector<uint32_t> pixels;
            int width = 0;
            int height = 0;
            if (!desktopPixels(pixels, width, height) || width <= 0 || height <= 0 ||
                pixels.size() < size_t(width) * size_t(height))
                return nullptr;
            if (_desktopSurface.bitmap.width != width || _desktopSurface.bitmap.height != height) {
                if (_desktopSurface.block)
                    _arena->free(_desktopSurface.block);
                _desktopSurface = makeBitmap(width, height, 32, false, {0xff0000, 0xff00, 0xff}, {});
            }
            std::memcpy(_cpu.memory().data() + _desktopSurface.bitmap.memory, pixels.data(),
                        size_t(width) * size_t(height) * 4);
            return &_desktopSurface.bitmap;
        }
        if (!_deviceContexts.count(dc) && (dc <= kWindowDeviceContexts || dc > kWindowDeviceContexts + 0xffff))
            return nullptr;
        const DeviceContext &d = deviceContext(dc);
        return d.target ? &*d.target : nullptr;
    };
    // Where a blit goes and comes from, its source context the argument
    // `source` with the place after it; origins and the rest of the context
    // count only for useEraGdi()'s drawing.
    struct BlitPlaces {
        int x;
        int y;
        int fromX;
        int fromY;
        BlitOptions options;
    };
    auto placesFor = [this](Cpu &c, int source) {
        BlitPlaces at{int32_t(c.arg(1)), int32_t(c.arg(2)), int32_t(c.arg(source + 1)), int32_t(c.arg(source + 2)), {}};
        if (_era) {
            const DeviceContext &to = deviceContext(c.arg(0));
            const auto found = _deviceContexts.find(c.arg(source));
            const DeviceContext *from = found == _deviceContexts.end() ? nullptr : &found->second;
            at.x = EraGdi::toX(to, at.x);
            at.y = EraGdi::toY(to, at.y);
            if (from) {
                at.fromX = EraGdi::toX(*from, at.fromX);
                at.fromY = EraGdi::toY(*from, at.fromY);
            }
            at.options = _era->optionsFor(to, from);
        }
        return at;
    };
    // BitBlt(dc, x, y, width, height, source dc, source x, source y, rop)
    stdcall(g, "BitBlt", 9, [this, sourceOf, placesFor](Cpu &c) {
        const DeviceContext &dc = deviceContext(c.arg(0));
        const uint32_t rop = c.arg(8);
        if (!dc.target)
            return usesPattern(uint8_t(rop >> 16)) && !_era ? 0u : 1u;
        const int w = int32_t(c.arg(3));
        const int h = int32_t(c.arg(4));
        const BlitPlaces at = placesFor(c, 5);
        if (!blit(c, *dc.target, at.x, at.y, w, h, sourceOf(c.arg(5)), at.fromX, at.fromY, w, h, rop, at.options))
            return 0u;
        drawnOn(c.arg(0));
        return 1u;
    });
    // StretchBlt(dc, x, y, width, height, source dc, x, y, width, height, rop)
    stdcall(g, "StretchBlt", 11, [this, sourceOf, placesFor](Cpu &c) {
        const DeviceContext &dc = deviceContext(c.arg(0));
        const uint32_t rop = c.arg(10);
        if (!dc.target)
            return usesPattern(uint8_t(rop >> 16)) && !_era ? 0u : 1u;
        const BlitPlaces at = placesFor(c, 5);
        if (!blit(c, *dc.target, at.x, at.y, int32_t(c.arg(3)), int32_t(c.arg(4)), sourceOf(c.arg(5)), at.fromX,
                  at.fromY, int32_t(c.arg(8)), int32_t(c.arg(9)), rop, at.options))
            return 0u;
        drawnOn(c.arg(0));
        return 1u;
    });
    // StretchDIBits(dc, x, y, width, height, source x, y, width, height,
    // bits, info, usage, rop): the scan lines copied. A bottom-up DIB's
    // source rectangle is measured from its lower left corner.
    stdcall(g, "StretchDIBits", 13, [this, dibColors](Cpu &c) {
        const uint32_t pixels = c.arg(9);
        const uint32_t info = c.arg(10);
        if (!c.valid(info, 40))
            return 0u;
        const DibHeader h = readDibHeader(c, info);
        const int height = std::abs(h.height);
        if (!supportedDib(h, _era != nullptr) || !c.valid(pixels, uint32_t(strideOf(h.width, h.bits) * height)))
            return 0u;
        const GdiBitmapObject source = makeBitmap(h.width, height, h.bits, h.height > 0, dibMasks(c, info, h),
                                                  dibColors(c, info, h, c.arg(11), c.arg(0)), pixels);
        int sy = int32_t(c.arg(6));
        const int sh = int32_t(c.arg(8));
        if (h.height > 0)
            sy = height - sy - sh;
        const DeviceContext &dc = deviceContext(c.arg(0));
        if (dc.target) {
            BlitOptions options;
            if (_era) {
                options = _era->optionsFor(dc, nullptr);
                if (c.arg(11) == kDibPalColors && dc.target->system)
                    options.convert = _era->paletteSlots(c, dc, info, h);
            }
            const int x = _era ? EraGdi::toX(dc, int32_t(c.arg(1))) : int32_t(c.arg(1));
            const int y = _era ? EraGdi::toY(dc, int32_t(c.arg(2))) : int32_t(c.arg(2));
            if (!blit(c, *dc.target, x, y, int32_t(c.arg(3)), int32_t(c.arg(4)), &source.bitmap, int32_t(c.arg(5)), sy,
                      int32_t(c.arg(7)), sh, c.arg(12), options))
                return 0u;
            drawnOn(c.arg(0));
        } else if (!_era && usesPattern(uint8_t(c.arg(12) >> 16))) {
            return 0u;
        }
        return uint32_t(std::abs(sh));
    });
    // SetStretchBltMode(dc, mode): kept, the mode before returned; 0 for
    // one that isn't BLACKONWHITE (1) to HALFTONE (4).
    stdcall(g, "SetStretchBltMode", 2, [this](Cpu &c) {
        if (c.arg(1) < 1 || c.arg(1) > 4)
            return 0u;
        return std::exchange(deviceContext(c.arg(0)).stretchMode, c.arg(1));
    });

    // Palettes.

    // CreatePalette(LOGPALETTE: version, count, then PALETTEENTRYs)
    stdcall(g, "CreatePalette", 1, [this](Cpu &c) {
        const uint32_t p = c.arg(0);
        const uint32_t count = c.read16(p + 2);
        if (!count || !c.valid(p, 4 + 4 * count))
            return 0u;
        std::vector<uint32_t> entries(count);
        for (uint32_t i = 0; i < count; ++i)
            entries[i] = c.read32(p + 4 + 4 * i);
        const uint32_t handle = _nextGdiObject++;
        _palettes[handle] = std::move(entries);
        return handle;
    });
    // SelectPalette(dc, palette, background): the palette before.
    stdcall(g, "SelectPalette", 3, [this](Cpu &c) {
        const uint32_t palette = c.arg(1);
        if (palette != kDefaultPalette && !_palettes.count(palette))
            return 0u;
        DeviceContext &dc = deviceContext(c.arg(0));
        const uint32_t was = dc.palette ? dc.palette : kDefaultPalette;
        dc.palette = palette == kDefaultPalette ? 0 : palette;
        return was;
    });
    // RealizePalette(dc): the entries mapped into the system's palette, all
    // of them on a desktop with a palette, none on one without.
    stdcall(g, "RealizePalette", 1, [this, paletteOf](Cpu &c) {
        const std::vector<uint32_t> *palette = paletteOf(c.arg(0));
        if (screenBits > 8 || !palette)
            return 0u;
        _systemPalette = *palette;
        _realizedPalette = deviceContext(c.arg(0)).palette;
        return uint32_t(palette->size());
    });
    // GetNearestPaletteIndex(palette, colour)
    stdcall(g, "GetNearestPaletteIndex", 2, [this](Cpu &c) {
        auto it = _palettes.find(c.arg(0));
        return it == _palettes.end() ? kClrInvalid : nearest(it->second, c.arg(1));
    });
    // GetSystemPaletteUse(dc): SYSPAL_STATIC, Windows' twenty colours kept;
    // SYSPAL_ERROR on a desktop without a palette.
    stdcall(g, "GetSystemPaletteUse", 1, [this](Cpu &) { return screenBits <= 8 ? 1u : 0u; });
    // AnimatePalette(palette, first, count, entries): only the entries made
    // PC_RESERVED change.
    stdcall(g, "AnimatePalette", 4, [this](Cpu &c) {
        auto it = _palettes.find(c.arg(0));
        if (it == _palettes.end())
            return 0u;
        std::vector<uint32_t> &entries = it->second;
        for (uint32_t i = 0; i < c.arg(2) && c.arg(1) + i < entries.size(); ++i)
            if (entries[c.arg(1) + i] >> 24 & kPcReserved)
                entries[c.arg(1) + i] = c.read32(c.arg(3) + 4 * i);
        // One that's been realized changes on the screen at once.
        if (c.arg(0) == _realizedPalette)
            _systemPalette = entries;
        return 1u;
    });
    // GetPaletteEntries(palette, first, count, out), SetPaletteEntries of
    // the same: the entries copied, or with no `out` how many it has. Those
    // set are on the screen once the palette's realized again.
    stdcall(g, "GetPaletteEntries", 4, [this](Cpu &c) {
        const auto it = _palettes.find(c.arg(0));
        if (it == _palettes.end())
            return 0u;
        if (!c.arg(3))
            return uint32_t(it->second.size());
        uint32_t n = 0;
        for (; n < c.arg(2) && uint64_t(c.arg(1)) + n < it->second.size() && c.valid(c.arg(3) + 4 * n, 4); ++n)
            c.write32(c.arg(3) + 4 * n, it->second[c.arg(1) + n]);
        return n;
    });
    stdcall(g, "SetPaletteEntries", 4, [this](Cpu &c) {
        const auto it = _palettes.find(c.arg(0));
        uint32_t n = 0;
        if (it != _palettes.end())
            for (; n < c.arg(2) && uint64_t(c.arg(1)) + n < it->second.size() && c.valid(c.arg(3) + 4 * n, 4); ++n)
                it->second[c.arg(1) + n] = c.read32(c.arg(3) + 4 * n);
        return n;
    });
    // GetDIBColorTable(dc, first, count, RGBQUADs): SetDIBColorTable's reverse.
    stdcall(g, "GetDIBColorTable", 4, [this](Cpu &c) {
        const auto dc = _deviceContexts.find(c.arg(0));
        const auto it = dc == _deviceContexts.end() ? _bitmaps.end() : _bitmaps.find(dc->second.bitmap);
        if (it == _bitmaps.end() || !it->second.dibSection || !it->second.colors || it->second.bitmap.bits != 8)
            return 0u;
        const std::vector<uint32_t> &colors = *it->second.colors;
        uint32_t n = 0;
        for (; n < c.arg(2) && uint64_t(c.arg(1)) + n < colors.size() && c.valid(c.arg(3) + 4 * n, 4); ++n) {
            const uint32_t ref = colors[c.arg(1) + n];
            c.write32(c.arg(3) + 4 * n, (ref >> 16 & 0xff) | (ref & 0xff00) | (ref & 0xff) << 16);
        }
        return n;
    });
    // CreatePatternBrush(bitmap); CreateDIBPatternBrushPt(packed DIB,
    // usage), its colours only RGBQUADs (DIB_RGB_COLORS).
    stdcall(g, "CreatePatternBrush", 1, [this](Cpu &c) {
        const auto it = _bitmaps.find(c.arg(0));
        return it == _bitmaps.end() ? 0u : patternBrush(it->second.bitmap);
    });
    stdcall(g, "CreateDIBPatternBrushPt", 2, [this, dibColors](Cpu &c) {
        const uint32_t info = c.arg(0);
        if (!c.valid(info, 40) || c.arg(1) != 0)
            return 0u;
        const DibHeader h = readDibHeader(c, info);
        const int height = std::abs(h.height);
        if (!supportedDib(h, false))
            return 0u;
        const std::vector<uint32_t> colors = dibColors(c, info, h, 0, 0);
        const uint32_t masks = c.read32(info + 16) == kBiBitFields && h.size == 40 ? 12 : 0;
        const uint32_t pixels = info + h.size + 4 * uint32_t(colors.size()) + masks;
        if (!c.valid(pixels, uint32_t(strideOf(h.width, h.bits) * height)))
            return 0u;
        return patternBrush(
            makeBitmap(h.width, height, h.bits, h.height > 0, dibMasks(c, info, h), colors, pixels).bitmap);
    });
    // SetDIBColorTable(dc, first, count, RGBQUADs): the colours of the
    // 8-bit DIB section selected into the context; the entries set.
    stdcall(g, "SetDIBColorTable", 4, [this](Cpu &c) {
        auto dc = _deviceContexts.find(c.arg(0));
        if (dc == _deviceContexts.end())
            return 0u;
        auto it = _bitmaps.find(dc->second.bitmap);
        if (it == _bitmaps.end() || !it->second.dibSection || !it->second.colors)
            return 0u;
        std::vector<uint32_t> &colors = *it->second.colors;
        uint32_t n = 0;
        for (; n < c.arg(2) && c.arg(1) + n < colors.size(); ++n) {
            const uint32_t q = c.read32(c.arg(3) + 4 * n);
            colors[c.arg(1) + n] = (q >> 16 & 0xff) | (q & 0xff00) | (q & 0xff) << 16;
        }
        return n;
    });

    // The batch is always drawn at once; the limit is kept to be given back.
    stdcall(g, "GdiSetBatchLimit", 1,
            [limit = uint32_t(20)](Cpu &c) mutable { return std::exchange(limit, c.arg(0) ? c.arg(0) : 20u); });
    // SetTextAlign(dc, TA_ flags): kept and given back; text is drawn from
    // its top left whatever they say.
    stdcall(g, "SetTextAlign", 2,
            [this](Cpu &c) { return std::exchange(deviceContext(c.arg(0)).textAlign, c.arg(1)); });
    // SetWindowOrgEx(dc, x, y, POINT* before): the logical point at the
    // bitmap's top left, which FillRect and PatBlt draw by; blits and text
    // don't yet.
    stdcall(g, "SetWindowOrgEx", 4, [this](Cpu &c) {
        DeviceContext &dc = deviceContext(c.arg(0));
        if (c.arg(3) && c.valid(c.arg(3), 8)) {
            c.write32(c.arg(3), uint32_t(dc.originX));
            c.write32(c.arg(3) + 4, uint32_t(dc.originY));
        }
        dc.originX = int32_t(c.arg(1));
        dc.originY = int32_t(c.arg(2));
        return 1u;
    });

    // Regions are rectangles only (CreateRectRgn's). A context's clipping
    // rectangle bounds FillRect and PatBlt; blits and text aren't clipped
    // by it yet.
    stdcall(g, "CreateRectRgn", 4, [this](Cpu &c) {
        const uint32_t handle = _nextGdiObject++;
        _regions[handle] = {int32_t(c.arg(0)), int32_t(c.arg(1)), int32_t(c.arg(2)), int32_t(c.arg(3))};
        return handle;
    });
    // SelectClipRgn(dc, region): a copy of the region becomes the
    // context's clipping rectangle (none for 0); NULLREGION (1) if it's
    // empty, else SIMPLEREGION (2); ERROR (0) for what isn't a region.
    stdcall(g, "SelectClipRgn", 2, [this](Cpu &c) {
        DeviceContext &dc = deviceContext(c.arg(0));
        if (!c.arg(1)) {
            dc.clip.reset();
            return 2u;
        }
        const auto it = _regions.find(c.arg(1));
        if (it == _regions.end())
            return 0u;
        dc.clip = it->second;
        return it->second[0] >= it->second[2] || it->second[1] >= it->second[3] ? 1u : 2u;
    });

    // PatBlt(dc, x, y, width, height, rop) with the context's brush:
    // PATCOPY, PATINVERT on a solid colour as a copy of its inverse when
    // it's white or black, DSTINVERT, BLACKNESS, WHITENESS. Others fail.
    stdcall(g, "PatBlt", 6, [this](Cpu &c) {
        const int x = int32_t(c.arg(1));
        const int y = int32_t(c.arg(2));
        const int right = x + int32_t(c.arg(3));
        const int bottom = y + int32_t(c.arg(4));
        const int left = std::min(x, right);
        const int top = std::min(y, bottom);
        const int r = std::max(x, right);
        const int b = std::max(y, bottom);
        const uint32_t dc = c.arg(0);
        switch (c.arg(5)) {
        case 0xf00021: { // PATCOPY
            const uint32_t brush = deviceContext(dc).brush;
            if (const auto pattern = object<PatternBrush>(brush))
                return fillRect(c, dc, left, top, r, b, std::nullopt, &*pattern) ? 1u : 0u;
            const auto color = brushColor(brush, false);
            return !color || fillRect(c, dc, left, top, r, b, color) ? 1u : 0u;
        }
        case 0x5a0049: { // PATINVERT
            const auto color = brushColor(deviceContext(dc).brush, false);
            if (!color || *color == 0)
                return 1u;
            return *color == 0xffffff && fillRect(c, dc, left, top, r, b, std::nullopt) ? 1u : 0u;
        }
        case 0x550009: // DSTINVERT
            return fillRect(c, dc, left, top, r, b, std::nullopt) ? 1u : 0u;
        case 0x000042: // BLACKNESS
            return fillRect(c, dc, left, top, r, b, 0u) ? 1u : 0u;
        case 0xff0062: // WHITENESS
            return fillRect(c, dc, left, top, r, b, 0xffffffu) ? 1u : 0u;
        default:
            return 0u;
        }
    });
    // FillRect(dc, RECT*, brush): the brush a handle or a system colour's
    // index + 1. USER32's, drawing as GDI does.
    stdcall("USER32.dll", "FillRect", 3, [this](Cpu &c) {
        const uint32_t rect = c.arg(1);
        const auto color = brushColor(c.arg(2), true);
        const auto pattern = object<PatternBrush>(c.arg(2));
        if (!c.valid(rect, 16) || (!color && !pattern))
            return 0u;
        return fillRect(c, c.arg(0), int32_t(c.read32(rect)), int32_t(c.read32(rect + 4)), int32_t(c.read32(rect + 8)),
                        int32_t(c.read32(rect + 12)), color, pattern ? &*pattern : nullptr)
                   ? 1u
                   : 0u;
    });

    // GetObjectA(object, size, buffer): a bitmap's BITMAP (a DIB section's
    // DIBSECTION, if there's room), a palette's count of entries, a font's
    // LOGFONTA, a brush's LOGBRUSH, a pen's LOGPEN; the bytes written, or
    // with no buffer the bytes it would take. 0 for anything else.
    stdcall(g, "GetObjectA", 3, [this](Cpu &c) {
        const uint32_t handle = c.arg(0);
        const uint32_t size = c.arg(1);
        const uint32_t out = c.arg(2);
        std::vector<uint8_t> bytes;
        auto put16 = [&](uint32_t v) {
            bytes.push_back(uint8_t(v));
            bytes.push_back(uint8_t(v >> 8));
        };
        auto put32 = [&](uint32_t v) {
            put16(v & 0xffff);
            put16(v >> 16);
        };
        if (const auto it = _bitmaps.find(handle); it != _bitmaps.end()) {
            const GdiBitmap &b = it->second.bitmap;
            const uint32_t stride = uint32_t(std::abs(b.pitch));
            put32(0); // bmType
            put32(uint32_t(b.width));
            put32(uint32_t(b.height));
            put32(it->second.dibSection ? stride : uint32_t((b.width * b.bits + 15) / 16 * 2));
            put16(1);
            put16(uint32_t(b.bits));
            put32(it->second.dibSection
                      ? (b.pitch < 0 ? b.memory + uint32_t(b.pitch) * uint32_t(b.height - 1) : b.memory)
                      : 0u);
            if (it->second.dibSection && (!out || size >= 84)) {
                put32(40); // BITMAPINFOHEADER
                put32(uint32_t(b.width));
                put32(uint32_t(b.pitch < 0 ? b.height : -b.height));
                put16(1);
                put16(uint32_t(b.bits));
                put32(0); // BI_RGB
                put32(stride * uint32_t(b.height));
                for (int i = 0; i < 4; ++i)
                    put32(0); // resolution, colours used and important
                for (int i = 0; i < 5; ++i)
                    put32(0); // bit fields, section, offset
            }
        } else if (const auto pal = _palettes.find(handle); pal != _palettes.end()) {
            put16(uint32_t(pal->second.size()));
        } else if (const auto font = _fonts.find(handle); font != _fonts.end()) {
            put32(uint32_t(-font->second.height * 4 / 5));
            for (int i = 0; i < 3; ++i)
                put32(0); // width, escapement, orientation
            put32(uint32_t(font->second.weight));
            for (int i = 0; i < 8; ++i)
                bytes.push_back(0); // italic to pitch and family
            std::string face = font->second.face.substr(0, 31);
            face.resize(32, '\0');
            bytes.insert(bytes.end(), face.begin(), face.end());
        } else if (const auto pattern = object<PatternBrush>(handle)) {
            put32(pattern->style);
            put32(pattern->color);
            put32(0);
        } else if (isBrush(handle)) {
            const auto color = brushColor(handle, false);
            put32(color ? 0u : 1u); // BS_SOLID, BS_NULL
            put32(color.value_or(0));
            put32(0);
        } else if (const auto pen = object<Pen>(handle)) {
            put32(pen->style);
            put32(pen->width);
            put32(0);
            put32(pen->color);
        } else {
            return 0u;
        }
        if (!out)
            return uint32_t(bytes.size());
        const uint32_t n = std::min(size, uint32_t(bytes.size()));
        if (!c.valid(out, n))
            return 0u;
        std::memcpy(c.memory().data() + out, bytes.data(), n);
        return n;
    });
}

} // namespace reluva::x86
