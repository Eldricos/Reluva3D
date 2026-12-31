// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Objects, device contexts, colours, lines and shapes.

#include "emulation/x86/win16_gdi.h"

#include "common/bytes.h"
#include "emulation/x86/win16_types.h"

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
constexpr uint16_t kDefaultBitmap = 17;  // what a context in memory starts with; not one programs can ask for

constexpr int kPatternSize = 8;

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
    constexpr int kSystemHeight = 16;
    constexpr int kFixedHeight = 12;
    const auto font = [&](uint16_t which, int height, bool fixed) {
        FontRequest request;
        request.numbers[0] = height;
        request.bytes.back() = fixed; // FIXED_PITCH
        put(which, makeFont(std::move(request)));
    };
    font(10, kFixedHeight, true);   // OEM_FIXED_FONT
    font(11, kFixedHeight, true);   // ANSI_FIXED_FONT
    font(12, kFixedHeight, false);  // ANSI_VAR_FONT
    font(13, kSystemHeight, false); // SYSTEM_FONT
    font(14, kSystemHeight, false); // DEVICE_DEFAULT_FONT
    font(16, kSystemHeight, true);  // SYSTEM_FIXED_FONT
    Palette p;
    p.entries.assign(windowsColors().begin(), windowsColors().end());
    for (size_t i = 0; i < p.entries.size(); ++i) // the display's first ten and last ten
        p.slots.push_back(uint8_t(i < 10 ? i : 236 + i));
    put(kDefaultPalette, std::move(p));
    Bitmap b;
    b.pixels.create(1, 1, PixelFormat::kCLUT8);
    b.mono = true;
    put(kDefaultBitmap, std::move(b));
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
    if (object<Bitmap>(handle)) {
        // One is in a single context at a time, and only in memory.
        if (!c->inMemory || (handle != stock(kDefaultBitmap) && std::ranges::any_of(_contexts, [&](const auto &entry) {
                                 return &entry.second != c && entry.second.state.bitmap == handle;
                             })))
            return 0;
        const uint16_t before = std::exchange(c->state.bitmap, handle);
        fitToBitmap(*c);
        return before;
    }
    if (const Area *clip = object<Area>(handle)) {
        c->state.clip = *clip; // a copy: the region may be deleted
        return complexity(*clip);
    }
    return 0;
}

