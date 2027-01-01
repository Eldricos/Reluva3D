// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/win16_gdi.h"

#include "common/bytes.h"
#include "common/stream.h"
#include "common/text.h"
#include "emulation/x86/win16_types.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr const char *kGdi = "GDI";
constexpr uint16_t kFirstObject = 0x100;
constexpr uint16_t kFirstContext = 0x4000;
constexpr uint16_t kLastHandle = 0x7ffe;
constexpr uint16_t kDefaultPalette = 15; // a stock object's number

// TextOut's place, by SetTextAlign.
constexpr uint16_t kAlignUpdate = 1;
constexpr uint16_t kAlignRight = 2;
constexpr uint16_t kAlignCenter = 6;
constexpr uint16_t kAlignBottom = 8;
constexpr uint16_t kAlignBaseline = 24;

constexpr int kBoldWeight = 700;
constexpr int kNormalWeight = 400;
constexpr uint8_t kFixedPitch = 1; // as CreateFont and LOGFONT take it

// The first handle from `first` on that isn't a key of `map`; 0 if all are.
template<typename T>
uint16_t freeHandle(const std::map<uint16_t, T> &map, uint16_t first, uint16_t end) {
    uint16_t handle = first;
    for (auto it = map.lower_bound(first); it != map.end() && it->first == handle; ++it)
        handle = uint16_t(handle + 2);
    return handle < end ? handle : 0;
}

int distance(uint32_t a, uint32_t b) {
    int sum = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const int d = int(a >> shift & 0xff) - int(b >> shift & 0xff);
        sum += d * d;
    }
    return sum;
}

template<typename Colors>
size_t nearestOf(const Colors &colors, uint32_t color) {
    size_t best = 0;
    for (size_t i = 1; i < colors.size(); ++i)
        if (distance(colors[i], color) < distance(colors[best], color))
            best = i;
    return best;
}

} // namespace

Win16Gdi::Win16Gdi(Win16Process &process, int width, int height) : _process(process) {
    _screen.create(width, height, PixelFormat::kCLUT8);
    addStock();
    provideObjects();
    provideContexts();
    provideDrawing();
    provideText();
    providePalettes();
    provideBitmaps();
}

// Objects.

void Win16Gdi::addStock() {
    const auto put = [this](uint16_t number, Object o) { _objects.emplace(stock(number), std::move(o)); };
    uint16_t number = 0;
    for (const uint32_t gray : {0xffffffu, 0xc0c0c0u, 0x808080u, 0x404040u, 0u})
        put(number++, Brush{.color = gray});
    put(kNullBrush, Brush{.null = true});
    put(6, Pen{.color = 0xffffff});
    put(7, Pen{});
    put(8, Pen{.style = shapes::PenStyle::kNull});
    constexpr int kFixedHeight = 12;
    for (const uint16_t fixed : {10, 11}) // OEM_FIXED_FONT, ANSI_FIXED_FONT
        put(fixed, makeFont(kFixedHeight, kNormalWeight, false, false, false, kFixedPitch, ""));
    put(12, makeFont(kFixedHeight, kNormalWeight, false, false, false, 0, "")); // ANSI_VAR_FONT
    for (const uint16_t system : {uint16_t(13), uint16_t(14)})                  // SYSTEM_FONT, DEVICE_DEFAULT_FONT
        put(system, makeFont(kSystemHeight, kNormalWeight, false, false, false, 0, ""));
    put(16, makeFont(kSystemHeight, kNormalWeight, false, false, false, kFixedPitch, "")); // SYSTEM_FIXED_FONT
    Palette p;
    p.entries.assign(windowsColors().begin(), windowsColors().end());
    for (size_t i = 0; i < p.entries.size(); ++i) // the display's first ten and last ten
        p.slots.push_back(uint8_t(i < 10 ? i : 236 + i));
    put(kDefaultPalette, std::move(p));
}

uint16_t Win16Gdi::addObject(Object o) {
    const uint16_t handle = freeHandle(_objects, kFirstObject, kFirstContext);
    if (handle)
        _objects.emplace(handle, std::move(o));
    return handle;
}

Area *Win16Gdi::region(uint16_t handle) {
    return object<Area>(handle);
}

uint16_t Win16Gdi::complexity(const Area &a) {
    return uint16_t(std::min<size_t>(a.rects().size(), 2) + 1);
}

// Gives what was selected; for a region, what it's like.
uint32_t Win16Gdi::select(uint16_t dc, uint16_t handle) {
    DeviceContext *c = context(dc);
    if (!c)
        return 0;
    if (object<Pen>(handle))
        return std::exchange(c->state.pen, handle);
    if (object<Brush>(handle))
        return std::exchange(c->state.brush, handle);
    if (object<Font>(handle))
        return std::exchange(c->state.font, handle);
    if (const Area *clip = object<Area>(handle)) {
        c->state.clip = *clip; // a copy: the region may be deleted
        return complexity(*clip);
    }
    return 0;
}

