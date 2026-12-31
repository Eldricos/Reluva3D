// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GDI32's device contexts, fonts and text, bitmaps, DIB sections, blits and
// palettes, as Microsoft's API documentation describes them. Text is drawn
// in Reluva's built-in bitmap font, scaled to the font's height, or, with
// useSystemFonts, in the TrueType font Windows would choose, where this
// computer has it. Bitmaps are of 1, 8, 16, 24 or 32 bits; a window's
// device context draws nowhere, and reads as black.

#include "emulation/x86/win32.h"

#include "common/fs.h"
#include "graphics/font.h"
#include "graphics/system_fonts.h"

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
#include <unordered_map>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kTransparent = 1; // SetBkMode's
constexpr uint32_t kBiRgb = 0;
constexpr uint32_t kBiBitFields = 3;
constexpr uint32_t kDibPalColors = 1; // a colour table of indices into the palette selected
constexpr uint32_t kPcReserved = 0x01;
constexpr uint32_t kClrInvalid = 0xffffffffu;
// GetStockObject(DEFAULT_PALETTE), as win32_user.cpp hands stock objects out.
constexpr uint32_t kDefaultPalette = 0x28000 + 15;
// The bitmap a memory device context starts with (1 by 1 and monochrome on
// Windows): nothing to draw into here.
constexpr uint32_t kDefaultBitmap = 0x2ff00;
// GetStockObject(WHITE_BRUSH) (win32_user.cpp): a context's brush at first.
constexpr uint32_t kWhiteBrush = 0x28000;

// GetStockObject(SYSTEM_FONT), as win32_user.cpp hands stock objects out.
constexpr uint32_t kSystemFont = 0x28000 + 13;

// The LOGFONT's pitch (its low bits) and families (its high ones).
constexpr uint8_t kFixedPitch = 1;
constexpr uint8_t kVariablePitch = 2;
constexpr uint8_t kFamilyRoman = 0x10;
constexpr uint8_t kFamilySwiss = 0x20;
constexpr uint8_t kFamilyModern = 0x30;

// The TrueType font Windows' font mapper gives a font: the face it names
// if that's one of these; none for Windows' own bitmap fonts, which the
// built-in font stands for; else the one that costs least by the mapper's
// penalties for the pitch and family asked for. A fixed pitch asked for and
// not given costs 15,000, the wrong family 9,000, a variable pitch asked for
// and not given 350, as ReactOS has them; the first on a tie.
const char *mappedFace(const std::string &face, uint8_t pitchAndFamily) {
    struct Candidate {
        const char *face;
        uint8_t family;
        bool fixed;
    };
    static constexpr Candidate kTrueType[] = {
        {"Arial", kFamilySwiss, false}, {"Times New Roman", kFamilyRoman, false}, {"Courier New", kFamilyModern, true}};
    const std::string name = fs::toLower(face);
    for (const Candidate &c : kTrueType)
        if (name == fs::toLower(c.face))
            return c.face;
    for (const char *raster : {"system", "fixedsys", "terminal", "ms sans serif", "ms serif", "courier", "small fonts"})
        if (name == raster)
            return nullptr;
    const uint8_t pitch = pitchAndFamily & 3;
    const uint8_t family = pitchAndFamily & 0xf0;
    const char *best = nullptr;
    int bestCost = 0;
    for (const Candidate &c : kTrueType) {
        int cost = 0;
        if (pitch == kFixedPitch && !c.fixed)
            cost += 15000;
        if (family && family != c.family)
            cost += 9000;
        if (pitch == kVariablePitch && c.fixed)
            cost += 350;
        if (!best || cost < bestCost)
            best = c.face, bestCost = cost;
    }
    return best;
}

// A program's ANSI text as UTF-8, its bytes taken as Latin-1.
std::string utf8Of(const std::string &ansi) {
    std::string out;
    for (const char ch : ansi) {
        const auto b = uint8_t(ch);
        if (b < 0x80) {
            out += ch;
        } else {
            out += char(0xc0 | (b >> 6));
            out += char(0x80 | (b & 0x3f));
        }
    }
    return out;
}

// The built-in font's scale for a font whose cell is `height` pixels high.
int scaleFor(int height) {
    return std::max(1, (height + font::kLineHeight / 2) / font::kLineHeight);
}

// The bytes of a row of a DIB: whole DWORDs.
int strideOf(int width, int bits) {
    return (width * bits + 31) / 32 * 4;
}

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