// GetObject: a structure for each kind, or its size with nowhere to put it.
uint32_t Win16Gdi::describe(uint16_t handle, uint16_t room, FarPointer to) {
    std::vector<uint8_t> out;
    const auto word = [&](int v) {
        out.push_back(uint8_t(v));
        out.push_back(uint8_t(v >> 8));
    };
    if (const Pen *pen = object<Pen>(handle)) { // LOGPEN
        word(int(pen->style));
        word(pen->width);
        word(0);
        word(int(pen->color & 0xffff));
        word(int(pen->color >> 16));
    } else if (const Brush *brush = object<Brush>(handle)) { // LOGBRUSH
        constexpr int kNull = 1;
        constexpr int kPattern = 3;
        word(brush->null ? kNull : brush->pattern ? kPattern : 0);
        word(int(brush->color & 0xffff));
        word(int(brush->color >> 16));
        word(0);
    } else if (const Font *font = object<Font>(handle)) { // LOGFONT
        const FontRequest &r = font->request;
        for (const int v : r.numbers)
            word(v);
        out.insert(out.end(), r.bytes.begin(), r.bytes.end());
        constexpr size_t kFace = 32;
        const size_t start = out.size();
        out.insert(out.end(), r.face.begin(), r.face.begin() + ptrdiff_t(std::min(r.face.size(), kFace - 1)));
        out.resize(start + kFace);
    } else if (const Palette *palette = object<Palette>(handle)) {
        word(int(palette->entries.size()));
    } else if (const Bitmap *bitmap = object<Bitmap>(handle)) { // BITMAP
        const int bits = bitmap->mono ? 1 : 8;
        word(0);
        word(bitmap->pixels.w);
        word(bitmap->pixels.h);
        word((bitmap->pixels.w * bits + 15) / 16 * 2);
        word(1 | bits << 8); // planes, and bits a pixel
        word(0);
        word(0);
    }
    if (!to)
        return uint32_t(out.size());
    const size_t size = std::min<size_t>(out.size(), room);
    uint8_t *at = _process.cpu().at(to, uint32_t(size));
    if (!at)
        return 0;
    std::copy_n(out.begin(), size, at);
    return uint32_t(size);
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
            return s.pen == handle || s.brush == handle || s.font == handle || s.bitmap == handle;
        });
        return handle >= kFirstObject && !selected && _objects.erase(handle);
    });
    _process.provide(kGdi, 60, "CreatePatternBrush", {2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        const Bitmap *b = object<Bitmap>(a.word(0));
        if (!b || b->pixels.w < kPatternSize || b->pixels.h < kPatternSize)
            return 0;
        return addObject(Brush{.pattern = std::make_shared<Bitmap>(*b)}); // a copy: the bitmap may be deleted
    });
    _process.provide(kGdi, 82, "GetObject", {2, 2, 4}, [this](const Win16Process::Arguments &a) -> uint32_t {
        return describe(a.word(0), a.word(1), a.dword(2));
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
    if (!dc.inMemory && dc.layout != _layout && locate) {
        locate(dc);
        dc.layout = _layout;
    }
    return &dc;
}

// Its bitmap, which may have been deleted since it was saved, is what it may draw on.
void Win16Gdi::fitToBitmap(DeviceContext &dc) {
    if (!object<Bitmap>(dc.state.bitmap))
        dc.state.bitmap = stock(kDefaultBitmap);
    const Surface &pixels = targetOf(dc);
    dc.visible = Area(Rect(0, 0, pixels.w, pixels.h));
}

Surface &Win16Gdi::targetOf(const DeviceContext &dc) {
    return dc.inMemory ? object<Bitmap>(dc.state.bitmap)->pixels : _screen;
}

bool Win16Gdi::isMono(const DeviceContext &dc) {
    return dc.inMemory && object<Bitmap>(dc.state.bitmap)->mono;
}

Point Win16Gdi::toPixels(const DeviceContext &dc, Point p) {
    const State &s = dc.state;
    return {p.x - s.windowOrigin.x + s.viewportOrigin.x, p.y - s.windowOrigin.y + s.viewportOrigin.y};
}

Point Win16Gdi::toUnits(const DeviceContext &dc, Point p) {
    const State &s = dc.state;
    return {p.x - s.viewportOrigin.x + s.windowOrigin.x, p.y - s.viewportOrigin.y + s.windowOrigin.y};
}

Point Win16Gdi::toTarget(const DeviceContext &dc, Point p) {
    const Point at = toPixels(dc, p);
    return {at.x + dc.origin.x, at.y + dc.origin.y};
}

Rect Win16Gdi::toTarget(const DeviceContext &dc, const Rect &r) {
    const Point from = toTarget(dc, Point(r.left, r.top));
    const Point to = toTarget(dc, Point(r.right, r.bottom));
    return {from.x, from.y, to.x, to.y};
}

void Win16Gdi::clip(DeviceContext &dc, const Rect &r) {
    Rect pixels = toTarget(dc, r);
    pixels.translate(-dc.origin.x, -dc.origin.y);
    if (dc.state.clip)
        dc.state.clip->clip(pixels);
    else
        dc.state.clip = Area(pixels);
}

Area Win16Gdi::clipOf(const DeviceContext &dc) {
    Area clip = dc.visible;
    const Surface &target = targetOf(dc);
    clip.clip(Rect(0, 0, target.w, target.h));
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
    setter(4, "SetROP2", {2, 2}, [](State &s, const auto &a) -> uint32_t {
        constexpr uint16_t kLast = 16;
        return a.word(1) && a.word(1) <= kLast ? uint32_t(std::exchange(s.rop, int(a.word(1)))) : 0;
    });
    setter(7, "SetStretchBltMode", {2, 2},
           [](State &s, const auto &a) -> uint32_t { return uint32_t(std::exchange(s.stretch, int(a.word(1)))); });
    const auto pointOf = [](const auto &a) { return Point(signedWord(a.word(1)), signedWord(a.word(2))); };
    const auto pair = [](Point p) { return wordPair(p.x, p.y); };
    setter(11, "SetWindowOrg", {2, 2, 2},
           [=](State &s, const auto &a) { return pair(std::exchange(s.windowOrigin, pointOf(a))); });
    setter(13, "SetViewportOrg", {2, 2, 2},
           [=](State &s, const auto &a) { return pair(std::exchange(s.viewportOrigin, pointOf(a))); });
    setter(17, "OffsetViewportOrg", {2, 2, 2}, [=](State &s, const auto &a) {
        const Point by = pointOf(a);
        return pair(std::exchange(s.viewportOrigin, Point(s.viewportOrigin.x + by.x, s.viewportOrigin.y + by.y)));
    });
    const auto getter = [this](uint16_t ordinal, const char *name, auto get) {
        _process.provide(kGdi, ordinal, name, {2}, [this, get](const Win16Process::Arguments &a) -> uint32_t {
            const DeviceContext *dc = context(a.word(0));
            return dc ? get(dc->state) : 0;
        });
    };
    getter(75, "GetBkColor", [](const State &s) { return s.backColor; });
    getter(76, "GetBkMode", [](const State &s) { return s.opaque ? 2u : 1u; });
    getter(78, "GetCurrentPosition", [=](const State &s) { return pair(s.at); });
    getter(85, "GetROP2", [](const State &s) { return uint32_t(s.rop); });
    getter(88, "GetStretchBltMode", [](const State &s) { return uint32_t(s.stretch); });
    getter(90, "GetTextColor", [](const State &s) { return s.textColor; });
    getter(95, "GetViewportOrg", [=](const State &s) { return pair(s.viewportOrigin); });
    getter(97, "GetWindowOrg", [=](const State &s) { return pair(s.windowOrigin); });
    getter(345, "GetTextAlign", [](const State &s) { return uint32_t(s.align); });
    setter(3, "SetMapMode", {2, 2}, [this](State &, const auto &a) -> uint32_t {
        constexpr uint16_t kText = 1; // a unit is a pixel
        if (a.word(1) != kText)
            _process.cpu().abort("GDI's mapping mode " + std::to_string(a.word(1)) + " isn't supported");
        return kText;
    });

    // a * b / c, to the nearest; what doesn't fit is the lowest there is.
    _process.provide(kGdi, 128, "MulDiv", {2, 2, 2}, [](const Win16Process::Arguments &a) -> uint32_t {
        constexpr int kTooBig = -0x8000;
        const int by = signedWord(a.word(2));
        const int product = signedWord(a.word(0)) * signedWord(a.word(1));
        const int half = std::abs(by) / 2;
        const int result = by ? (std::abs(product) + half) / std::abs(by) * ((product < 0) != (by < 0) ? -1 : 1) : 0;
        return uint16_t(by && std::abs(result) <= 0x7fff ? result : kTooBig);
    });

    // Points between the program's units and pixels.
    const auto convert = [this](uint16_t ordinal, const char *name, Point (*by)(const DeviceContext &, Point)) {
        _process.provide(kGdi, ordinal, name, {2, 4, 2}, [this, by](const Win16Process::Arguments &a) -> uint32_t {
            const DeviceContext *dc = context(a.word(0));
            if (!dc)
                return 0;
            for (uint32_t i = 0; i < a.word(2); ++i) {
                const FarPointer at = a.dword(1) + i * 4;
                writePoint16(_process.cpu(), at, by(*dc, readPoint16(_process.cpu(), at)));
            }
            return 1;
        });
    };
    convert(67, "DPtoLP", toUnits);
    convert(99, "LPtoDP", toPixels);

    // In memory, with a bitmap of one pixel until it's given another.
    _process.provide(kGdi, 52, "CreateCompatibleDC", {2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        if (a.word(0) && !context(a.word(0)))
            return 0;
        const uint16_t handle = createContext();
        if (!handle)
            return 0;
        DeviceContext &dc = _contexts.at(handle);
        dc.inMemory = true;
        dc.state.bitmap = stock(kDefaultBitmap);
        fitToBitmap(dc);
        return handle;
    });
    _process.provide(kGdi, 68, "DeleteDC", {2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        const auto found = _contexts.find(a.word(0));
        if (found == _contexts.end() || !found->second.inMemory)
            return 0;
        _contexts.erase(found);
        return 1;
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
        if (dc->inMemory)
            fitToBitmap(*dc);
        return 1;
    });
    _process.provide(
        kGdi, 22, "IntersectClipRect", {2, 2, 2, 2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
            DeviceContext *dc = context(a.word(0));
            if (!dc)
                return 0;
            clip(*dc, Rect(signedWord(a.word(1)), signedWord(a.word(2)), signedWord(a.word(3)), signedWord(a.word(4))));
            return complexity(*dc->state.clip);
        });
    // What may be drawn on, as one rectangle.
    _process.provide(kGdi, 77, "GetClipBox", {2, 4}, [this](const Win16Process::Arguments &a) -> uint32_t {
        const DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        const Area clip = clipOf(*dc);
        const Rect r = clip.bounds();
        const Point from = toUnits(*dc, Point(r.left - dc->origin.x, r.top - dc->origin.y));
        writeRect16(_process.cpu(), a.dword(1),
                    clip.isEmpty() ? Rect() : Rect(from.x, from.y, from.x + r.width(), from.y + r.height()));
        return complexity(clip);
    });
    _process.provide(kGdi, 103, "PtVisible", {2, 2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        const DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        const Point p = toTarget(*dc, Point(signedWord(a.word(1)), signedWord(a.word(2))));
        return clipOf(*dc).contains(p.x, p.y);
    });
    _process.provide(kGdi, 104, "RectVisible", {2, 4}, [this](const Win16Process::Arguments &a) -> uint32_t {
        const DeviceContext *dc = context(a.word(0));
        return dc && clipOf(*dc).intersects(toTarget(*dc, readRect16(_process.cpu(), a.dword(1))));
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
// its entries have. In a bitmap of two colours the lighter half are white.
uint8_t Win16Gdi::slotOf(const DeviceContext &dc, uint32_t color, bool mono) {
    constexpr uint8_t kByIndex = 1;
    constexpr uint8_t kByColor = 2;
    const auto kind = uint8_t(color >> 24);
    const uint32_t rgb = color & 0xffffff;
    const Palette *p = kind == kByIndex || kind == kByColor ? object<Palette>(dc.state.palette) : nullptr;
    if (mono) {
        const size_t entry = color & 0xffff;
        const uint32_t c = kind != kByIndex ? rgb : p && entry < p->entries.size() ? p->entries[entry] : 0;
        return distance(c, 0xffffff) < distance(c, 0);
    }
    if (kind == kByIndex || kind == kByColor) {
        if (!p || p->entries.empty())
            return 0;
        const size_t entry = kind == kByIndex ? color & 0xffff : nearestOf(p->entries, rgb);
        if (entry >= p->entries.size())
            return 0;
        return entry < p->slots.size() ? p->slots[entry] : _palette.nearest(p->entries[entry] & 0xffffff);
    }
    return ownSlot(rgb);
}

uint8_t Win16Gdi::ownSlot(uint32_t rgb) const {
    if (_palette.allSlots())
        return _palette.nearest(rgb);
    const size_t own = nearestOf(windowsColors(), rgb);
    return uint8_t(own < 10 ? own : 236 + own);
}

// A pattern of two colours has the context's: its text's for 0, and its
// background's for 1. Into a bitmap of two, only the background is white.
Win16Gdi::Ink Win16Gdi::inkOf(const DeviceContext &dc, uint16_t brush) {
    Ink ink;
    const Brush *b = object<Brush>(brush);
    ink.none = !b || b->null;
    if (ink.none)
        return ink;
    if (!b->pattern) {
        ink.colors[0] = slotOf(dc, b->color);
        return ink;
    }
    ink.pattern = &b->pattern->pixels;
    if (b->pattern->mono) {
        ink.colors = {slotOf(dc, dc.state.textColor), slotOf(dc, dc.state.backColor)};
        return ink;
    }
    const uint8_t back = slotOf(dc, dc.state.backColor, false);
    for (size_t i = 0; i < ink.colors.size(); ++i)
        ink.colors[i] = isMono(dc) ? uint8_t(i == back) : uint8_t(i);
    return ink;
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
    _process.provide(kGdi, 154, "GetNearestColor", {2, 4}, [this](const Win16Process::Arguments &a) -> uint32_t {
        const DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0xffffffff;
        const uint8_t slot = slotOf(*dc, a.dword(1));
        return isMono(*dc) ? slot * 0xffffffu : _palette.colors()[slot] & 0xffffff;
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

// With SetROP2's way of putting a pen's or a brush's colour over what's there.
void Win16Gdi::draw(DeviceContext &dc, const shapes::Region &region, const Ink &ink) {
    const Area clip = clipOf(dc);
    Surface &target = targetOf(dc);
    const uint8_t op = shapes::rasterOpOf(dc.state.rop);
    const uint8_t mask = isMono(dc) ? 1 : 0xff;
    region.emit([&](int y, int x0, int x1) {
        for (const Rect &r : clip.rects()) {
            if (y < r.top || y >= r.bottom)
                continue;
            uint8_t *row = target.row(y);
            for (int x = std::max(x0, r.left); x < std::min(x1, r.right); ++x)
                row[x] = uint8_t(shapes::rasterOp3(op, ink.at(x, y), 0, row[x]) & mask);
        }
    });
    drawn(dc);
}

void Win16Gdi::fill(DeviceContext &dc, const Rect &r, uint32_t color) {
    Area a = clipOf(dc);
    a.clip(toTarget(dc, r));
    Surface &target = targetOf(dc);
    const uint8_t slot = slotOf(dc, color);
    for (const Rect &piece : a.rects())
        for (int y = piece.top; y < piece.bottom; ++y)
            std::fill(target.row(y) + piece.left, target.row(y) + piece.right, slot);
    drawn(dc);
}

void Win16Gdi::fillWithBrush(DeviceContext &dc, const Rect &r, uint16_t brush) {
    constexpr uint8_t kPattern = 0xf0; // PATCOPY
    const Brush *b = object<Brush>(brush);
    if (b && !b->null && !b->pattern)
        fill(dc, r, b->color);
    else if (b && !b->null)
        combine(dc, r, brush, kPattern);
}

// A brush over what's there, by a raster operation with no source.
void Win16Gdi::combine(DeviceContext &dc, const Rect &r, uint16_t brush, uint8_t op) {
    const Ink ink = inkOf(dc, brush);
    if (shapes::usesPattern(op) && ink.none)
        return;
    Area a = clipOf(dc);
    a.clip(toTarget(dc, r));
    Surface &target = targetOf(dc);
    const uint8_t mask = isMono(dc) ? 1 : 0xff;
    for (const Rect &piece : a.rects())
        for (int y = piece.top; y < piece.bottom; ++y) {
            uint8_t *row = target.row(y);
            for (int x = piece.left; x < piece.right; ++x)
                row[x] = uint8_t(shapes::rasterOp3(op, ink.at(x, y), 0, row[x]) & mask);
        }
    drawn(dc);
}

void Win16Gdi::frame(DeviceContext &dc, const Rect &r, uint32_t color) {
    fill(dc, Rect(r.left, r.top, r.right, r.top + 1), color);
    fill(dc, Rect(r.left, r.bottom - 1, r.right, r.bottom), color);
    fill(dc, Rect(r.left, r.top, r.left + 1, r.bottom), color);
    fill(dc, Rect(r.right - 1, r.top, r.right, r.bottom), color);
}

void Win16Gdi::invert(DeviceContext &dc, const Rect &r) {
    constexpr uint8_t kInvert = 0x55; // which swaps each of Windows' colours for its opposite
    combine(dc, r, 0, kInvert);
}

void Win16Gdi::picture(DeviceContext &dc, int x, int y, int width, int height, std::span<const uint8_t> rgba) {
    const Area clip = clipOf(dc);
    const Point corner = toTarget(dc, Point(x, y));
    Surface &target = targetOf(dc);
    for (int row = 0; row < height; ++row)
        for (int column = 0; column < width; ++column) {
            const uint8_t *from = &rgba[(size_t(row) * size_t(width) + size_t(column)) * 4];
            const Point at(corner.x + column, corner.y + row);
            if (from[3] && clip.contains(at.x, at.y))
                target.row(at.y)[at.x] = slotOf(dc, from[0] | uint32_t(from[1]) << 8 | uint32_t(from[2]) << 16);
        }
    drawn(dc);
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
    _process.provide(kGdi, 19, "LineTo", {2, 2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        const Point to(signedWord(a.word(1)), signedWord(a.word(2)));
        drawOutline(*dc, {std::exchange(dc->state.at, to), to}, false);
        return 1;
    });
    _process.provide(kGdi, 36, "Polygon", {2, 4, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        DeviceContext *dc = context(a.word(0));
        const uint16_t count = a.word(2);
        if (!dc || count < 2 || !_process.cpu().at(a.dword(1), uint32_t(count) * 4))
            return 0;
        std::vector<Point> points;
        for (uint32_t i = 0; i < count; ++i)
            points.push_back(readPoint16(_process.cpu(), a.dword(1) + i * 4));
        drawInside(*dc, points);
        drawOutline(*dc, std::move(points), true);
        return 1;
    });
    // Its right and bottom edges are inside the corner given.
    _process.provide(kGdi, 27, "Rectangle", {2, 2, 2, 2, 2}, [this](const Win16Process::Arguments &a) -> uint32_t {
        DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        const int left = signedWord(a.word(1));
        const int top = signedWord(a.word(2));
        const int right = signedWord(a.word(3)) - 1;
        const int bottom = signedWord(a.word(4)) - 1;
        std::vector<Point> corners = {{left, top}, {right, top}, {right, bottom}, {left, bottom}};
        drawInside(*dc, corners);
        drawOutline(*dc, std::move(corners), true);
        return 1;
    });
    _process.provide(kGdi, 29, "PatBlt", {2, 2, 2, 2, 2, 4}, [this](const Win16Process::Arguments &a) -> uint32_t {
        DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        const int x = signedWord(a.word(1));
        const int y = signedWord(a.word(2));
        // A width or height below 0 goes the other way.
        const int width = signedWord(a.word(3));
        const int height = signedWord(a.word(4));
        const Rect r(std::min(x, x + width), std::min(y, y + height), std::max(x, x + width), std::max(y, y + height));
        combine(*dc, r, dc->state.brush, uint8_t(a.dword(5) >> 16));
        return 1;
    });
}

void Win16Gdi::drawOutline(DeviceContext &dc, std::vector<Point> points, bool closed) {
    const Pen *pen = object<Pen>(dc.state.pen);
    if (!pen || pen->style == shapes::PenStyle::kNull)
        return;
    for (Point &p : points)
        p = toTarget(dc, p);
    shapes::Region region(clipOf(dc).bounds());
    shapes::stroke(points, closed, pen->width, pen->style, region);
    Ink ink;
    ink.colors[0] = slotOf(dc, pen->color);
    draw(dc, region, ink);
}

void Win16Gdi::drawInside(DeviceContext &dc, const std::vector<Point> &points) {
    const Ink ink = inkOf(dc, dc.state.brush);
    if (ink.none)
        return;
    std::vector<Point> inside;
    for (const Point p : points)
        inside.push_back(toTarget(dc, p));
    shapes::Region region(clipOf(dc).bounds());
    const int all = int(points.size());
    shapes::fill(inside, {&all, 1}, false, region);
    draw(dc, region, ink);
}

} // namespace reluva::x86