void Win16Gdi::provideObjects() {
    _process.provide(kGdi, 45, "SelectObject", {2, 2},
                     [this](const Win16Process::Arguments &a) { return select(a.word(0), a.word(1)); });
    _process.provide(kGdi, 61, "CreatePen", {2, 2, 4}, [this](const Win16Process::Arguments &a) -> uint32_t {
        constexpr uint16_t kLastStyle = 6;
        Pen pen;
        pen.style = a.word(0) <= kLastStyle ? shapes::PenStyle(a.word(0)) : shapes::PenStyle::kSolid;
        pen.width = std::max(1, signedWord(a.word(1)));
        pen.color = a.dword(2);
        return addObject(pen);
    });
    _process.provide(kGdi, 66, "CreateSolidBrush", {4}, [this](const Win16Process::Arguments &a) -> uint32_t {
        return addObject(Brush{.color = a.dword(0)});
    });
    _process.provide(kGdi, 64, "CreateRectRgn", {2, 2, 2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        return addObject(
            Area(Rect(signedWord(a.word(0)), signedWord(a.word(1)), signedWord(a.word(2)), signedWord(a.word(3)))));
    });
    _process.provide(kGdi, 69, "DeleteObject", {2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        const uint16_t handle = a.word(0);
        const bool selected = std::ranges::any_of(_contexts, [&](const auto &entry) {
            const State &s = entry.second.state;
            return s.pen == handle || s.brush == handle || s.font == handle;
        });
        return handle >= kFirstObject && !selected && _objects.erase(handle);
    });
    _process.provide(kGdi, 87, "GetStockObject", {2}, [](const Win16Process::Arguments &a) -> uint32_t {
        constexpr uint16_t kLast = 16;
        constexpr uint16_t kNone = 9;
        return a.word(0) <= kLast && a.word(0) != kNone ? stock(a.word(0)) : 0;
    });
    _process.provide(kGdi, 150, "UnrealizeObject", {2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        if (Palette *p = object<Palette>(a.word(0)); p && a.word(0) >= kFirstObject)
            p->slots.clear();
        return 1;
    });
    _process.provide(kGdi, 181, "RectInRegion", {2, 4}, [this](const Win16Process::Arguments &a) -> uint32_t {
        const Area *region = object<Area>(a.word(0));
        return region && region->intersects(readRect16(_process.cpu(), a.dword(1)));
    });
}

// Contexts.

uint16_t Win16Gdi::createContext() {
    const uint16_t handle = freeHandle(_contexts, kFirstContext, kLastHandle);
    if (!handle)
        return 0;
    State s;
    s.pen = stock(7);
    s.brush = stock(0);
    s.font = stock(kSystemFont);
    s.palette = stock(kDefaultPalette);
    _contexts[handle].state = s;
    return handle;
}

Win16Gdi::DeviceContext *Win16Gdi::context(uint16_t handle) {
    const auto found = _contexts.find(handle);
    if (found == _contexts.end())
        return nullptr;
    DeviceContext &dc = found->second;
    if (dc.layout != _layout && locate) {
        locate(dc);
        dc.layout = _layout;
    }
    return &dc;
}

Area Win16Gdi::clipOf(const DeviceContext &dc) const {
    Area clip = dc.visible;
    clip.clip(Rect(0, 0, _screen.w, _screen.h));
    if (dc.state.clip) {
        Area own = *dc.state.clip;
        own.translate(dc.origin.x, dc.origin.y);
        clip.clip(own);
    }
    return clip;
}

