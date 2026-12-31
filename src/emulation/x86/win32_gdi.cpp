// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GDI32's device contexts, fonts and text, bitmaps, DIB sections, blits and
// palettes, as Microsoft's API documentation describes them. Text is drawn
// in Reluva's built-in bitmap font, scaled to the font's height: the shapes
// aren't the font's. Bitmaps are of 8, 16, 24 or 32 bits; a window's device
// context draws nowhere, and reads as black. What useEraGdi() adds is in
// win32_gdi_era.cpp.

#include "emulation/x86/win32.h"
#include "emulation/x86/win32_gdi_era.h"

#include "common/bytes.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

using namespace gdi;

namespace {

constexpr uint32_t kTransparent = 1; // SetBkMode's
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
            if (!distance)
                break;
        }
    }
    return best;
}

// Pixel `x` of a row of 1, 4, 8, 16, 24 or 32 bits.
RELUVA_FORCE_INLINE uint32_t loadPixel(const uint8_t *row, int bits, int x) {
    switch (bits) {
    case 8:
        return row[x];
    case 16:
        return readLE16(row + size_t(x) * 2);
    case 24:
        return readLE16(row + size_t(x) * 3) | uint32_t(row[size_t(x) * 3 + 2]) << 16;
    case 32:
        return readLE32(row + size_t(x) * 4);
    default:
        return uint32_t(row[x * bits / 8]) >> (8 - bits - x * bits % 8) & ((1u << bits) - 1);
    }
}

RELUVA_FORCE_INLINE void storePixel(uint8_t *row, int bits, int x, uint32_t v) {
    switch (bits) {
    case 8:
        row[x] = uint8_t(v);
        break;
    case 16:
        writeLE16(row + size_t(x) * 2, uint16_t(v));
        break;
    case 24:
        writeLE16(row + size_t(x) * 3, uint16_t(v));
        row[size_t(x) * 3 + 2] = uint8_t(v >> 16);
        break;
    case 32:
        writeLE32(row + size_t(x) * 4, v);
        break;
    default: {
        const int shift = 8 - bits - x * bits % 8;
        const uint32_t mask = ((1u << bits) - 1) << shift;
        uint8_t &byte = row[x * bits / 8];
        byte = uint8_t((byte & ~mask) | (v << shift & mask));
        break;
    }
    }
}

} // namespace

uint32_t gdi::readPixel(const Cpu &c, const Win32Process::GdiBitmap &b, int x, int y) {
    if (b.bits < 1)
        return 0;
    const uint32_t at = b.memory + uint32_t(y * b.pitch) + uint32_t(x * b.bits / 8);
    return c.valid(at, uint32_t(b.bits + 7) / 8) ? loadPixel(c.bytes() + at, b.bits, b.bits < 8 ? x % (8 / b.bits) : 0)
                                                 : 0;
}

void gdi::writePixel(Cpu &c, const Win32Process::GdiBitmap &b, int x, int y, uint32_t v) {
    const uint32_t at = b.memory + uint32_t(y * b.pitch) + uint32_t(x * b.bits / 8);
    const uint32_t bytes = uint32_t(b.bits + 7) / 8;
    if (b.bits > 0 && c.valid(at, bytes))
        storePixel(c.toWrite(at, bytes), b.bits, b.bits < 8 ? x % (8 / b.bits) : 0, v);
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
    const auto where = [op](int bit) { return op >> bit & 1 ? 0xffffffffu : 0u; };
    return (~source & ((~destination & where(0)) | (destination & where(1)))) |
           (source & ((~destination & where(2)) | (destination & where(3))));
}

// Where row `y` of a bitmap is in memory; 0 if any of it isn't there.
uint32_t rowOf(const Cpu &c, const Win32Process::GdiBitmap &b, int y) {
    const uint32_t at = b.memory + uint32_t(y * b.pitch);
    return b.width > 0 && c.valid(at, (uint64_t(b.width) * uint64_t(b.bits) + 7) / 8) ? at : 0;
}