// A 1-bit bitmap's pixel: its leftmost is a byte's top bit.
uint32_t readPixel(const Cpu &c, const Win32Process::GdiBitmap &b, int x, int y) {
    if (b.bits == 1)
        return c.read8(b.memory + uint32_t(y * b.pitch) + uint32_t(x) / 8) >> (7 - x % 8) & 1;
    const uint32_t bytes = uint32_t(b.bits / 8);
    const uint32_t at = b.memory + uint32_t(y * b.pitch) + uint32_t(x) * bytes;
    uint32_t v = 0;
    for (uint32_t i = 0; i < bytes; ++i)
        v |= uint32_t(c.read8(at + i)) << (8 * i);
    return v;
}

void writePixel(Cpu &c, const Win32Process::GdiBitmap &b, int x, int y, uint32_t v) {
    if (b.bits == 1) {
        const uint32_t at = b.memory + uint32_t(y * b.pitch) + uint32_t(x) / 8;
        const auto bit = uint8_t(0x80 >> (x % 8));
        c.write8(at, uint8_t((v & 1) ? c.read8(at) | bit : c.read8(at) & ~bit));
        return;
    }
    const uint32_t bytes = uint32_t(b.bits / 8);
    const uint32_t at = b.memory + uint32_t(y * b.pitch) + uint32_t(x) * bytes;
    for (uint32_t i = 0; i < bytes; ++i)
        c.write8(at + i, uint8_t(v >> (8 * i)));
}

// Whether a pixel's bytes are in the program's memory.
bool pixelValid(const Cpu &c, const Win32Process::GdiBitmap &b, int x, int y) {
    const uint32_t at = b.memory + uint32_t(y * b.pitch) + uint32_t(b.bits == 1 ? x / 8 : x * (b.bits / 8));
    return c.valid(at, uint32_t(std::max(b.bits / 8, 1)));
}

// Whether pixels can be copied from one bitmap to the other as they are:
// the same depth, and the same colours for the values tried.
bool sameFormat(const Win32Process::GdiBitmap &from, const Win32Process::GdiBitmap &to) {
    if (from.bits != to.bits)
        return false;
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
// pattern, there being no brushes.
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

// Copies the source rectangle (sx, sy, sw, sh) to the destination's,
// scaled to it by the nearest pixel, and mirrored where the signs of the
// widths or of the heights differ, as StretchBlt does; no source reads as
// black. False for an operation that needs a pattern.
bool blit(Cpu &c, const Win32Process::GdiBitmap &to, int dx, int dy, int dw, int dh,
          const Win32Process::GdiBitmap *from, int sx, int sy, int sw, int sh, uint32_t rop) {
    const uint8_t op = uint8_t(rop >> 16);
    if (usesPattern(op))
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
    const bool raw = from && sameFormat(*from, to);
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
        if (raw || !from->colorOf || !to.pixelOf)
            return v;
        auto [it, added] = converted.try_emplace(v, 0);
        if (added)
            it->second = to.pixelOf(from->colorOf(v));
        return it->second;
    };
    for (int j = 0; j < dh; ++j) {
        const int ty = dy + j;
        if (ty < 0 || ty >= to.height)
            continue;
        const int y = sy + int(int64_t(flipY ? dh - 1 - j : j) * sh / dh);
        for (int i = 0; i < dw; ++i) {
            const int tx = dx + i;
            if (tx < 0 || tx >= to.width)
                continue;
            uint32_t v;
            if (op == 0x00) {
                v = black;
            } else if (op == 0xff) {
                v = white;
            } else {
                const int x = sx + int(int64_t(flipX ? dw - 1 - i : i) * sw / dw);
                const uint32_t s = sw && sh ? sourceValue(x, y) : black;
                v = op == 0xcc ? s : rasterOp(op, s, readPixel(c, to, tx, ty)) & mask;
            }
            writePixel(c, to, tx, ty, v);
        }
    }
    return true;
}

// A BITMAPINFOHEADER's fields that say how its pixels are laid out.
struct DibHeader {
    uint32_t size = 0;
    int width = 0;
    int height = 0; // negative: top down
    int bits = 0;
    uint32_t compression = 0;
    uint32_t colorsUsed = 0;
};