void Win16Gdi::provideContexts() {
    // Setters that give what was there before.
    const auto setter = [this](uint16_t ordinal, const char *name, std::initializer_list<uint8_t> sizes, auto set) {
        _process.provide(kGdi, ordinal, name, sizes, [this, set](const Win16Process::Arguments &a) -> uint32_t {
            DeviceContext *dc = context(a.word(0));
            return dc ? set(dc->state, a) : 0;
        });
    };
    setter(1, "SetBkColor", {2, 4}, [](State &s, const auto &a) { return std::exchange(s.backColor, a.dword(1)); });
    setter(9, "SetTextColor", {2, 4}, [](State &s, const auto &a) { return std::exchange(s.textColor, a.dword(1)); });
    setter(2, "SetBkMode", {2, 2}, [](State &s, const auto &a) -> uint32_t {
        constexpr uint16_t kTransparent = 1;
        return std::exchange(s.opaque, a.word(1) != kTransparent) ? 2 : kTransparent;
    });
    setter(346, "SetTextAlign", {2, 2},
           [](State &s, const auto &a) -> uint32_t { return std::exchange(s.align, a.word(1)); });
    setter(349, "SetMapperFlags", {2, 4},
           [](State &s, const auto &a) -> uint32_t { return std::exchange(s.mapperFlags, uint16_t(a.dword(1))); });
    setter(3, "SetMapMode", {2, 2}, [this](State &, const auto &a) -> uint32_t {
        constexpr uint16_t kText = 1; // a unit is a pixel
        if (a.word(1) != kText)
            _process.cpu().abort("GDI's mapping mode " + std::to_string(a.word(1)) + " isn't supported");
        return kText;
    });

    _process.provide(kGdi, 30, "SaveDC", {2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        dc->saved.push_back(dc->state);
        return uint32_t(dc->saved.size());
    });
    // By SaveDC's number, or -1 for the last.
    _process.provide(kGdi, 39, "RestoreDC", {2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        const int number = signedWord(a.word(1));
        const int index = number < 0 ? int(dc->saved.size()) + number : number - 1;
        if (index < 0 || size_t(index) >= dc->saved.size())
            return 0;
        dc->state = dc->saved[size_t(index)];
        dc->saved.resize(size_t(index));
        return 1;
    });
    _process.provide(
        kGdi, 22, "IntersectClipRect", {2, 2, 2, 2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
            DeviceContext *dc = context(a.word(0));
            if (!dc)
                return 0;
            const Rect r(signedWord(a.word(1)), signedWord(a.word(2)), signedWord(a.word(3)), signedWord(a.word(4)));
            if (dc->state.clip)
                dc->state.clip->clip(r);
            else
                dc->state.clip = Area(r);
            return complexity(*dc->state.clip);
        });
    _process.provide(kGdi, 44, "SelectClipRgn", {2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        if (a.word(1))
            return object<Area>(a.word(1)) ? select(a.word(0), a.word(1)) : 0;
        dc->state.clip.reset();
        return complexity(dc->visible);
    });
    _process.provide(kGdi, 80, "GetDeviceCaps", {2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        switch (a.word(1)) {
        case 0:
            return 0x030a; // the driver's version, Windows' own
        case 2:
            return 1; // a raster display
        case 4:
            return 208; // its size in millimetres, as Windows' VGA driver gives it
        case 6:
            return 156;
        case 8:
            return uint32_t(_screen.w);
        case 10:
            return uint32_t(_screen.h);
        case 12:
            return 8; // bits a pixel, in one plane
        case 14:
            return 1; // planes
        case 16:
            return uint32_t(-1); // brushes, pens and colours of its own: any, any, and 20
        case 18:
            return uint32_t(-1);
        case 24:
            return 20;
        case 28:
            return 0x1ff; // curves, lines, polygons: all of them
        case 30:
            return 0xfe;
        case 32:
            return 0xff;
        case 34:
            return 0x0004; // text: clipped to the pixel
        case 36:
            return 1; // clips to rectangles
        case 38:
            return 0x7e99u; // blits, DIBs, a palette, and blocks above 64 KB
        case 40:
            return 36; // a pixel's shape
        case 42:
            return 36;
        case 44:
            return 51;
        case 88:
            return 96; // dots to an inch
        case 90:
            return 96;
        case 104:
            return 256; // the palette's size, those that are Windows', and the bits of its colours
        case 106:
            return 20;
        case 108:
            return 18;
        default:
            return 0;
        }
    });
    // Escapes are for printers; a display has none.
    _process.provide(kGdi, 38, "Escape", {2, 2, 2, 4, 4}, [](const Win16Process::Arguments &) { return 0u; });
}

// Colours.

// An RGB colour is one of Windows' own; those from a palette are the slots
// its entries have.
uint8_t Win16Gdi::slotOf(const DeviceContext &dc, uint32_t color) {
    constexpr uint8_t kByIndex = 1;
    constexpr uint8_t kByColor = 2;
    const auto kind = uint8_t(color >> 24);
    const uint32_t rgb = color & 0xffffff;
    if (kind == kByIndex || kind == kByColor) {
        const Palette *p = object<Palette>(dc.state.palette);
        if (!p || p->entries.empty())
            return 0;
        const size_t entry = kind == kByIndex ? color & 0xffff : nearestOf(p->entries, rgb);
        if (entry >= p->entries.size())
            return 0;
        return entry < p->slots.size() ? p->slots[entry] : _palette.nearest(p->entries[entry] & 0xffffff);
    }
    if (_palette.allSlots())
        return _palette.nearest(rgb);
    const size_t own = nearestOf(windowsColors(), rgb);
    return uint8_t(own < 10 ? own : 236 + own);
}

// The slots for a DIB's colour table: colours, or indices into the palette.
std::vector<uint8_t> Win16Gdi::slotsOf(const DeviceContext &dc, FarPointer table, size_t count, bool indices) {
    std::vector<uint8_t> slots(count);
    for (size_t i = 0; i < count; ++i) {
        uint32_t color = 0;
        if (indices) {
            color = 0x01000000u | _process.cpu().read16(table + uint32_t(i * 2));
        } else {
            const uint32_t quad = _process.cpu().read32(table + uint32_t(i * 4)); // blue first
            color = 0x02000000u | (quad >> 16 & 0xff) | (quad & 0xff00) | (quad & 0xff) << 16;
        }
        slots[i] = slotOf(dc, color);
    }
    return slots;
}