// The colours converted last from one bitmap's values to another's, each by
// its value: all of an indexed bitmap's have a place of their own.
class Converted {
public:
    explicit Converted(size_t pixels) : _shift(pixels <= 4096 ? 24 : 20), _entries(size_t(1) << (32 - _shift)) {}
    template<typename Convert>
    uint32_t operator()(uint32_t v, const Convert &convert) {
        Entry &e = _entries[v < 256 ? v : v * 0x9e3779b1u >> _shift];
        if (!e.known || e.from != v)
            e = {v, convert(v), true};
        return e.to;
    }

private:
    struct Entry {
        uint32_t from = 0;
        uint32_t to = 0;
        bool known = false;
    };
    int _shift;
    std::vector<Entry> _entries;
};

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
    const int left = int(std::max<int64_t>({clip[0], 0, dx}));
    const int right = int(std::min<int64_t>({clip[2], to.width, int64_t(dx) + dw}));
    const int top = int(std::max<int64_t>({clip[1], 0, dy}));
    const int bottom = int(std::min<int64_t>({clip[3], to.height, int64_t(dy) + dh}));
    if (left >= right || top >= bottom)
        return true;
    const size_t columns = size_t(right - left);
    const size_t pixels = columns * size_t(bottom - top);
    // The source's column for each of the destination's; -1 outside it.
    std::vector<int> column(columns, -1);
    const bool sourced = from && from->bits > 0 && sw && sh && op != 0x00 && op != 0xff;
    bool inside = sourced;
    for (int tx = left; tx < right && sourced; ++tx) {
        const int64_t i = int64_t(tx) - dx;
        const int64_t x = sx + (flipX ? dw - 1 - i : i) * sw / dw;
        if (x >= 0 && x < from->width)
            column[size_t(tx - left)] = int(x);
        else
            inside = false;
    }
    // Copied as they are if the formats are the same. Of indexed ones that's
    // only quicker, and trying every value isn't worth it for a small copy.
    const bool indexed = sourced && from->bits <= 8 && !(from->system && to.system) && from->colorOf && to.pixelOf;
    const bool raw = sourced && !options.convert && (!indexed || pixels >= 16384) && sameFormat(*from, to);
    const bool converts = !raw && (options.convert || (sourced && from->colorOf && to.pixelOf));
    const auto convert = [&](uint32_t v) {
        return options.convert ? options.convert(v) : to.pixelOf(from->colorOf(v));
    };
    Converted converted(converts ? pixels : 0);
    const bool byteRows = raw && op == 0xcc && inside && sw == dw && !flipX && to.bits >= 8;
    // A bitmap copied onto itself is read whole before it's written.
    std::vector<uint8_t> before;
    const uint32_t rowBytes = sourced ? uint32_t((uint64_t(from->width) * uint64_t(from->bits) + 7) / 8) : 0;
    if (sourced && from->memory == to.memory) {
        before.resize(size_t(rowBytes) * size_t(std::max(from->height, 0)));
        for (int y = 0; y < from->height; ++y)
            if (const uint32_t at = rowOf(c, *from, y))
                std::memcpy(before.data() + size_t(y) * rowBytes, c.bytes() + at, rowBytes);
    }
    for (int ty = top; ty < bottom; ++ty) {
        const uint32_t at = rowOf(c, to, ty);
        if (!at)
            continue;
        uint8_t *const out = c.toWrite(at, uint32_t((uint64_t(to.width) * uint64_t(to.bits) + 7) / 8));
        const uint8_t *in = nullptr;
        const int64_t j = int64_t(ty) - dy;
        const int64_t y = sourced ? sy + (flipY ? dh - 1 - j : j) * sh / dh : -1;
        if (y >= 0 && y < from->height) {
            if (!before.empty())
                in = before.data() + size_t(y) * rowBytes;
            else if (const uint32_t row = rowOf(c, *from, int(y)))
                in = c.bytes() + row;
        }
        if (byteRows && in) {
            const size_t bytes = size_t(to.bits / 8);
            std::memmove(out + size_t(left) * bytes, in + size_t(column[0]) * bytes, columns * bytes);
            continue;
        }
        for (int tx = left; tx < right; ++tx) {
            const std::optional<uint32_t> pattern = patterned ? options.pattern(tx, ty) : 0u;
            if (!pattern)
                continue;
            uint32_t v = black;
            if (const int x = column[size_t(tx - left)]; in && x >= 0) {
                v = loadPixel(in, from->bits, x);
                if (converts)
                    v = converted(v, convert);
            }
            if (op == 0xff)
                v = white;
            else if (patterned)
                v = shapes::rasterOp3(op, *pattern, v, loadPixel(out, to.bits, tx)) & mask;
            else if (op != 0xcc && op != 0x00)
                v = rasterOp(op, v, loadPixel(out, to.bits, tx)) & mask;
            storePixel(out, to.bits, tx, v);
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
        if (!area || (*area)[2] <= 0 || (*area)[3] <= 0 ||
            int64_t(strideOf((*area)[2], 32)) * (*area)[3] > kLargestBitmap)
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

void Win32Process::dropWindowSurface(uint32_t window) {
    const auto it = _windowSurfaces.find(window);
    if (it == _windowSurfaces.end())
        return;
    _arena->free(it->second.block);
    _windowSurfaces.erase(it);
    if (const auto dc = _deviceContexts.find(kWindowDeviceContexts | (window & 0xffff)); dc != _deviceContexts.end())
        dc->second.target = {};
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
        std::array<uint32_t, 256> colors{}; // 0x00rrggbb
        for (uint32_t i = 0; i < colors.size(); ++i) {
            const uint32_t ref = b.colorOf(i);
            colors[i] = (ref & 0xff) << 16 | (ref & 0xff00) | ref >> 16;
        }
        std::vector<uint32_t> pixels(size_t(b.width) * size_t(b.height));
        for (int y = 0; y < b.height; ++y)
            if (const uint32_t row = rowOf(_cpu, b, y))
                std::transform(_cpu.bytes() + row, _cpu.bytes() + row + b.width,
                               pixels.begin() + std::ptrdiff_t(y) * b.width, [&](uint8_t v) { return colors[v]; });
        windowDrawn(window, pixels.data(), b.width, b.height);
        return;
    }
    windowDrawn(window, reinterpret_cast<const uint32_t *>(_cpu.bytes() + b.memory), b.width, b.height);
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
        uint8_t *to = _cpu.pixels() + b.memory + size_t(row) * size_t(b.pitch) + size_t(left) * 4;
        std::memcpy(to, pixels + size_t(row - y) * size_t(width) + size_t(left - x), size_t(right - left) * 4);
    }
    drawnOn(dc);
    return true;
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
        f.em = h < 0 ? -h : 0;
        f.weight = int(c.arg(4));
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

    auto fontScale = [this](const DeviceContext &dc) {
        auto it = _fonts.find(dc.font);
        return scaleFor(it == _fonts.end() ? 16 : it->second.height);
    };
    // GetTextExtentPoint32A and GetTextExtentPointA(dc, text, count, SIZE*)
    auto extent = [this, fontScale](Cpu &c) {
        const int scale = fontScale(deviceContext(c.arg(0)));
        if (!c.valid(c.arg(3), 8))
            return 0u;
        c.write32(c.arg(3), c.arg(2) * uint32_t(font::kAdvance * scale));
        c.write32(c.arg(3) + 4, uint32_t(font::kLineHeight * scale));
        return 1u;
    };
    stdcall(g, "GetTextExtentPoint32A", 4, extent);
    stdcall(g, "GetTextExtentPointA", 4, extent);
    // Text at (x, y) on a device context, within `clip` (left, top, right,
    // bottom): with the opaque background mode, on the background colour.
    auto drawText = [this, fontScale](Cpu &c, DeviceContext &dc, int x0, int y0, uint32_t text, uint32_t count,
                                      std::array<int, 4> clip) {
        count = std::min(count, 4096u);
        if (!dc.target || !c.valid(text, count))
            return;
        const GdiBitmap &b = *dc.target;
        clip = {std::max(clip[0], 0), std::max(clip[1], 0), std::min(clip[2], b.width), std::min(clip[3], b.height)};
        const int scale = fontScale(dc);
        if (_era) {
            const Point at = EraGdi::placeText(dc, x0, y0, int(count) * font::kAdvance * scale,
                                               font::kLineHeight * scale, font::kCapHeight * scale);
            x0 = at.x;
            y0 = at.y;
            const Rect area = EraGdi::area(dc);
            clip = {std::max(clip[0], area.left), std::max(clip[1], area.top), std::min(clip[2], area.right),
                    std::min(clip[3], area.bottom)};
        }
        std::string chars(count, '\0');
        std::memcpy(chars.data(), c.bytes() + text, count);
        Surface glyphs;
        glyphs.create(std::max(1, int(count) * font::kAdvance * scale), font::kLineHeight * scale,
                      PixelFormat::kRGBA32);
        font::drawText(glyphs, 0, 0, chars, {255, 255, 255}, scale);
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
                const bool set = glyphs.row(y)[x * 4 + 3] != 0;
                if (!set && dc.backMode == kTransparent)
                    continue;
                const uint32_t at = b.memory + uint32_t(ty * b.pitch + tx * b.bits / 8);
                if (c.valid(at, uint32_t(std::max(1, b.bits / 8))))
                    writePixel(c, b, tx, ty, set ? ink : paper);
            }
        }
    };
    constexpr std::array<int, 4> kAnywhere = {0, 0, 1 << 30, 1 << 30};
    // TextOutA(dc, x, y, text, count)
    stdcall(g, "TextOutA", 5, [this, drawText, kAnywhere](Cpu &c) {
        drawText(c, deviceContext(c.arg(0)), int32_t(c.arg(1)), int32_t(c.arg(2)), c.arg(3), c.arg(4), kAnywhere);
        if (_era)
            drawnOn(c.arg(0));
        return 1u;
    });
    // ExtTextOutA(dc, x, y, options, RECT*, text, count, spacing): the
    // rectangle filled with the background colour first (ETO_OPAQUE, 2),
    // and the text clipped to it if asked (ETO_CLIPPED, 4).
    stdcall(g, "ExtTextOutA", 8, [this, drawText, kAnywhere](Cpu &c) {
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
        drawText(c, dc, int32_t(c.arg(1)), int32_t(c.arg(2)), c.arg(5), c.arg(6), clip);
        if (_era)
            drawnOn(c.arg(0));
        return 1u;
    });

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