DibHeader readDibHeader(const Cpu &c, uint32_t p) {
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
std::array<uint32_t, 3> dibMasks(const Cpu &c, uint32_t info, const DibHeader &h) {
    if (h.compression == kBiBitFields)
        return {c.read32(info + 40), c.read32(info + 44), c.read32(info + 48)};
    if (h.bits == 16)
        return {0x7c00, 0x03e0, 0x001f};
    return {0xff0000, 0xff00, 0xff};
}

bool supportedDib(const DibHeader &h) {
    const bool depth = h.bits == 8 || h.bits == 16 || h.bits == 24 || h.bits == 32;
    const bool layout = h.compression == kBiRgb || (h.compression == kBiBitFields && h.bits != 8 && h.bits != 24);
    return depth && layout && h.width > 0 && h.height != 0 && h.width <= 0x8000 && std::abs(h.height) <= 0x8000;
}

// A 1-bit DIB: only made as a DIB section, as a text mask is (0x443e01);
// the calls that read or write DIB bits as such (GetDIBits and the like)
// don't take one.
bool monochromeDib(const DibHeader &h) {
    return h.bits == 1 && h.compression == kBiRgb && h.width > 0 && h.height != 0 && h.width <= 0x8000 &&
           std::abs(h.height) <= 0x8000;
}

} // namespace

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
        b.colorOf = [table = o.colors](uint32_t v) { return (*table)[v % table->size()] & 0xffffff; };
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
                     .insert_or_assign(window,
                                       makeBitmap((*area)[2], (*area)[3], 32, false, {0xff0000, 0xff00, 0xff}, {}))
                     .first;
            std::memset(_cpu.memory().data() + it->second.block, 0, size_t((*area)[2]) * size_t((*area)[3]) * 4);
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
    windowDrawn(window, reinterpret_cast<const uint32_t *>(_cpu.memory().data() + b.memory), b.width, b.height);
}

bool Win32Process::drawIntoWindow(uint32_t window, int x, int y, int width, int height, const uint32_t *pixels) {
    const uint32_t dc = kWindowDeviceContexts | (window & 0xffff);
    const DeviceContext &d = deviceContext(dc);
    if (!d.target)
        return false;
    // A window's surface is 32 bits a pixel, 0x00rrggbb (deviceContext).
    const GdiBitmap &b = *d.target;
    const int left = std::max(0, x);
    const int right = std::min(b.width, x + width);
    for (int row = std::max(0, y); row < std::min(b.height, y + height) && left < right; ++row) {
        uint8_t *to = _cpu.memory().data() + b.memory + size_t(row) * size_t(b.pitch) + size_t(left) * 4;
        std::memcpy(to, pixels + size_t(row - y) * size_t(width) + size_t(left - x), size_t(right - left) * 4);
    }
    drawnOn(dc);
    return true;
}

uint32_t Win32Process::createDeviceContext(GdiBitmap bitmap) {
    const uint32_t dc = _nextGdiObject++;
    _deviceContexts[dc].target = std::move(bitmap);
    return dc;
}

void Win32Process::deleteDeviceContext(uint32_t dc) {
    _deviceContexts.erase(dc);
}

bool Win32Process::fillRect(Cpu &c, uint32_t dc, int left, int top, int right, int bottom,
                            std::optional<uint32_t> color) {
    const DeviceContext &d = deviceContext(dc);
    if (!d.target)
        return true; // the desktop's, or a window without a client area: drawn nowhere
    const GdiBitmap &b = *d.target;
    const std::array<int, 4> area = d.clip.value_or(std::array<int, 4>{0, 0, b.width, b.height});
    const int x0 = std::max({left - d.originX, area[0], 0});
    const int y0 = std::max({top - d.originY, area[1], 0});
    const int x1 = std::min({right - d.originX, area[2], b.width});
    const int y1 = std::min({bottom - d.originY, area[3], b.height});
    if (color && !b.pixelOf)
        return false;
    if (!color && (!b.pixelOf || !b.colorOf))
        return false;
    const uint32_t fill = color ? b.pixelOf(*color) : 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            writePixel(c, b, x, y, color ? fill : b.pixelOf(~b.colorOf(readPixel(c, b, x, y)) & 0xffffff));
    if (x0 < x1 && y0 < y1)
        drawnOn(dc);
    return true;
}

const Win32Process::GdiFont *Win32Process::fontOf(const DeviceContext &dc) const {
    // Windows' own System font: bold, of a varying pitch, sans serif.
    static const GdiFont kSystem = [] {
        GdiFont f;
        f.weight = 700;
        f.pitchAndFamily = kVariablePitch | kFamilySwiss;
        f.metricsPitch = 0x21; // TMPF_FIXED_PITCH, which means it varies, and FF_SWISS
        f.face = "System";
        return f;
    }();
    if (dc.font == kSystemFont)
        return &kSystem;
    const auto it = _fonts.find(dc.font);
    return it == _fonts.end() ? nullptr : &it->second;
}