// The number of the display's colours that changed.
uint32_t Win16Gdi::realize(uint16_t handle) {
    DeviceContext *dc = context(handle);
    Palette *p = dc ? object<Palette>(dc->state.palette) : nullptr;
    if (!p || dc->state.palette == stock(kDefaultPalette))
        return 0;
    SystemPalette::Realized realized = _palette.realize(p->entries, !dc->background);
    p->slots = std::move(realized.slots);
    if (realized.changed) {
        _changed = true;
        const uint16_t window = dc->window;
        if (colorsChanged)
            colorsChanged(window);
    }
    return uint32_t(realized.changed);
}

void Win16Gdi::providePalettes() {
    // LOGPALETTE: a version, the number of entries, and each as a COLORREF with flags.
    _process.provide(kGdi, 360, "CreatePalette", {4}, [this](const Win16Process::Arguments &a) -> uint32_t {
        constexpr uint16_t kMost = 1024;
        const FarPointer from = a.dword(0);
        const uint16_t count = _process.cpu().read16(from + 2);
        if (!count || count > kMost || !_process.cpu().at(from + 4, uint32_t(count) * 4))
            return 0;
        Palette p;
        for (uint32_t i = 0; i < count; ++i)
            p.entries.push_back(_process.cpu().read32(from + 4 + i * 4));
        return addObject(std::move(p));
    });
    _process.provide(kGdi, 373, "SetSystemPaletteUse", {2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        constexpr uint16_t kNoStatic = 2;
        const bool before = _palette.allSlots();
        _palette.setAllSlots(a.word(1) == kNoStatic);
        _changed = true;
        return before ? kNoStatic : 1;
    });
    // These two are USER's.
    _process.provide("USER", 282, "SelectPalette", {2, 2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        DeviceContext *dc = context(a.word(0));
        if (!dc || !object<Palette>(a.word(1)))
            return 0;
        dc->background = a.word(2) != 0;
        return std::exchange(dc->state.palette, a.word(1));
    });
    _process.provide("USER", 283, "RealizePalette", {2},
                     [this](const Win16Process::Arguments &a) { return realize(a.word(0)); });
}

// Lines and shapes.

void Win16Gdi::draw(const Area &clip, const shapes::Region &region, uint8_t slot) {
    region.emit([&](int y, int x0, int x1) {
        for (const Rect &r : clip.rects())
            if (y >= r.top && y < r.bottom && x0 < r.right && x1 > r.left)
                std::fill(_screen.row(y) + std::max(x0, r.left), _screen.row(y) + std::min(x1, r.right), slot);
    });
    _changed = true;
}

void Win16Gdi::fill(DeviceContext &dc, const Rect &r, uint32_t color) {
    Rect on = r;
    on.translate(dc.origin.x, dc.origin.y);
    Area a = clipOf(dc);
    a.clip(on);
    const uint8_t slot = slotOf(dc, color);
    for (const Rect &piece : a.rects())
        for (int y = piece.top; y < piece.bottom; ++y)
            std::fill(_screen.row(y) + piece.left, _screen.row(y) + piece.right, slot);
    _changed = true;
}

void Win16Gdi::fillWithBrush(DeviceContext &dc, const Rect &r, uint16_t brush) {
    const Brush *b = object<Brush>(brush);
    if (b && !b->null)
        fill(dc, r, b->color);
}

void Win16Gdi::frame(DeviceContext &dc, const Rect &r, uint32_t color) {
    fill(dc, Rect(r.left, r.top, r.right, r.top + 1), color);
    fill(dc, Rect(r.left, r.bottom - 1, r.right, r.bottom), color);
    fill(dc, Rect(r.left, r.top, r.left + 1, r.bottom), color);
    fill(dc, Rect(r.right - 1, r.top, r.right, r.bottom), color);
}

void Win16Gdi::invert(DeviceContext &dc, const Rect &r) {
    Rect on = r;
    on.translate(dc.origin.x, dc.origin.y);
    Area a = clipOf(dc);
    a.clip(on);
    for (const Rect &piece : a.rects())
        for (int y = piece.top; y < piece.bottom; ++y)
            for (int x = piece.left; x < piece.right; ++x)
                _screen.row(y)[x] ^= 0xff; // which swaps each of Windows' colours for its opposite
    _changed = true;
}

void Win16Gdi::picture(DeviceContext &dc, int x, int y, int width, int height, std::span<const uint8_t> rgba) {
    const Area clip = clipOf(dc);
    for (int row = 0; row < height; ++row)
        for (int column = 0; column < width; ++column) {
            const uint8_t *from = &rgba[(size_t(row) * size_t(width) + size_t(column)) * 4];
            const Point at(dc.origin.x + x + column, dc.origin.y + y + row);
            if (from[3] && clip.contains(at.x, at.y))
                _screen.row(at.y)[at.x] = slotOf(dc, from[0] | uint32_t(from[1]) << 8 | uint32_t(from[2]) << 16);
        }
    _changed = true;
}

void Win16Gdi::scroll(const Area &from, int dx, int dy) {
    const Rect screen(0, 0, _screen.w, _screen.h);
    // Read before any is written: the places may overlap.
    std::vector<std::pair<Rect, std::vector<uint8_t>>> pieces;
    for (Rect r : from.rects()) {
        r.clip(screen);
        r.translate(dx, dy);
        r.clip(screen);
        std::vector<uint8_t> pixels;
        for (int y = r.top; y < r.bottom; ++y) {
            const uint8_t *row = _screen.row(y - dy) + (r.left - dx);
            pixels.insert(pixels.end(), row, row + r.width());
        }
        pieces.emplace_back(r, std::move(pixels));
    }
    for (const auto &[r, pixels] : pieces)
        for (int y = r.top; y < r.bottom; ++y)
            std::copy_n(pixels.begin() + ptrdiff_t(y - r.top) * r.width(), r.width(), _screen.row(y) + r.left);
    _changed = true;
}

void Win16Gdi::provideDrawing() {
    _process.provide(kGdi, 20, "MoveTo", {2, 2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        const Point before = std::exchange(dc->state.at, Point(signedWord(a.word(1)), signedWord(a.word(2))));
        return wordPair(before.x, before.y);
    });
    const auto outline = [this](const DeviceContext &dc, std::vector<Point> points, bool closed) {
        const Pen *pen = object<Pen>(dc.state.pen);
        if (!pen || pen->style == shapes::PenStyle::kNull)
            return;
        for (Point &p : points)
            p = Point(p.x + dc.origin.x, p.y + dc.origin.y);
        const Area clip = clipOf(dc);
        shapes::Region region(clip.bounds());
        shapes::stroke(points, closed, pen->width, pen->style, region);
        draw(clip, region, slotOf(dc, pen->color));
    };
    _process.provide(kGdi, 19, "LineTo", {2, 2, 2}, [this, outline](const Win16Process::Arguments &a) -> uint32_t {
        DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        const Point to(signedWord(a.word(1)), signedWord(a.word(2)));
        outline(*dc, {std::exchange(dc->state.at, to), to}, false);
        return 1;
    });
    _process.provide(kGdi, 36, "Polygon", {2, 4, 2}, [this, outline](const Win16Process::Arguments &a) -> uint32_t {
        const DeviceContext *dc = context(a.word(0));
        const uint16_t count = a.word(2);
        if (!dc || count < 2 || !_process.cpu().at(a.dword(1), uint32_t(count) * 4))
            return 0;
        std::vector<Point> points;
        for (uint32_t i = 0; i < count; ++i)
            points.emplace_back(signedWord(_process.cpu().read16(a.dword(1) + i * 4)),
                                signedWord(_process.cpu().read16(a.dword(1) + i * 4 + 2)));
        if (const Brush *brush = object<Brush>(dc->state.brush); brush && !brush->null) {
            std::vector<Point> inside = points;
            for (Point &p : inside)
                p = Point(p.x + dc->origin.x, p.y + dc->origin.y);
            const Area clip = clipOf(*dc);
            shapes::Region region(clip.bounds());
            const int all = count;
            shapes::fill(inside, {&all, 1}, false, region);
            draw(clip, region, slotOf(*dc, brush->color));
        }
        outline(*dc, std::move(points), true);
        return 1;
    });
}

// Bitmaps.

// Memory from a far pointer that goes on through the selectors after it.
bool Win16Gdi::readHuge(FarPointer from, uint32_t offset, std::span<uint8_t> out) const {
    constexpr uint32_t kSelectorStep = 8;
    uint32_t at = (from & 0xffff) + offset;
    while (!out.empty()) {
        const auto selector = uint16_t((from >> 16) + (at >> 16) * kSelectorStep);
        const uint32_t size = std::min<uint32_t>(0x10000 - (at & 0xffff), uint32_t(out.size()));
        const uint8_t *bytes = _process.cpu().at(farPointer(selector, uint16_t(at)), size);
        if (!bytes)
            return false;
        std::copy_n(bytes, size, out.begin());
        out = out.subspan(size);
        at += size;
    }
    return true;
}