ttf::Font *Win32Process::trueTypeFor(const GdiFont &f, float &pixels) {
    if (!_systemFonts)
        return nullptr;
    const char *face = mappedFace(f.face, f.pitchAndFamily);
    if (!face)
        return nullptr;
    const bool bold = f.weight >= 600; // FW_SEMIBOLD and up: the bold font
    const std::string key = std::string(face) + (bold ? " bold" : "");
    auto it = _trueTypeFonts.find(key);
    if (it == _trueTypeFonts.end())
        it = _trueTypeFonts.emplace(key, ttf::loadSystemFont(face, bold)).first;
    ttf::Font *font = it->second.get();
    if (!font)
        return nullptr;
    // A positive height is the cell's, as ttf::Font's pixels are; a
    // negative one the em's.
    pixels = f.requested < 0 ? font->sizeForPoints(float(-f.requested) * 72 / 96) : float(f.height);
    return font;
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
        f.italic = c.arg(5) != 0;
        f.charset = uint8_t(c.arg(8));
        f.pitchAndFamily = uint8_t(c.arg(12));
        f.face = c.arg(13) ? c.string(c.arg(13)) : std::string();
        const uint32_t handle = _nextGdiObject++;
        _fonts[handle] = f;
        return handle;
    });
    // CreateFontIndirectA(LOGFONTA*): as CreateFontA, from the height at 0,
    // the weight at 16, italic at 20, the charset at 23, the pitch and
    // family at 27 and the face at 28.
    stdcall(g, "CreateFontIndirectA", 1, [this](Cpu &c) {
        const uint32_t p = c.arg(0);
        if (!c.valid(p, 60))
            return 0u;
        const int32_t h = int32_t(c.read32(p));
        GdiFont f;
        f.height = h == 0 ? 16 : h < 0 ? -h * 5 / 4 : h;
        f.requested = h;
        f.weight = int(c.read32(p + 16));
        f.italic = c.read8(p + 20) != 0;
        f.charset = c.read8(p + 23);
        f.pitchAndFamily = c.read8(p + 27);
        f.face = c.string(p + 28, 32);
        const uint32_t handle = _nextGdiObject++;
        _fonts[handle] = f;
        return handle;
    });
    // SelectObject(dc, object): fonts are kept, the System font among them;
    // the font selected before is returned. A bitmap goes into a memory device context only, which then
    // draws into it; the one before is returned (0 for any other context).
    // Other objects are taken and the same handed back.
    stdcall(g, "SelectObject", 2, [this](Cpu &c) {
        DeviceContext &dc = deviceContext(c.arg(0));
        const uint32_t object = c.arg(1);
        if (_fonts.count(object) || object == kSystemFont) {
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
        const GdiFont *f = fontOf(dc);
        return scaleFor(f ? f->height : 16);
    };
    // The TrueType font a device context's text is in, and its size; null
    // for the built-in font.
    auto trueType = [this](const DeviceContext &dc, float &pixels) -> ttf::Font * {
        const GdiFont *f = fontOf(dc);
        return f ? trueTypeFor(*f, pixels) : nullptr;
    };
    auto textOf = [](Cpu &c, uint32_t text, uint32_t count) {
        std::string chars(count, '\0');
        if (c.valid(text, count))
            std::memcpy(chars.data(), c.memory().data() + text, count);
        return chars;
    };
    // GetTextExtentPoint32A and GetTextExtentPointA(dc, text, count, SIZE*)
    auto extent = [this, fontScale, trueType, textOf](Cpu &c) {
        const DeviceContext &dc = deviceContext(c.arg(0));
        if (!c.valid(c.arg(3), 8))
            return 0u;
        float pixels = 0;
        if (ttf::Font *font = trueType(dc, pixels)) {
            const std::string text = utf8Of(textOf(c, c.arg(1), std::min(c.arg(2), 4096u)));
            c.write32(c.arg(3), uint32_t(font->width(text, pixels)));
            c.write32(c.arg(3) + 4, uint32_t(std::lround(pixels)));
            return 1u;
        }
        const int scale = fontScale(dc);
        c.write32(c.arg(3), c.arg(2) * uint32_t(font::kAdvance * scale));
        c.write32(c.arg(3) + 4, uint32_t(font::kLineHeight * scale));
        return 1u;
    };
    stdcall(g, "GetTextExtentPoint32A", 4, extent);
    stdcall(g, "GetTextExtentPointA", 4, extent);
    // GetTextExtentExPointA(dc, text, count, most, fit*, extents*, SIZE*):
    // as GetTextExtentPoint32A, with how many characters fit in `most`
    // pixels and where each of them ends. In the built-in font every
    // character is as wide.
    stdcall(g, "GetTextExtentExPointA", 7, [this, fontScale, trueType, textOf](Cpu &c) {
        const DeviceContext &dc = deviceContext(c.arg(0));
        const uint32_t count = std::min(c.arg(2), 4096u);
        if (!c.valid(c.arg(6), 8))
            return 0u;
        std::vector<uint32_t> ends(count);
        uint32_t height = 0;
        float pixels = 0;
        if (ttf::Font *font = trueType(dc, pixels)) {
            const std::string text = textOf(c, c.arg(1), count);
            for (uint32_t i = 0; i < count; ++i)
                ends[i] = uint32_t(font->width(utf8Of(text.substr(0, i + 1)), pixels));
            height = uint32_t(std::lround(pixels));
        } else {
            const int scale = fontScale(dc);
            for (uint32_t i = 0; i < count; ++i)
                ends[i] = (i + 1) * uint32_t(font::kAdvance * scale);
            height = uint32_t(font::kLineHeight * scale);
        }
        if (c.arg(4) && c.valid(c.arg(4), 4)) {
            uint32_t fit = 0;
            while (fit < count && int32_t(c.arg(3)) >= 0 && ends[fit] <= c.arg(3))
                ++fit;
            c.write32(c.arg(4), fit);
        }
        if (c.arg(5) && c.valid(c.arg(5), count * 4))
            for (uint32_t i = 0; i < count; ++i)
                c.write32(c.arg(5) + 4 * i, ends[i]);
        c.write32(c.arg(6), count ? ends[count - 1] : 0);
        c.write32(c.arg(6) + 4, height);
        return 1u;
    });
    // GetTextMetricsA(dc, TEXTMETRICA*): in the built-in font, the font's
    // cell, its characters all of the one width, the ascent four fifths of
    // the height; in a TrueType one, its own.
    stdcall(g, "GetTextMetricsA", 2, [this, fontScale, trueType](Cpu &c) {
        const DeviceContext &dc = deviceContext(c.arg(0));
        const uint32_t p = c.arg(1);
        if (!c.valid(p, 56))
            return 0u;
        const GdiFont *found = fontOf(dc);
        uint8_t pitch = found ? found->metricsPitch : 0x31;
        float pixels = 0;
        uint32_t fields[11] = {};
        if (ttf::Font *font = trueType(dc, pixels)) {
            const auto height = uint32_t(std::lround(pixels));
            const auto ascent = uint32_t(font->ascent(pixels));
            // An em is sizeForPoints(72) / 96 of the font's pixels.
            const auto em = uint32_t(std::lround(pixels * 96 / font->sizeForPoints(72)));
            int widest = 0;
            for (char ch = 0x20; ch < 0x7f; ++ch)
                widest = std::max(widest, font->width(std::string(1, ch), pixels));
            const bool bold = found->weight >= 600;
            const char *face = mappedFace(found->face, found->pitchAndFamily);
            const bool fixed = std::string(face) == "Courier New";
            fields[0] = height;
            fields[1] = ascent;
            fields[2] = height - ascent;
            fields[3] = height > em ? height - em : 0;
            fields[4] = uint32_t(std::max(0, font->lineHeight(pixels) - int(height)));
            fields[5] = uint32_t(font->width("x", pixels));
            fields[6] = uint32_t(widest);
            fields[7] = bold ? 700 : 400;
            // TrueType and drawn by outlines (4 and 2); 1 when the pitch varies.
            pitch = uint8_t((fixed                          ? kFamilyModern
                             : std::string(face) == "Arial" ? kFamilySwiss
                                                            : kFamilyRoman) |
                            6 | (fixed ? 0 : 1));
        } else {
            const int scale = fontScale(dc);
            const uint32_t height = uint32_t(font::kLineHeight * scale);
            const uint32_t ascent = height * 4 / 5;
            const uint32_t width = uint32_t(font::kAdvance * scale);
            const uint32_t values[8] = {height, ascent, height - ascent, 0,
                                        0,      width,  width,           uint32_t(found ? found->weight : 400)};
            std::copy(std::begin(values), std::end(values), fields);
        }
        fields[9] = 96;
        fields[10] = 96;
        for (uint32_t i = 0; i < 11; ++i)
            c.write32(p + 4 * i, fields[i]);
        const uint8_t chars[9] = {0x20, 0xff, 0x1f, 0x20, 0, 0, 0, pitch, 0}; // ANSI
        for (uint32_t i = 0; i < 9; ++i)
            c.write8(p + 44 + i, chars[i]);
        return 1u;
    });
    // Text at (x, y) on a device context, within `clip` (left, top, right,
    // bottom): with the opaque background mode, on the background colour.
    // A TrueType font's pixels are set where they're half covered or more,
    // as Windows draws without smoothing.
    auto drawText = [this, fontScale, trueType, textOf](Cpu &c, DeviceContext &dc, int x0, int y0, uint32_t text,
                                                        uint32_t count, std::array<int, 4> clip) {
        count = std::min(count, 4096u);
        if (!dc.target || !c.valid(text, count))
            return;
        const GdiBitmap &b = *dc.target;
        clip = {std::max(clip[0], 0), std::max(clip[1], 0), std::min(clip[2], b.width), std::min(clip[3], b.height)};
        const std::string chars = textOf(c, text, count);
        Surface glyphs;
        int left = 0;  // the glyphs' x from the text's: room for a first letter that reaches back
        int width = 0; // the text's, which an opaque background fills
        float pixels = 0;
        if (ttf::Font *font = trueType(dc, pixels)) {
            const std::string utf8 = utf8Of(chars);
            left = int(pixels) / 4 + 1;
            width = font->width(utf8, pixels);
            glyphs.create(width + 2 * left, std::max(1, int(std::lround(pixels))), PixelFormat::kRGBA32);
            font->draw(glyphs, left, 0, utf8, pixels, {255, 255, 255});
        } else {
            const int scale = fontScale(dc);
            glyphs.create(std::max(1, int(count) * font::kAdvance * scale), font::kLineHeight * scale,
                          PixelFormat::kRGBA32);
            font::drawText(glyphs, 0, 0, chars, {255, 255, 255}, scale);
            width = glyphs.w;
        }
        const uint32_t ink = b.pixelOf(dc.textColor);
        const uint32_t paper = b.pixelOf(dc.backColor);
        for (int y = 0; y < glyphs.h; ++y) {
            const int ty = y0 + y;
            if (ty < clip[1] || ty >= clip[3])
                continue;
            for (int x = 0; x < glyphs.w; ++x) {
                const int tx = x0 + x - left;
                if (tx < clip[0] || tx >= clip[2])
                    continue;
                const bool set = glyphs.row(y)[x * 4 + 3] >= 128;
                if (!set && (dc.backMode == kTransparent || x < left || x >= left + width))
                    continue;
                if (pixelValid(c, b, tx, ty))
                    writePixel(c, b, tx, ty, set ? ink : paper);
            }
        }
    };
    constexpr std::array<int, 4> kAnywhere = {0, 0, 1 << 30, 1 << 30};
    // TextOutA(dc, x, y, text, count)
    stdcall(g, "TextOutA", 5, [this, drawText, kAnywhere](Cpu &c) {
        drawText(c, deviceContext(c.arg(0)), int32_t(c.arg(1)), int32_t(c.arg(2)), c.arg(3), c.arg(4), kAnywhere);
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
            if ((options & 0x2) && dc.target) {
                const GdiBitmap &b = *dc.target;
                const uint32_t paper = b.pixelOf(dc.backColor);
                for (int y = std::max(rect[1], 0); y < std::min(rect[3], b.height); ++y)
                    for (int x = std::max(rect[0], 0); x < std::min(rect[2], b.width); ++x)
                        writePixel(c, b, x, y, paper);
            }
            if (options & 0x4)
                clip = rect;
        }
        drawText(c, dc, int32_t(c.arg(1)), int32_t(c.arg(2)), c.arg(5), c.arg(6), clip);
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
        if (h.bits != 8 && h.bits != 1)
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
    constexpr int64_t kLargestBitmap = 64 << 20; // bytes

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
        if (bits != 8 && bits != 16 && bits != 24)
            bits = 32;
        if (int64_t(strideOf(width, bits)) * height > kLargestBitmap)
            return 0u;
        const std::array<uint32_t, 3> masks = bits == 16 ? std::array<uint32_t, 3>{0xf800, 0x07e0, 0x001f}
                                                         : std::array<uint32_t, 3>{0xff0000, 0xff00, 0xff};
        GdiBitmapObject o = makeBitmap(width, height, bits, false, masks, deviceColors(c.arg(0)));
        if (!o.block)
            return 0u;
        if (bits != 8 && dc.target && dc.target->pixelOf && dc.target->colorOf) {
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
        if (!(supportedDib(h) || monochromeDib(h)) || int64_t(strideOf(h.width, h.bits)) * height > kLargestBitmap)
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
        if (!supportedDib(h) || (h.bits == 8 && b.bits != 8))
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
    // BitBlt(dc, x, y, width, height, source dc, source x, source y, rop)
    stdcall(g, "BitBlt", 9, [this, sourceOf](Cpu &c) {
        const DeviceContext &dc = deviceContext(c.arg(0));
        const uint32_t rop = c.arg(8);
        if (!dc.target)
            return usesPattern(uint8_t(rop >> 16)) ? 0u : 1u;
        const int w = int32_t(c.arg(3));
        const int h = int32_t(c.arg(4));
        if (!blit(c, *dc.target, int32_t(c.arg(1)), int32_t(c.arg(2)), w, h, sourceOf(c.arg(5)), int32_t(c.arg(6)),
                  int32_t(c.arg(7)), w, h, rop))
            return 0u;
        drawnOn(c.arg(0));
        return 1u;
    });
    // StretchBlt(dc, x, y, width, height, source dc, x, y, width, height, rop)
    stdcall(g, "StretchBlt", 11, [this, sourceOf](Cpu &c) {
        const DeviceContext &dc = deviceContext(c.arg(0));
        const uint32_t rop = c.arg(10);
        if (!dc.target)
            return usesPattern(uint8_t(rop >> 16)) ? 0u : 1u;
        if (!blit(c, *dc.target, int32_t(c.arg(1)), int32_t(c.arg(2)), int32_t(c.arg(3)), int32_t(c.arg(4)),
                  sourceOf(c.arg(5)), int32_t(c.arg(6)), int32_t(c.arg(7)), int32_t(c.arg(8)), int32_t(c.arg(9)), rop))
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
        if (!supportedDib(h) || !c.valid(pixels, uint32_t(strideOf(h.width, h.bits) * height)))
            return 0u;
        const GdiBitmapObject source = makeBitmap(h.width, height, h.bits, h.height > 0, dibMasks(c, info, h),
                                                  dibColors(c, info, h, c.arg(11), c.arg(0)), pixels);
        int sy = int32_t(c.arg(6));
        const int sh = int32_t(c.arg(8));
        if (h.height > 0)
            sy = height - sy - sh;
        const DeviceContext &dc = deviceContext(c.arg(0));
        if (dc.target) {
            if (!blit(c, *dc.target, int32_t(c.arg(1)), int32_t(c.arg(2)), int32_t(c.arg(3)), int32_t(c.arg(4)),
                      &source.bitmap, int32_t(c.arg(5)), sy, int32_t(c.arg(7)), sh, c.arg(12)))
                return 0u;
            drawnOn(c.arg(0));
        } else if (usesPattern(uint8_t(c.arg(12) >> 16))) {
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
        return screenBits <= 8 && palette ? uint32_t(palette->size()) : 0u;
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
        return 1u;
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
    // OffsetRgn(region, dx, dy): SIMPLEREGION, or NULLREGION if it's empty.
    stdcall(g, "OffsetRgn", 3, [this](Cpu &c) {
        const auto it = _regions.find(c.arg(0));
        if (it == _regions.end())
            return 0u;
        auto &r = it->second;
        const int dx = int32_t(c.arg(1));
        const int dy = int32_t(c.arg(2));
        r = {r[0] + dx, r[1] + dy, r[2] + dx, r[3] + dy};
        return r[0] < r[2] && r[1] < r[3] ? 2u : 1u;
    });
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

    // SetPixel(dc, x, y, colour) and GetPixel(dc, x, y): on the context's
    // bitmap, within its clip; CLR_INVALID (-1) outside it.
    auto pixelAt = [this](Cpu &c, uint32_t dc, int x, int y) -> const GdiBitmap * {
        const DeviceContext &d = deviceContext(dc);
        if (!d.target || x < 0 || y < 0 || x >= d.target->width || y >= d.target->height)
            return nullptr;
        if (d.clip && (x < (*d.clip)[0] || y < (*d.clip)[1] || x >= (*d.clip)[2] || y >= (*d.clip)[3]))
            return nullptr;
        const GdiBitmap &b = *d.target;
        return pixelValid(c, b, x, y) && b.pixelOf && b.colorOf ? &b : nullptr;
    };
    stdcall(g, "SetPixel", 4, [this, pixelAt](Cpu &c) {
        const int x = int32_t(c.arg(1));
        const int y = int32_t(c.arg(2));
        const GdiBitmap *b = pixelAt(c, c.arg(0), x, y);
        if (!b)
            return 0xffffffffu;
        writePixel(c, *b, x, y, b->pixelOf(c.arg(3) & 0xffffff));
        drawnOn(c.arg(0));
        return b->colorOf(readPixel(c, *b, x, y));
    });
    stdcall(g, "GetPixel", 3, [pixelAt](Cpu &c) {
        const int x = int32_t(c.arg(1));
        const int y = int32_t(c.arg(2));
        const GdiBitmap *b = pixelAt(c, c.arg(0), x, y);
        return b ? b->colorOf(readPixel(c, *b, x, y)) : 0xffffffffu;
    });

    // Printing: there are no printers. CreateDCA is asked only for one
    // here (DISPLAY is GetDC's), and a document can't be begun.
    stdcall(g, "CreateDCA", 4, [](Cpu &) { return 0u; });
    stdcall(g, "StartDocA", 2, [](Cpu &) { return 0xffffffffu; }); // SP_ERROR
    stdcall(g, "StartPage", 1, [](Cpu &) { return 0xffffffffu; });
    stdcall(g, "EndPage", 1, [](Cpu &) { return 0xffffffffu; });
    stdcall(g, "EndDoc", 1, [](Cpu &) { return 0xffffffffu; });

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
            const auto color = brushColor(deviceContext(dc).brush, false);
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
        if (!c.valid(rect, 16) || !color)
            return 0u;
        return fillRect(c, c.arg(0), int32_t(c.read32(rect)), int32_t(c.read32(rect + 4)), int32_t(c.read32(rect + 8)),
                        int32_t(c.read32(rect + 12)), color)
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
            bytes.push_back(font->second.italic ? 1 : 0);
            bytes.push_back(0); // underline, strike out
            bytes.push_back(0);
            bytes.push_back(font->second.charset);
            for (int i = 0; i < 3; ++i)
                bytes.push_back(0); // the precisions and quality
            bytes.push_back(font->second.pitchAndFamily);
            std::string face = font->second.face.substr(0, 31);
            face.resize(32, '\0');
            bytes.insert(bytes.end(), face.begin(), face.end());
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

    // MSVFW32's DrawDib: a DIB drawn as StretchDIBits draws it, with its
    // own colour table (the palette DrawDibSetPalette gives isn't needed
    // on a desktop of more than 256 colours, and is kept only). A width or
    // height of -1 is the bitmap's. Only uncompressed DIBs: there's no
    // codec to decompress others.
    const char *v = "MSVFW32.dll";
    struct DrawDib {
        uint32_t palette = 0;
    };
    auto drawDibs = std::make_shared<std::map<uint32_t, DrawDib>>();
    stdcall(v, "DrawDibOpen", 0, [this, drawDibs](Cpu &) {
        const uint32_t handle = _nextGdiObject++;
        (*drawDibs)[handle] = {};
        return handle;
    });
    stdcall(v, "DrawDibClose", 1, [drawDibs](Cpu &c) { return drawDibs->erase(c.arg(0)) ? 1u : 0u; });
    stdcall(v, "DrawDibSetPalette", 2, [drawDibs](Cpu &c) {
        const auto it = drawDibs->find(c.arg(0));
        if (it == drawDibs->end())
            return 0u;
        it->second.palette = c.arg(1);
        return 1u;
    });
    // DrawDibDraw(hdd, dc, x, y, width, height, BITMAPINFOHEADER*, bits,
    // source x, y, width, height, flags)
    stdcall(v, "DrawDibDraw", 13, [this, drawDibs](Cpu &c) {
        const uint32_t info = c.arg(6);
        if (!drawDibs->count(c.arg(0)) || !c.valid(info, 40) || !c.arg(7))
            return 0u;
        if (c.read32(info + 16) != 0 && c.read32(info + 16) != 3) // BI_RGB, BI_BITFIELDS
            return 0u;
        const int32_t bitmapWidth = int32_t(c.read32(info + 4));
        const int32_t bitmapHeight = std::abs(int32_t(c.read32(info + 8)));
        auto orWhole = [](uint32_t v, int32_t whole) { return int32_t(v) == -1 ? uint32_t(whole) : v; };
        const uint32_t sourceWidth = orWhole(c.arg(10), bitmapWidth);
        const uint32_t sourceHeight = orWhole(c.arg(11), bitmapHeight);
        const uint32_t width = orWhole(c.arg(4), int32_t(sourceWidth));
        const uint32_t height = orWhole(c.arg(5), int32_t(sourceHeight));
        uint32_t lines = 0;
        if (Error e = c.call(standIn("GDI32.dll", "StretchDIBits"),
                             {c.arg(1), c.arg(2), c.arg(3), width, height, c.arg(8), c.arg(9), sourceWidth,
                              sourceHeight, c.arg(7), info, 0 /* DIB_RGB_COLORS */, 0xcc0020 /* SRCCOPY */},
                             lines))
            c.abort(e.message);
        return lines ? 1u : 0u;
    });
}

} // namespace reluva::x86