uint32_t Win16Gdi::setDibits(const Win16Process::Arguments &a) {
    constexpr uint32_t kHeaderSize = 40;
    Cpu16 &cpu = _process.cpu();
    const DeviceContext *dc = context(a.word(0));
    const FarPointer info = a.dword(10);
    if (!dc || cpu.read32(info) != kHeaderSize)
        return 0;
    const auto width = int32_t(cpu.read32(info + 4));
    const auto height = int32_t(cpu.read32(info + 8));
    const int bits = cpu.read16(info + 14);
    const uint32_t compression = cpu.read32(info + 16);
    const uint32_t used = cpu.read32(info + 32);
    if (width <= 0 || width > 0x7fff || height <= 0 || height > 0x7fff || (bits != 1 && bits != 4 && bits != 8) ||
        compression) {
        cpu.abort("SetDIBitsToDevice: a DIB of " + std::to_string(bits) + " bits, compression " +
                  std::to_string(compression) + ", isn't supported");
        return 0;
    }
    const size_t colors = used && used < (1u << bits) ? used : size_t(1) << bits;
    std::vector<uint8_t> slots = slotsOf(*dc, info + kHeaderSize, colors, a.word(11) != 0);
    slots.resize(256);

    const int toX = dc->origin.x + signedWord(a.word(1));
    const int toY = dc->origin.y + signedWord(a.word(2));
    const int fromX = signedWord(a.word(5));
    const int fromY = signedWord(a.word(6)); // from the bottom row, as the rows are stored
    const int firstRow = a.word(7);
    const int rows = std::min<int>(a.word(8), height - firstRow); // those at the pointer
    const Rect whole(toX, toY, toX + a.word(3), toY + a.word(4));
    Area clip = clipOf(*dc);
    clip.clip(whole);
    const uint32_t stride = uint32_t(width * bits + 31) / 32 * 4;
    std::vector<uint8_t> row(stride);
    for (int i = 0; i < rows; ++i) {
        const int y = whole.bottom - 1 - (firstRow + i - fromY);
        const Rect line(toX - fromX, y, toX - fromX + width, y + 1);
        if (!clip.intersects(line))
            continue;
        if (!readHuge(a.dword(9), uint32_t(i) * stride, row))
            break;
        for (Rect piece : clip.rects()) {
            piece.clip(line);
            for (int x = piece.left; x < piece.right; ++x) {
                const int column = x - line.left;
                const int shift = 8 - bits - column * bits % 8;
                const int value = row[size_t(column) * size_t(bits) / 8] >> shift & ((1 << bits) - 1);
                _screen.row(y)[x] = slots[size_t(value)];
            }
        }
    }
    _changed = true;
    return uint32_t(std::max(rows, 0));
}

void Win16Gdi::provideBitmaps() {
    _process.provide(kGdi, 443, "SetDIBitsToDevice", {2, 2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 2},
                     [this](const Win16Process::Arguments &a) { return setDibits(a); });
}

// Text.

// The closest font added by AddFontResource with that face, or Reluva's own
// at the height asked for.
Win16Gdi::Font Win16Gdi::makeFont(int height, int weight, bool italic, bool underline, bool strikeOut, uint8_t pitch,
                                  const std::string &face) const {
    Font f;
    // Above 0 it's the whole line's, below 0 without the room for accents.
    const auto off = [&](const WindowsFont &font) {
        const WindowsFont::Metrics &m = font.metrics();
        return std::abs(height < 0 ? m.height - m.internalLeading + height : m.height - height);
    };
    for (const FontFile &file : _fontFiles)
        for (const auto &font : file.fonts)
            if (!font->isVector() && text::equalsIgnoreCase(font->metrics().face, face) &&
                (!f.own || off(*font) < off(*f.own)))
                f.own = font;
    f.metrics = f.own ? f.own->metrics() : ownMetrics(height, pitch, face);
    if (weight >= kBoldWeight)
        f.metrics.weight = std::max(f.metrics.weight, weight);
    f.metrics.italic |= italic;
    f.metrics.underline |= underline;
    f.metrics.strikeOut |= strikeOut;
    return f;
}

WindowsFont::Metrics Win16Gdi::ownMetrics(int height, uint8_t pitch, const std::string &face) {
    constexpr int kUsualHeight = 16;
    WindowsFont::Metrics m;
    // In a line of 16: capitals of 10, 3 above them for accents, 3 below.
    const int line = std::clamp(height == 0 ? kUsualHeight : height < 0 ? -height * 16 / 13 : height, 6, 200);
    m.face = face.empty() ? "System" : face;
    m.height = line;
    m.ascent = line * 13 / 16;
    m.internalLeading = line * 3 / 16;
    m.averageWidth = std::max(4, line * 7 / 16);
    m.maxWidth = line;
    m.pitchAndFamily = (pitch & 3) == kFixedPitch ? 0 : 1; // set: not fixed
    m.firstChar = 32;
    m.lastChar = 255;
    m.defaultChar = '?';
    m.breakChar = ' ';
    return m;
}

font::RasterFont Win16Gdi::ownRaster(const WindowsFont::Metrics &m) {
    const bool fixed = !(m.pitchAndFamily & 1);
    return {.advance = std::max(4, m.averageWidth),
            .capHeight = std::max(4, m.ascent - m.internalLeading),
            .spacing = fixed ? font::Spacing::kFixed : font::Spacing::kProportional,
            .face = font::Face::kDefault,
            .weight = m.weight >= kBoldWeight ? font::Weight::kBold : font::Weight::kRegular};
}

int Win16Gdi::systemFontWidth(std::string_view text, text::CodePage page) {
    const WindowsFont::Metrics m = ownMetrics(kSystemHeight, 0, "");
    const font::RasterFont raster = ownRaster(m);
    int total = 0;
    for (const char c : text)
        if (uint8_t(c) >= ' ')
            total += raster.measure(text::codePageToUtf8({&c, 1}, page));
    return total;
}

Win16Gdi::Font &Win16Gdi::fontOf(const DeviceContext &dc) {
    Font *font = object<Font>(dc.state.font);
    return font ? *font : *object<Font>(stock(kSystemFont));
}

const Win16Gdi::Glyph &Win16Gdi::glyph(Font &font, uint8_t character) const {
    const auto [it, added] = font.glyphs.try_emplace(character);
    Glyph &g = it->second;
    if (!added)
        return g;
    const WindowsFont::Metrics &m = font.metrics;
    const auto put = [&](int x, int y) { g.pixels[size_t(y) * size_t(g.width) + size_t(x)] = 1; };
    if (font.own && (character < 0x80 || codePage == text::CodePage::kWindows1252)) {
        const bool bolder = m.weight >= kBoldWeight && font.own->metrics().weight < kBoldWeight;
        const int width = font.own->width(character);
        g.width = width + int(bolder);
        g.pixels.resize(size_t(g.width) * size_t(m.height));
        for (int y = 0; y < m.height; ++y)
            for (int x = 0; x < width; ++x)
                if (font.own->pixel(character, x, y)) {
                    put(x, y);
                    if (bolder)
                        put(x + 1, y);
                }
    } else if (character >= ' ') {
        const std::string utf8 = text::codePageToUtf8({reinterpret_cast<const char *>(&character), 1}, codePage);
        const bool fixed = !(m.pitchAndFamily & 1);
        const font::RasterFont raster = ownRaster(m);
        g.width = fixed ? m.averageWidth : raster.measure(utf8);
        g.pixels.resize(size_t(g.width) * size_t(m.height));
        Surface s;
        s.create(std::max(1, g.width), m.height, PixelFormat::kRGBA32);
        raster.draw(s, 0, m.internalLeading, utf8, Color{255, 255, 255}, Rect(0, 0, s.w, s.h));
        for (int y = 0; y < m.height; ++y)
            for (int x = 0; x < g.width; ++x)
                if (s.row(y)[x * 4])
                    put(x, y);
    }
    return g;
}

int Win16Gdi::width(Font &font, std::string_view text) {
    int total = 0;
    for (const char c : text)
        total += glyph(font, uint8_t(c)).width;
    return total;
}

Point Win16Gdi::measure(const DeviceContext &dc, std::string_view text) {
    Font &font = fontOf(dc);
    return {width(font, text), font.metrics.height};
}

// At a place on the screen.
void Win16Gdi::drawText(DeviceContext &dc, int x, int y, std::string_view text, uint8_t slot) {
    Font &font = fontOf(dc);
    const WindowsFont::Metrics &m = font.metrics;
    const Rect all(x, y, x + width(font, text), y + m.height);
    Area clip = clipOf(dc);
    clip.clip(all);
    if (clip.isEmpty())
        return;
    for (const char c : text) {
        const Glyph &g = glyph(font, uint8_t(c));
        for (Rect r : clip.rects()) {
            r.clip(Rect(x, y, x + g.width, y + m.height));
            for (int py = r.top; py < r.bottom; ++py)
                for (int px = r.left; px < r.right; ++px)
                    if (g.pixels[size_t(py - y) * size_t(g.width) + size_t(px - x)])
                        _screen.row(py)[px] = slot;
        }
        x += g.width;
    }
    const auto line = [&](int row) {
        Area a = clip;
        a.clip(Rect(all.left, row, all.right, row + 1));
        for (const Rect &r : a.rects())
            std::fill(_screen.row(row) + r.left, _screen.row(row) + r.right, slot);
    };
    if (m.underline)
        line(y + std::min(m.ascent + 1, m.height - 1));
    if (m.strikeOut)
        line(y + m.ascent * 2 / 3);
    _changed = true;
}

void Win16Gdi::text(DeviceContext &dc, int x, int y, std::string_view text, uint32_t color) {
    drawText(dc, dc.origin.x + x, dc.origin.y + y, text, slotOf(dc, color));
}

uint32_t Win16Gdi::textOut(DeviceContext &dc, int x, int y, std::string_view text) {
    const Point size = measure(dc, text);
    State &s = dc.state;
    if (s.align & kAlignUpdate)
        x = s.at.x, y = s.at.y;
    const uint16_t across = s.align & kAlignCenter;
    if (s.align & kAlignUpdate)
        s.at.x += across == kAlignCenter ? 0 : across == kAlignRight ? -size.x : size.x;
    x -= across == kAlignCenter ? size.x / 2 : across == kAlignRight ? size.x : 0;
    const uint16_t down = s.align & kAlignBaseline;
    y -= down == kAlignBaseline ? fontOf(dc).metrics.ascent : down == kAlignBottom ? size.y : 0;
    if (s.opaque)
        fill(dc, Rect(x, y, x + size.x, y + size.y), s.backColor);
    this->text(dc, x, y, text, s.textColor);
    return 1;
}

// The number of fonts added.
uint32_t Win16Gdi::addFonts(const std::string &path) {
    const std::string whole = _process.fullPath(path);
    const auto file = _process.mapPath ? _process.mapPath(whole, false) : std::nullopt;
    std::vector<uint8_t> data;
    std::vector<WindowsFont> fonts;
    if (!file || !readFile(*file, data) || readWindowsFonts(data, fonts))
        return 0;
    FontFile added;
    added.path = whole;
    for (WindowsFont &f : fonts)
        added.fonts.push_back(std::make_shared<const WindowsFont>(std::move(f)));
    _fontFiles.push_back(std::move(added));
    return uint32_t(_fontFiles.back().fonts.size());
}

bool Win16Gdi::removeFonts(const std::string &path) {
    const auto found = std::ranges::find(_fontFiles, _process.fullPath(path), &FontFile::path);
    if (found == _fontFiles.end())
        return false;
    _fontFiles.erase(found); // fonts made from it keep theirs
    return true;
}

void Win16Gdi::provideText() {
    _process.provide(kGdi, 56, "CreateFont", {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 4},
                     [this](const Win16Process::Arguments &a) -> uint32_t {
                         return addObject(makeFont(signedWord(a.word(0)), a.word(4), a.word(5) & 0xff, a.word(6) & 0xff,
                                                   a.word(7) & 0xff, uint8_t(a.word(12)), a.string(13)));
                     });
    _process.provide(kGdi, 119, "AddFontResource", {4},
                     [this](const Win16Process::Arguments &a) { return addFonts(a.string(0)); });
    _process.provide(kGdi, 136, "RemoveFontResource", {4},
                     [this](const Win16Process::Arguments &a) -> uint32_t { return removeFonts(a.string(0)); });
    const auto textAt = [this](FarPointer at, uint16_t length) {
        const uint8_t *bytes = _process.cpu().at(at, length);
        return bytes ? std::string(bytes, bytes + length) : std::string();
    };
    _process.provide(
        kGdi, 33, "TextOut", {2, 2, 2, 4, 2}, [this, textAt](const Win16Process::Arguments &a) -> uint32_t {
            DeviceContext *dc = context(a.word(0));
            return dc ? textOut(*dc, signedWord(a.word(1)), signedWord(a.word(2)), textAt(a.dword(3), a.word(4))) : 0;
        });
    _process.provide(kGdi, 91, "GetTextExtent", {2, 4, 2},
                     [this, textAt](const Win16Process::Arguments &a) -> uint32_t {
                         const DeviceContext *dc = context(a.word(0));
                         if (!dc)
                             return 0;
                         const Point size = measure(*dc, textAt(a.dword(1), a.word(2)));
                         return wordPair(size.x, size.y);
                     });
    // TEXTMETRIC: eight words, nine bytes, three words.
    _process.provide(kGdi, 93, "GetTextMetrics", {2, 4}, [this](const Win16Process::Arguments &a) -> uint32_t {
        constexpr uint32_t kSize = 31;
        const DeviceContext *dc = context(a.word(0));
        uint8_t *out = _process.cpu().at(a.dword(1), kSize);
        if (!dc || !out)
            return 0;
        const WindowsFont::Metrics &m = fontOf(*dc).metrics;
        for (const int v : {m.height, m.ascent, m.height - m.ascent, m.internalLeading, m.externalLeading,
                            m.averageWidth, m.maxWidth, m.weight}) {
            writeLE16(out, uint16_t(v));
            out += 2;
        }
        for (const uint8_t v : {uint8_t(m.italic), uint8_t(m.underline), uint8_t(m.strikeOut), m.firstChar, m.lastChar,
                                m.defaultChar, m.breakChar, m.pitchAndFamily, m.charset})
            *out++ = v;
        for (const uint16_t v : {0, 96, 96}) { // no overhang; dots to an inch
            writeLE16(out, v);
            out += 2;
        }
        return 1;
    });
}

} // namespace reluva::x86
