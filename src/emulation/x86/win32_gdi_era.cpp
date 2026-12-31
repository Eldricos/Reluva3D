// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GDI32 as games of Windows 3.1's time use it, for processes that ask
// (Win32Process::useEraGdi), as Microsoft's API documentation describes it.

#include "emulation/x86/win32_gdi_era.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

namespace reluva::x86 {

using namespace gdi;

namespace {

constexpr const char *kGdi = "GDI32.dll";
constexpr const char *kUser = "USER32.dll";
constexpr uint32_t kStockObjects = 0x28000;
constexpr uint32_t kNullBrush = kStockObjects + 5;
constexpr uint32_t kWhitePen = kStockObjects + 6;
constexpr uint32_t kNullPen = kStockObjects + 8;
constexpr uint32_t kHatched = 2; // BS_HATCHED
constexpr uint32_t kPattern = 3; // BS_PATTERN
constexpr uint32_t kTransparent = 1;
constexpr uint32_t kClrInvalid = 0xffffffffu;
constexpr uint32_t kWmPaletteChanged = 0x311;
// A COLORREF's top byte: an index into the context's palette, or its nearest colour.
constexpr uint32_t kPaletteIndex = 1;
constexpr uint32_t kPaletteRgb = 2;
constexpr uint32_t kMostPoints = 0x10000;

int signedArg(const Cpu &c, int i) {
    return int32_t(c.arg(i));
}

std::vector<Point> readPoints(const Cpu &c, uint32_t at, uint32_t count) {
    std::vector<Point> points;
    if (count > kMostPoints || !c.valid(at, count * 8))
        return points;
    for (uint32_t i = 0; i < count; ++i)
        points.emplace_back(int32_t(c.read32(at + i * 8)), int32_t(c.read32(at + i * 8 + 4)));
    return points;
}

std::optional<Rect> readRect(const Cpu &c, uint32_t at) {
    if (!c.valid(at, 16))
        return std::nullopt;
    return Rect(int32_t(c.read32(at)), int32_t(c.read32(at + 4)), int32_t(c.read32(at + 8)),
                int32_t(c.read32(at + 12)));
}

void writeRect(Cpu &c, uint32_t at, const Rect &r) {
    c.write32(at, uint32_t(r.left));
    c.write32(at + 4, uint32_t(r.top));
    c.write32(at + 8, uint32_t(r.right));
    c.write32(at + 12, uint32_t(r.bottom));
}

// Writes a POINT, if there's somewhere to.
void writePoint(Cpu &c, uint32_t at, int x, int y) {
    if (at && c.valid(at, 8)) {
        c.write32(at, uint32_t(x));
        c.write32(at + 4, uint32_t(y));
    }
}

Rect ordered(Rect r) {
    if (r.left > r.right)
        std::swap(r.left, r.right);
    if (r.top > r.bottom)
        std::swap(r.top, r.bottom);
    return r;
}

shapes::Region filled(const Rect &r, const Rect &area) {
    shapes::Region region(area);
    for (int y = std::max(r.top, area.top); y < std::min(r.bottom, area.bottom); ++y)
        region.add(y, r.left, r.right);
    return region;
}

} // namespace

void Win32Process::useEraGdi() {
    if (_era)
        return;
    _era = std::make_shared<EraGdi>(*this);
    _era->addShapes();
    _era->addBrushes();
    _era->addBitmaps();
    _era->addContexts();
    _era->addPalettes();
    _era->addText();
}

Win32Process::EraGdi::EraGdi(Win32Process &owner) : process(owner) {
    colors = std::make_shared<std::vector<uint32_t>>(palette.colors().begin(), palette.colors().end());
}

void Win32Process::EraGdi::shareColors(GdiBitmapObject &o) const {
    o.colors = colors;
    o.bitmap.system = true;
    // The state outlives the bitmaps: both are the process's.
    o.bitmap.pixelOf = [this](uint32_t ref) { return uint32_t(palette.nearest(ref)); };
    o.bitmap.colorOf = [table = colors](uint32_t v) { return (*table)[v & 0xff]; };
}

void Win32Process::EraGdi::colorsChanged() {
    std::copy(palette.colors().begin(), palette.colors().end(), colors->begin());
    process._systemPalette = *colors;
    for (const auto &[window, surface] : process._windowSurfaces)
        if (surface.bitmap.system)
            process.drawnOn(kWindowDeviceContexts | (window & 0xffff));
}

uint32_t Win32Process::EraGdi::resolve(const DeviceContext &dc, uint32_t ref) const {
    if (ref >> 24 != kPaletteIndex)
        return ref & 0xffffff;
    const uint32_t index = ref & 0xffff;
    const auto found = process._palettes.find(dc.palette);
    if (found != process._palettes.end())
        return index < found->second.size() ? found->second[index] & 0xffffff : 0;
    return index < windowsColors().size() ? windowsColors()[index] : 0;
}

uint32_t Win32Process::EraGdi::pixelFor(const DeviceContext &dc, const GdiBitmap &b, uint32_t ref) const {
    if (b.system && ref >> 24 == kPaletteIndex) {
        // The entry's own slot, whatever colour it has been animated to.
        const auto found = slots.find(dc.palette);
        if (found != slots.end() && (ref & 0xffff) < found->second.size())
            return found->second[ref & 0xffff];
    }
    if (b.monochrome) // the ink's colour is 0 unless it's the background's
        return resolve(dc, ref) == resolve(dc, dc.backColor) || resolve(dc, ref) == 0xffffff ? 1 : 0;
    return b.pixelOf ? b.pixelOf(resolve(dc, ref)) : 0;
}

Rect Win32Process::EraGdi::area(const DeviceContext &dc) {
    if (!dc.target)
        return {};
    Rect r(0, 0, dc.target->width, dc.target->height);
    if (dc.clip) {
        r = Rect(std::max(0, (*dc.clip)[0]), std::max(0, (*dc.clip)[1]), std::min(r.right, (*dc.clip)[2]),
                 std::min(r.bottom, (*dc.clip)[3]));
        if (r.right < r.left || r.bottom < r.top)
            r = {};
    }
    return r;
}

std::function<std::optional<uint32_t>(int, int)> Win32Process::EraGdi::solid(const DeviceContext &dc,
                                                                             uint32_t ref) const {
    const uint32_t pixel = pixelFor(dc, *dc.target, ref);
    return [pixel](int, int) { return std::optional(pixel); };
}

std::function<std::optional<uint32_t>(int, int)> Win32Process::EraGdi::brushAt(const DeviceContext &dc,
                                                                               uint32_t brush) const {
    const auto nothing = [](int, int) { return std::optional<uint32_t>(); };
    if (!dc.target)
        return nothing;
    const auto pattern = process.object<PatternBrush>(brush);
    if (!pattern) {
        const auto color = process.brushColor(brush, false);
        return color ? solid(dc, *color) : nothing;
    }
    const uint32_t text = pixelFor(dc, *dc.target, dc.textColor);
    const uint32_t back = pixelFor(dc, *dc.target, dc.backColor);
    const auto within = [](int v, int size) { return size_t((v % size + size) % size); };
    if (pattern->style == kHatched) {
        const uint32_t line = pixelFor(dc, *dc.target, pattern->color);
        return [=, x0 = dc.brushX, y0 = dc.brushY, clear = dc.backMode == kTransparent](int x, int y) {
            if (pattern->hatch[within(y - y0, 8)] & 0x80 >> within(x - x0, 8))
                return std::optional(line);
            return clear ? std::optional<uint32_t>() : std::optional(back);
        };
    }
    std::vector<uint32_t> pixels(pattern->pixels.size());
    for (size_t i = 0; i < pixels.size(); ++i)
        pixels[i] =
            pattern->monochrome ? (pattern->pixels[i] ? back : text) : pixelFor(dc, *dc.target, pattern->pixels[i]);
    return [=, pixels = std::move(pixels), x0 = dc.brushX, y0 = dc.brushY, w = pattern->width, h = pattern->height](
               int x, int y) { return std::optional(pixels[within(y - y0, h) * size_t(w) + within(x - x0, w)]); };
}

BlitOptions Win32Process::EraGdi::optionsFor(const DeviceContext &to, const DeviceContext *from) const {
    BlitOptions options;
    if (!to.target)
        return options;
    const Rect r = area(to);
    options.clip = std::array<int, 4>{r.left, r.top, r.right, r.bottom};
    options.pattern = brushAt(to, to.brush);
    const GdiBitmap &b = *to.target;
    if (!from || !from->target || from->target->monochrome == b.monochrome)
        return options;
    if (from->target->monochrome) {
        // 0 is drawn in the text colour, 1 in the background's.
        options.convert = [text = pixelFor(to, b, to.textColor), back = pixelFor(to, b, to.backColor)](uint32_t v) {
            return v ? back : text;
        };
    } else {
        // The source's background colour becomes 1, all others 0: how masks are made.
        const uint32_t back = pixelFor(*from, *from->target, from->backColor);
        options.convert = [back](uint32_t v) { return v == back ? 1u : 0u; };
    }
    return options;
}

std::function<uint32_t(uint32_t)> Win32Process::EraGdi::paletteSlots(Cpu &c, const DeviceContext &dc, uint32_t info,
                                                                     const DibHeader &h) const {
    const auto found = slots.find(dc.palette);
    if (h.bits > 8 || found == slots.end())
        return nullptr;
    std::vector<uint32_t> table(size_t(1) << h.bits);
    const size_t used = h.colorsUsed ? std::min<size_t>(h.colorsUsed, table.size()) : table.size();
    for (size_t i = 0; i < used; ++i) {
        const uint32_t entry = c.read16(info + h.size + 2 * uint32_t(i));
        table[i] = entry < found->second.size() ? found->second[entry] : 0;
    }
    return [table = std::move(table)](uint32_t v) { return table[v & (table.size() - 1)]; };
}

Point Win32Process::EraGdi::placeText(DeviceContext &dc, int x, int y, int width, int height, int ascent) {
    if (dc.textAlign & 1) { // TA_UPDATECP: from the pen, which moves past the text
        x = dc.penX;
        y = dc.penY;
        dc.penX += (dc.textAlign & 6) == 2 ? -width : (dc.textAlign & 6) == 6 ? 0 : width;
    }
    if ((dc.textAlign & 6) == 6) // TA_CENTER
        x -= width / 2;
    else if (dc.textAlign & 2) // TA_RIGHT
        x -= width;
    if ((dc.textAlign & 24) == 24) // TA_BASELINE
        y -= ascent;
    else if (dc.textAlign & 8) // TA_BOTTOM
        y -= height;
    return {toX(dc, x), toY(dc, y)};
}

void Win32Process::EraGdi::paint(Cpu &c, const DeviceContext &dc, const shapes::Region &region,
                                 const std::function<std::optional<uint32_t>(int, int)> &colorAt, uint8_t op,
                                 const shapes::Region *except) const {
    if (!dc.target)
        return;
    const GdiBitmap &b = *dc.target;
    const uint32_t mask = b.bits == 32 ? 0xffffffffu : (1u << b.bits) - 1;
    region.emit(
        [&](int y, int x0, int x1) {
            for (int x = x0; x < x1; ++x)
                if (const auto color = colorAt(x, y)) {
                    const uint32_t was = op == 0xf0 ? 0 : readPixel(c, b, x, y);
                    writePixel(c, b, x, y, shapes::rasterOp3(op, *color, 0, was) & mask);
                }
        },
        except);
}

Win32Process::EraGdi::PenLook Win32Process::EraGdi::penOf(const DeviceContext &dc) const {
    if (const auto pen = process.object<Pen>(dc.pen)) {
        const uint32_t style = std::min(pen->style & 0xf, uint32_t(shapes::PenStyle::kInsideFrame));
        return {shapes::PenStyle(style), int(std::clamp(pen->width, 1u, 0x4000u)), pen->color};
    }
    if (dc.pen == kNullPen)
        return {shapes::PenStyle::kNull, 1, 0};
    return {shapes::PenStyle::kSolid, 1, dc.pen == kWhitePen ? 0xffffffu : 0};
}

void Win32Process::EraGdi::outline(Cpu &c, uint32_t handle, std::span<const Point> points, bool closed) {
    const DeviceContext &dc = process.deviceContext(handle);
    if (!dc.target)
        return;
    const PenLook pen = penOf(dc);
    shapes::Region region(area(dc));
    shapes::stroke(points, closed, pen.width, pen.style, region);
    paint(c, dc, region, solid(dc, pen.color), shapes::rasterOpOf(int(dc.rop2)));
    process.drawnOn(handle);
}

void Win32Process::EraGdi::figure(Cpu &c, uint32_t handle, std::span<const Point> points, std::span<const int> counts) {
    const DeviceContext &dc = process.deviceContext(handle);
    if (!dc.target)
        return;
    const PenLook pen = penOf(dc);
    shapes::Region border(area(dc));
    size_t start = 0;
    for (const int count : counts) {
        shapes::stroke(points.subspan(start, size_t(count)), true, pen.width, pen.style, border);
        start += size_t(count);
    }
    shapes::Region inside(area(dc));
    shapes::fill(points, counts, dc.winding, inside);
    const uint8_t op = shapes::rasterOpOf(int(dc.rop2));
    paint(c, dc, inside, brushAt(dc, dc.brush), op, &border);
    paint(c, dc, border, solid(dc, pen.color), op);
    process.drawnOn(handle);
}

void Win32Process::EraGdi::addShapes() {
    Win32Process &p = process;
    const auto clamped = [](int v) { return std::clamp(v, -shapes::kMaxCoordinate, shapes::kMaxCoordinate); };
    const auto device = [clamped](const DeviceContext &dc, Point at) {
        return Point(clamped(toX(dc, clamped(at.x))), clamped(toY(dc, clamped(at.y))));
    };
    const auto deviceRect = [device](Cpu &c, const DeviceContext &dc) {
        const Point a = device(dc, {signedArg(c, 1), signedArg(c, 2)});
        const Point b = device(dc, {signedArg(c, 3), signedArg(c, 4)});
        return ordered({a.x, a.y, b.x, b.y});
    };

    p.stdcall(kGdi, "MoveToEx", 4, [this](Cpu &c) {
        DeviceContext &dc = process.deviceContext(c.arg(0));
        writePoint(c, c.arg(3), dc.penX, dc.penY);
        dc.penX = signedArg(c, 1);
        dc.penY = signedArg(c, 2);
        return 1u;
    });
    p.stdcall(kGdi, "GetCurrentPositionEx", 2, [this](Cpu &c) {
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        writePoint(c, c.arg(1), dc.penX, dc.penY);
        return 1u;
    });
    p.stdcall(kGdi, "LineTo", 3, [this, device](Cpu &c) {
        DeviceContext &dc = process.deviceContext(c.arg(0));
        const Point to(signedArg(c, 1), signedArg(c, 2));
        const Point line[] = {device(dc, {dc.penX, dc.penY}), device(dc, to)};
        dc.penX = to.x;
        dc.penY = to.y;
        outline(c, c.arg(0), line, false);
        return 1u;
    });
    const auto placed = [this, device](Cpu &c, uint32_t count) {
        std::vector<Point> points = readPoints(c, c.arg(1), count);
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        for (Point &at : points)
            at = device(dc, at);
        return points;
    };
    p.stdcall(kGdi, "Polyline", 3, [this, placed](Cpu &c) {
        const std::vector<Point> points = placed(c, c.arg(2));
        if (points.size() < 2)
            return 0u;
        outline(c, c.arg(0), points, false);
        return 1u;
    });
    p.stdcall(kGdi, "Polygon", 3, [this, placed](Cpu &c) {
        const std::vector<Point> points = placed(c, c.arg(2));
        if (points.size() < 2)
            return 0u;
        const int counts[] = {int(points.size())};
        figure(c, c.arg(0), points, counts);
        return 1u;
    });
    // PolyPolygon(dc, points, counts, how many)
    p.stdcall(kGdi, "PolyPolygon", 4, [this, placed](Cpu &c) {
        if (c.arg(3) == 0 || c.arg(3) > kMostPoints || !c.valid(c.arg(2), c.arg(3) * 4))
            return 0u;
        std::vector<int> counts;
        uint32_t total = 0;
        for (uint32_t i = 0; i < c.arg(3); ++i) {
            const uint32_t count = c.read32(c.arg(2) + i * 4);
            if (count < 2 || count > kMostPoints - total)
                return 0u;
            counts.push_back(int(count));
            total += count;
        }
        const std::vector<Point> points = placed(c, total);
        if (points.empty())
            return 0u;
        figure(c, c.arg(0), points, counts);
        return 1u;
    });
    const auto bounded = [this](Cpu &c, const std::vector<Point> &points) {
        const int counts[] = {int(points.size())};
        figure(c, c.arg(0), points, counts);
        return 1u;
    };
    // Rectangle, Ellipse(dc, left, top, right, bottom); RoundRect's corners after.
    p.stdcall(kGdi, "Rectangle", 5, [this, deviceRect, bounded](Cpu &c) {
        const Rect r = deviceRect(c, process.deviceContext(c.arg(0)));
        if (r.isEmpty())
            return 1u;
        return bounded(c, {{r.left, r.top}, {r.right - 1, r.top}, {r.right - 1, r.bottom - 1}, {r.left, r.bottom - 1}});
    });
    p.stdcall(kGdi, "Ellipse", 5, [this, deviceRect, bounded](Cpu &c) {
        const Rect r = deviceRect(c, process.deviceContext(c.arg(0)));
        return r.isEmpty() ? 1u : bounded(c, shapes::ellipse(r));
    });
    p.stdcall(kGdi, "RoundRect", 7, [this, deviceRect, bounded, clamped](Cpu &c) {
        const Rect r = deviceRect(c, process.deviceContext(c.arg(0)));
        const auto corner = [&](int i) { return std::abs(clamped(signedArg(c, i))); };
        return r.isEmpty() ? 1u : bounded(c, shapes::roundRect(r, corner(5), corner(6)));
    });
    // Arc, Pie, Chord(dc, left, top, right, bottom, from x, y, to x, y)
    const auto curve = [this, device, deviceRect](Cpu &c) {
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        const Rect r = deviceRect(c, dc);
        if (r.isEmpty())
            return std::pair(r, std::vector<Point>());
        return std::pair(r, shapes::arc(r, device(dc, {signedArg(c, 5), signedArg(c, 6)}),
                                        device(dc, {signedArg(c, 7), signedArg(c, 8)})));
    };
    p.stdcall(kGdi, "Arc", 9, [this, curve](Cpu &c) {
        outline(c, c.arg(0), curve(c).second, false);
        return 1u;
    });
    p.stdcall(kGdi, "Chord", 9, [curve, bounded](Cpu &c) { return bounded(c, curve(c).second); });
    p.stdcall(kGdi, "Pie", 9, [curve, bounded](Cpu &c) {
        auto [r, points] = curve(c);
        points.emplace_back((r.left + r.right - 1) / 2, (r.top + r.bottom - 1) / 2);
        return bounded(c, points);
    });

    const auto setPixel = [this, device](Cpu &c) {
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        const Point at = device(dc, {signedArg(c, 1), signedArg(c, 2)});
        if (!dc.target || !area(dc).contains(at))
            return kClrInvalid;
        const uint32_t v = pixelFor(dc, *dc.target, c.arg(3));
        writePixel(c, *dc.target, at.x, at.y, v);
        process.drawnOn(c.arg(0));
        return dc.target->colorOf ? dc.target->colorOf(v) : v;
    };
    p.stdcall(kGdi, "SetPixel", 4, setPixel);
    p.stdcall(kGdi, "SetPixelV", 4, [setPixel](Cpu &c) { return setPixel(c) == kClrInvalid ? 0u : 1u; });
    p.stdcall(kGdi, "GetPixel", 3, [this, device](Cpu &c) {
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        const Point at = device(dc, {signedArg(c, 1), signedArg(c, 2)});
        if (!dc.target || !area(dc).contains(at))
            return kClrInvalid;
        const uint32_t v = readPixel(c, *dc.target, at.x, at.y);
        return dc.target->colorOf ? dc.target->colorOf(v) : v;
    });
    // ExtFloodFill(dc, x, y, colour, FLOODFILLSURFACE for all of that
    // colour, or FLOODFILLBORDER for all up to it), and FloodFill, the latter.
    const auto flood = [this, device](Cpu &c, bool surface) {
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        const Point from = device(dc, {signedArg(c, 1), signedArg(c, 2)});
        const Rect all = area(dc);
        if (!dc.target || !all.contains(from))
            return 0u;
        const GdiBitmap &b = *dc.target;
        const uint32_t color = pixelFor(dc, b, c.arg(3));
        const auto takes = [&](Point at) { return (readPixel(c, b, at.x, at.y) == color) == surface; };
        if (!takes(from))
            return 0u;
        std::vector<bool> seen(size_t(all.width()) * size_t(all.height()));
        const auto visit = [&](std::vector<Point> &queue, Point at) {
            if (!all.contains(at))
                return;
            const size_t i = size_t(at.y - all.top) * size_t(all.width()) + size_t(at.x - all.left);
            if (seen[i] || !takes(at))
                return;
            seen[i] = true;
            queue.push_back(at);
        };
        shapes::Region region(all);
        std::vector<Point> queue;
        visit(queue, from);
        while (!queue.empty()) {
            const Point at = queue.back();
            queue.pop_back();
            region.add(at.y, at.x, at.x + 1);
            visit(queue, {at.x - 1, at.y});
            visit(queue, {at.x + 1, at.y});
            visit(queue, {at.x, at.y - 1});
            visit(queue, {at.x, at.y + 1});
        }
        paint(c, dc, region, brushAt(dc, dc.brush), 0xf0);
        process.drawnOn(c.arg(0));
        return 1u;
    };
    p.stdcall(kGdi, "ExtFloodFill", 5, [flood](Cpu &c) { return flood(c, c.arg(4) == 1); });
    p.stdcall(kGdi, "FloodFill", 4, [flood](Cpu &c) { return flood(c, false); });
}

void Win32Process::EraGdi::addBrushes() {
    Win32Process &p = process;
    const auto colorArg = [](uint32_t ref) { return ref >> 24 > kPaletteRgb ? ref & 0xffffff : ref; };
    p.stdcall(kGdi, "CreateSolidBrush", 1,
              [this, colorArg](Cpu &c) { return process.addHandle(std::make_shared<SolidBrush>(colorArg(c.arg(0)))); });
    p.stdcall(kGdi, "CreatePen", 3, [this, colorArg](Cpu &c) {
        return process.addHandle(std::make_shared<Pen>(c.arg(0), c.arg(1), colorArg(c.arg(2))));
    });
    // LOGPEN: the style, the width in a POINT, the colour.
    p.stdcall(kGdi, "CreatePenIndirect", 1, [this, colorArg](Cpu &c) {
        const uint32_t at = c.arg(0);
        if (!c.valid(at, 16))
            return 0u;
        return process.addHandle(std::make_shared<Pen>(c.read32(at), c.read32(at + 4), colorArg(c.read32(at + 12))));
    });
    const auto hatched = [this, colorArg](uint32_t style, uint32_t color) {
        if (style > 5)
            return 0u;
        auto brush = std::make_shared<PatternBrush>(kHatched, colorArg(color));
        brush->hatch = shapes::hatch(int(style));
        return process.addHandle(std::move(brush));
    };
    p.stdcall(kGdi, "CreateHatchBrush", 2, [hatched](Cpu &c) { return hatched(c.arg(0), c.arg(1)); });
    const auto patterned = [this](Cpu &c, const GdiBitmap &b) {
        auto brush = std::make_shared<PatternBrush>(kPattern, 0);
        brush->width = b.width;
        brush->height = b.height;
        brush->monochrome = b.monochrome;
        for (int y = 0; y < b.height; ++y)
            for (int x = 0; x < b.width; ++x) {
                const uint32_t v = readPixel(c, b, x, y);
                brush->pixels.push_back(b.monochrome || !b.colorOf ? v : b.colorOf(v));
            }
        return process.addHandle(std::move(brush));
    };
    const auto ofBitmap = [this, patterned](Cpu &c, uint32_t bitmap) {
        const auto found = process._bitmaps.find(bitmap);
        return found == process._bitmaps.end() ? 0u : patterned(c, found->second.bitmap);
    };
    p.stdcall(kGdi, "CreatePatternBrush", 1, [ofBitmap](Cpu &c) { return ofBitmap(c, c.arg(0)); });
    // CreateDIBPatternBrushPt(packed DIB, usage): a header, its colours, its pixels.
    p.stdcall(kGdi, "CreateDIBPatternBrushPt", 2, [this, patterned](Cpu &c) {
        const uint32_t info = c.arg(0);
        if (!c.valid(info, 40) || c.arg(1) == kDibPalColors)
            return 0u;
        const DibHeader h = readDibHeader(c, info);
        if (!supportedDib(h, true) || h.width > 1024 || std::abs(h.height) > 1024)
            return 0u;
        const uint32_t count = h.bits > 8 ? 0 : h.colorsUsed ? std::min(h.colorsUsed, 1u << h.bits) : 1u << h.bits;
        const uint32_t masks = h.compression == kBiRgb ? 0 : 12;
        const uint32_t pixels = info + h.size + masks + count * 4;
        if (!c.valid(info, h.size + masks + count * 4) ||
            !c.valid(pixels, uint32_t(strideOf(h.width, h.bits) * std::abs(h.height))))
            return 0u;
        std::vector<uint32_t> table;
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t q = c.read32(info + h.size + i * 4);
            table.push_back((q >> 16 & 0xff) | (q & 0xff00) | (q & 0xff) << 16);
        }
        return patterned(c, process
                                .makeBitmap(h.width, std::abs(h.height), h.bits, h.height > 0, dibMasks(c, info, h),
                                            std::move(table), pixels)
                                .bitmap);
    });
    // GetDIBColorTable(dc, first, count, RGBQUADs): of the DIB section of 8
    // bits or fewer selected into the context; the entries written.
    p.stdcall(kGdi, "GetDIBColorTable", 4, [this](Cpu &c) {
        const auto dc = process._deviceContexts.find(c.arg(0));
        if (dc == process._deviceContexts.end())
            return 0u;
        const auto found = process._bitmaps.find(dc->second.bitmap);
        if (found == process._bitmaps.end() || !found->second.dibSection || !found->second.colors)
            return 0u;
        const std::vector<uint32_t> &colors = *found->second.colors;
        uint32_t n = 0;
        for (; n < c.arg(2) && uint64_t(c.arg(1)) + n < colors.size() && c.valid(c.arg(3) + 4 * n, 4); ++n) {
            const uint32_t ref = colors[c.arg(1) + n];
            c.write32(c.arg(3) + 4 * n, (ref >> 16 & 0xff) | (ref & 0xff00) | (ref & 0xff) << 16);
        }
        return n;
    });
    // LOGBRUSH: the style, the colour, and a hatch or a bitmap.
    p.stdcall(kGdi, "CreateBrushIndirect", 1, [this, colorArg, hatched, ofBitmap](Cpu &c) {
        const uint32_t at = c.arg(0);
        if (!c.valid(at, 12))
            return 0u;
        switch (c.read32(at)) {
        case 0:
            return process.addHandle(std::make_shared<SolidBrush>(colorArg(c.read32(at + 4))));
        case 1:
            return kNullBrush;
        case kHatched:
            return hatched(c.read32(at + 8), c.read32(at + 4));
        case kPattern:
            return ofBitmap(c, c.read32(at + 8));
        default:
            return 0u;
        }
    });
    p.stdcall(kGdi, "SetBrushOrgEx", 4, [this](Cpu &c) {
        DeviceContext &dc = process.deviceContext(c.arg(0));
        writePoint(c, c.arg(3), dc.brushX, dc.brushY);
        dc.brushX = signedArg(c, 1);
        dc.brushY = signedArg(c, 2);
        return 1u;
    });

    // PatBlt(dc, x, y, width, height, rop), any operation without a source;
    // and USER32's rectangles, with a brush or a system colour's index + 1.
    const auto rectangle = [this](Cpu &c, uint32_t handle, const Rect &logical, uint8_t op,
                                  std::optional<uint32_t> brush) {
        const DeviceContext &dc = process.deviceContext(handle);
        if (!dc.target)
            return 1u;
        const Rect r =
            ordered({toX(dc, logical.left), toY(dc, logical.top), toX(dc, logical.right), toY(dc, logical.bottom)});
        const auto system = brush && *brush && *brush < 0x100 ? process.brushColor(*brush, true) : std::nullopt;
        const auto black = [](int, int) { return std::optional(0u); };
        // Black and white are colours, not all bits clear and set.
        std::function<std::optional<uint32_t>(int, int)> color = black;
        if (op == 0x00 || op == 0xff) {
            color = solid(dc, op ? 0xffffff : 0);
            op = 0xf0;
        } else if (system) {
            color = solid(dc, *system);
        } else if (shapes::usesPattern(op)) {
            color = brushAt(dc, brush.value_or(dc.brush));
        }
        paint(c, dc, filled(r, area(dc)), color, op);
        process.drawnOn(handle);
        return 1u;
    };
    p.stdcall(kGdi, "PatBlt", 6, [rectangle](Cpu &c) {
        const auto op = uint8_t(c.arg(5) >> 16);
        if (shapes::usesSource(op))
            return 0u;
        const int x = signedArg(c, 1);
        const int y = signedArg(c, 2);
        return rectangle(c, c.arg(0),
                         {x, y, within(int64_t(x) + signedArg(c, 3)), within(int64_t(y) + signedArg(c, 4))}, op,
                         std::nullopt);
    });
    p.stdcall(kUser, "FillRect", 3, [rectangle](Cpu &c) {
        const auto r = readRect(c, c.arg(1));
        return r ? rectangle(c, c.arg(0), *r, 0xf0, c.arg(2)) : 0u;
    });
    p.stdcall(kUser, "InvertRect", 2, [rectangle](Cpu &c) {
        const auto r = readRect(c, c.arg(1));
        return r ? rectangle(c, c.arg(0), *r, 0x55, std::nullopt) : 0u;
    });
    p.stdcall(kUser, "FrameRect", 3, [rectangle](Cpu &c) {
        const auto r = readRect(c, c.arg(1));
        if (!r || r->isEmpty())
            return 0u;
        for (const Rect &side :
             {Rect(r->left, r->top, r->right, r->top + 1), Rect(r->left, r->bottom - 1, r->right, r->bottom),
              Rect(r->left, r->top, r->left + 1, r->bottom), Rect(r->right - 1, r->top, r->right, r->bottom)})
            rectangle(c, c.arg(0), side, 0xf0, c.arg(2));
        return 1u;
    });
}

void Win32Process::EraGdi::addBitmaps() {
    Win32Process &p = process;
    const auto keep = [this](GdiBitmapObject o) {
        if (!o.block)
            return 0u;
        const uint32_t handle = process._nextGdiObject++;
        process._bitmaps[handle] = std::move(o);
        return handle;
    };
    // A bitmap of the display's kind, or of 1 bit; black.
    const auto make = [this](int width, int height, int bits) {
        GdiBitmapObject o;
        if (width <= 0 || height <= 0 || width > 0x8000 || height > 0x8000 ||
            int64_t(strideOf(width, bits)) * height > kLargestBitmap)
            return o;
        const std::array<uint32_t, 3> masks = bits == 16 ? std::array<uint32_t, 3>{0xf800, 0x07e0, 0x001f}
                                                         : std::array<uint32_t, 3>{0xff0000, 0xff00, 0xff};
        std::vector<uint32_t> table;
        if (bits == 1)
            table = {0, 0xffffff};
        else if (bits <= 8)
            table.assign(windowsColors().begin(), windowsColors().begin() + 16);
        o = process.makeBitmap(width, height, bits, false, masks, std::move(table));
        if (!o.block)
            return o;
        std::memset(process._cpu.memory().data() + o.block, 0, size_t(o.bitmap.pitch) * size_t(height));
        o.bitmap.monochrome = bits == 1;
        if (bits == 8 && palettized())
            shareColors(o);
        return o;
    };
    // Rows padded to 16 bits, as CreateBitmap and SetBitmapBits have them.
    const auto copyRows = [](Cpu &c, const GdiBitmap &b, uint32_t bits, uint32_t size) {
        const auto row = uint32_t((b.width * b.bits + 15) / 16 * 2);
        uint32_t copied = 0;
        for (int y = 0; y < b.height && copied + row <= size && c.valid(bits + copied, row); ++y, copied += row)
            std::memmove(c.memory().data() + b.memory + uint32_t(y * b.pitch), c.memory().data() + bits + copied, row);
        return copied;
    };
    const auto create = [make, keep, copyRows](Cpu &c, int width, int height, uint32_t depth, uint32_t bits) {
        if (depth != 1 && depth != 4 && depth != 8 && depth != 16 && depth != 24 && depth != 32)
            return 0u;
        GdiBitmapObject o = make(width, height, int(depth));
        if (o.block && bits)
            copyRows(c, o.bitmap, bits, UINT32_MAX);
        return keep(std::move(o));
    };
    // CreateBitmap(width, height, planes, bits a pixel, bits)
    p.stdcall(kGdi, "CreateBitmap", 5, [create](Cpu &c) {
        return c.arg(2) == 1 ? create(c, signedArg(c, 0), signedArg(c, 1), c.arg(3), c.arg(4)) : 0u;
    });
    // BITMAP: its type, width, height, bytes a row, planes, bits a pixel, bits.
    p.stdcall(kGdi, "CreateBitmapIndirect", 1, [create](Cpu &c) {
        const uint32_t at = c.arg(0);
        if (!c.valid(at, 24) || c.read16(at + 16) != 1)
            return 0u;
        return create(c, int32_t(c.read32(at + 4)), int32_t(c.read32(at + 8)), c.read16(at + 18), c.read32(at + 20));
    });
    p.stdcall(kGdi, "CreateDiscardableBitmap", 3, [call = p.provided(kGdi, "CreateCompatibleBitmap")](Cpu &c) {
        uint32_t result = 0;
        if (Error e = c.call(call, {c.arg(0), c.arg(1), c.arg(2)}, result))
            c.abort(e.message);
        return result;
    });
    p.stdcall(kGdi, "SetBitmapBits", 3, [this, copyRows](Cpu &c) {
        const auto found = process._bitmaps.find(c.arg(0));
        return found == process._bitmaps.end() ? 0u : copyRows(c, found->second.bitmap, c.arg(2), c.arg(1));
    });

    // Some of a DIB's scan lines, `lines` from `first`, onto a bitmap of a
    // context: the one selected into it, or another. `x`, `y` is where the
    // DIB's (fromX, fromY) goes, measured from the bottom for a bottom-up one.
    struct Lines {
        uint32_t bits;
        uint32_t info;
        uint32_t usage;
        uint32_t first;
        uint32_t lines;
    };
    const auto draw = [this](Cpu &c, const DeviceContext &dc, const GdiBitmap &to, const Lines &from, Rect place,
                             Point source, BlitOptions options) {
        if (!c.valid(from.info, 40))
            return 0u;
        const DibHeader h = readDibHeader(c, from.info);
        const int whole = std::abs(h.height);
        if (!supportedDib(h, true) || from.first >= uint32_t(whole))
            return 0u;
        const int lines = int(std::min(from.lines, uint32_t(whole) - from.first));
        if (!lines || !c.valid(from.bits, uint32_t(strideOf(h.width, h.bits) * lines)))
            return 0u;
        std::vector<uint32_t> table;
        const auto logical = process._palettes.find(dc.palette);
        const uint32_t count = h.bits > 8 ? 0 : h.colorsUsed ? std::min(h.colorsUsed, 1u << h.bits) : 1u << h.bits;
        for (uint32_t i = 0; i < count; ++i) {
            if (from.usage == kDibPalColors) {
                const uint32_t entry = c.read16(from.info + h.size + i * 2);
                const bool known = logical != process._palettes.end() && entry < logical->second.size();
                table.push_back(known ? logical->second[entry] & 0xffffff : 0);
            } else {
                const uint32_t q = c.read32(from.info + h.size + i * 4);
                table.push_back((q >> 16 & 0xff) | (q & 0xff00) | (q & 0xff) << 16);
            }
        }
        const GdiBitmapObject part = process.makeBitmap(h.width, lines, h.bits, h.height > 0, dibMasks(c, from.info, h),
                                                        std::move(table), from.bits);
        if (from.usage == kDibPalColors && to.system)
            options.convert = paletteSlots(c, dc, from.info, h);
        // The part's top row, among the whole DIB's from the top.
        const int top = h.height > 0 ? whole - int(from.first) - lines : int(from.first);
        const int fromTop = h.height > 0 ? whole - source.y - place.height() : source.y;
        const int skipped = std::max(0, top - fromTop);
        const int end = std::min(place.height(), top + lines - fromTop);
        if (skipped < end)
            blit(c, to, place.left, place.top + skipped, place.width(), end - skipped, &part.bitmap, source.x,
                 fromTop + skipped - top, place.width(), end - skipped, 0xcc0020, options);
        return uint32_t(lines);
    };
    // SetDIBitsToDevice(dc, x, y, width, height, source x, y, first, lines, bits, info, usage)
    p.stdcall(kGdi, "SetDIBitsToDevice", 12, [this, draw](Cpu &c) {
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        if (!dc.target)
            return c.arg(8);
        const int x = toX(dc, signedArg(c, 1));
        const int y = toY(dc, signedArg(c, 2));
        const uint32_t drawn = draw(c, dc, *dc.target, {c.arg(9), c.arg(10), c.arg(11), c.arg(7), c.arg(8)},
                                    {x, y, within(int64_t(x) + signedArg(c, 3)), within(int64_t(y) + signedArg(c, 4))},
                                    {signedArg(c, 5), signedArg(c, 6)}, optionsFor(dc, nullptr));
        process.drawnOn(c.arg(0));
        return drawn;
    });
    // SetDIBits(dc, bitmap, first, lines, bits, info, usage)
    const auto setBits = [this, draw](Cpu &c, uint32_t handle, uint32_t bitmap, const Lines &from) {
        const auto found = process._bitmaps.find(bitmap);
        if (found == process._bitmaps.end() || !c.valid(from.info, 40))
            return 0u;
        const DibHeader h = readDibHeader(c, from.info);
        const GdiBitmap &to = found->second.bitmap;
        const int height = std::abs(h.height);
        // The DIB's lower left corner goes to the bitmap's.
        return draw(c, process.deviceContext(handle), to, from, {0, to.height - height, h.width, to.height}, {0, 0},
                    {});
    };
    p.stdcall(kGdi, "SetDIBits", 7, [setBits](Cpu &c) {
        return setBits(c, c.arg(0), c.arg(1), {c.arg(4), c.arg(5), c.arg(6), c.arg(2), c.arg(3)});
    });
    // CreateDIBitmap(dc, header, CBM_INIT, bits, info, usage): of the display's kind.
    const auto fromDib = [this, make, keep, setBits](Cpu &c, uint32_t dc, uint32_t header, uint32_t bits, uint32_t info,
                                                     uint32_t usage) {
        if (!c.valid(header, 40))
            return 0u;
        const DibHeader h = readDibHeader(c, header);
        const int height = h.height == INT32_MIN ? 0 : std::abs(h.height);
        const int depth =
            process.screenBits == 8 || process.screenBits == 16 || process.screenBits == 24 ? process.screenBits : 32;
        const uint32_t bitmap = keep(make(h.width, height, depth));
        if (bitmap && bits)
            setBits(c, dc, bitmap, {bits, info, usage, 0, uint32_t(height)});
        return bitmap;
    };
    p.stdcall(kGdi, "CreateDIBitmap", 6, [fromDib](Cpu &c) {
        return fromDib(c, c.arg(0), c.arg(1), c.arg(2) & 4 ? c.arg(3) : 0, c.arg(4), c.arg(5));
    });
    // LoadBitmapA(module, name or id): the program's own; Windows' are none.
    p.stdcall(kUser, "LoadBitmapA", 2, [this, fromDib](Cpu &c) {
        constexpr uint32_t kBitmapResource = 2;
        for (const auto &module : process._modules) {
            if (!c.arg(0) || module->base != c.arg(0))
                continue;
            const auto [info, size] =
                process.resourceData(*module, process.findModuleResource(*module, kBitmapResource, c.arg(1)));
            if (size < 40 || !c.valid(info, size))
                return 0u;
            const DibHeader h = readDibHeader(c, info);
            const uint32_t count = h.bits > 8 ? 0 : h.colorsUsed ? h.colorsUsed : 1u << h.bits;
            return count > 256 ? 0u : fromDib(c, 0, info, info + h.size + count * 4, info, 0);
        }
        return 0u;
    });
}

void Win32Process::EraGdi::addContexts() {
    Win32Process &p = process;
    // SaveDC(dc): how many are saved now. RestoreDC(dc, that number, or -1 for the last)
    p.stdcall(kGdi, "SaveDC", 1, [this](Cpu &c) {
        std::vector<DeviceContext> &stack = saved[c.arg(0)];
        if (stack.size() >= 1024)
            return 0u;
        stack.push_back(process.deviceContext(c.arg(0)));
        return uint32_t(stack.size());
    });
    p.stdcall(kGdi, "RestoreDC", 2, [this](Cpu &c) {
        std::vector<DeviceContext> &stack = saved[c.arg(0)];
        const int which = signedArg(c, 1) < 0 ? int(stack.size()) + signedArg(c, 1) : signedArg(c, 1) - 1;
        if (which < 0 || which >= int(stack.size()))
            return 0u;
        process.deviceContext(c.arg(0)) = stack[size_t(which)];
        stack.resize(size_t(which));
        return 1u;
    });
    p.stdcall(kGdi, "DeleteDC", 1, [this](Cpu &c) {
        saved.erase(c.arg(0));
        return process._deviceContexts.erase(c.arg(0)) ? 1u : 0u;
    });
    // Only MM_TEXT, a unit a pixel.
    p.stdcall(kGdi, "SetMapMode", 2, [](Cpu &c) { return c.arg(1) == 1 ? 1u : 0u; });
    p.stdcall(kGdi, "GetMapMode", 1, [](Cpu &) { return 1u; });
    const auto origin = [this](Cpu &c, int DeviceContext::*x, int DeviceContext::*y, bool move) {
        DeviceContext &dc = process.deviceContext(c.arg(0));
        writePoint(c, c.arg(3), dc.*x, dc.*y);
        dc.*x = signedArg(c, 1) + (move ? dc.*x : 0);
        dc.*y = signedArg(c, 2) + (move ? dc.*y : 0);
        return 1u;
    };
    p.stdcall(kGdi, "SetViewportOrgEx", 4,
              [=](Cpu &c) { return origin(c, &DeviceContext::viewportX, &DeviceContext::viewportY, false); });
    p.stdcall(kGdi, "OffsetViewportOrgEx", 4,
              [=](Cpu &c) { return origin(c, &DeviceContext::viewportX, &DeviceContext::viewportY, true); });
    p.stdcall(kGdi, "OffsetWindowOrgEx", 4,
              [=](Cpu &c) { return origin(c, &DeviceContext::originX, &DeviceContext::originY, true); });
    p.stdcall(kGdi, "GetViewportOrgEx", 2, [this](Cpu &c) {
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        writePoint(c, c.arg(1), dc.viewportX, dc.viewportY);
        return 1u;
    });
    p.stdcall(kGdi, "GetWindowOrgEx", 2, [this](Cpu &c) {
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        writePoint(c, c.arg(1), dc.originX, dc.originY);
        return 1u;
    });

    // IntersectClipRect(dc, left, top, right, bottom); GetClipBox(dc,
    // RECT*): NULLREGION (1) for nothing, SIMPLEREGION (2).
    p.stdcall(kGdi, "IntersectClipRect", 5, [this](Cpu &c) {
        DeviceContext &dc = process.deviceContext(c.arg(0));
        const Rect r = ordered(
            {toX(dc, signedArg(c, 1)), toY(dc, signedArg(c, 2)), toX(dc, signedArg(c, 3)), toY(dc, signedArg(c, 4))});
        const Rect was = area(dc);
        dc.clip = std::array<int, 4>{std::max(r.left, was.left), std::max(r.top, was.top), std::min(r.right, was.right),
                                     std::min(r.bottom, was.bottom)};
        return area(dc).isEmpty() ? 1u : 2u;
    });
    p.stdcall(kGdi, "GetClipBox", 2, [this](Cpu &c) {
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        if (!c.valid(c.arg(1), 16))
            return 0u;
        const Rect r = area(dc);
        writeRect(c, c.arg(1), {r.left - toX(dc, 0), r.top - toY(dc, 0), r.right - toX(dc, 0), r.bottom - toY(dc, 0)});
        return r.isEmpty() ? 1u : 2u;
    });
    p.stdcall(kGdi, "CreateRectRgnIndirect", 1, [this](Cpu &c) {
        const auto r = readRect(c, c.arg(0));
        if (!r)
            return 0u;
        const uint32_t handle = process._nextGdiObject++;
        process._regions[handle] = {r->left, r->top, r->right, r->bottom};
        return handle;
    });

    const auto modes = [this](const char *set, const char *get, auto read, auto write) {
        process.stdcall(kGdi, set, 2, [this, read, write](Cpu &c) {
            DeviceContext &dc = process.deviceContext(c.arg(0));
            const uint32_t was = read(dc);
            return write(dc, c.arg(1)) ? was : 0u;
        });
        process.stdcall(kGdi, get, 1, [this, read](Cpu &c) { return read(process.deviceContext(c.arg(0))); });
    };
    modes(
        "SetROP2", "GetROP2", [](const DeviceContext &dc) { return dc.rop2; },
        [](DeviceContext &dc, uint32_t v) { return v >= 1 && v <= 16 && (dc.rop2 = v); });
    modes(
        "SetPolyFillMode", "GetPolyFillMode", [](const DeviceContext &dc) { return dc.winding ? 2u : 1u; },
        [](DeviceContext &dc, uint32_t v) {
            if (v == 1 || v == 2)
                dc.winding = v == 2;
            return v == 1 || v == 2;
        });
    const auto color = [modes](const char *set, const char *get, uint32_t DeviceContext::*field) {
        modes(
            set, get, [field](const DeviceContext &dc) { return dc.*field; },
            [field](DeviceContext &dc, uint32_t v) {
                dc.*field = v >> 24 > kPaletteRgb ? v & 0xffffff : v;
                return true;
            });
    };
    color("SetTextColor", "GetTextColor", &DeviceContext::textColor);
    color("SetBkColor", "GetBkColor", &DeviceContext::backColor);
    p.stdcall(kGdi, "GetBkMode", 1, [this](Cpu &c) { return process.deviceContext(c.arg(0)).backMode; });
    p.stdcall(kGdi, "GetTextAlign", 1, [this](Cpu &c) { return process.deviceContext(c.arg(0)).textAlign; });
    p.stdcall(kGdi, "GetStretchBltMode", 1, [this](Cpu &c) { return process.deviceContext(c.arg(0)).stretchMode; });

    p.stdcall(kGdi, "GetDeviceCaps", 2, [this, before = p.provided(kGdi, "GetDeviceCaps")](Cpu &c) {
        switch (c.arg(1)) {
        case 2:
            return 1u; // TECHNOLOGY: DT_RASDISPLAY
        case 24:
            if (palettized())
                return uint32_t(windowsColors().size()); // NUMCOLORS
            break;
        case 38: // RASTERCAPS: blits, bitmaps over 64 KB, DIBs, stretching, floods; a palette
            return 0x2e99u | (palettized() ? 0x100u : 0u);
        case 106:
            return palettized() ? uint32_t(windowsColors().size()) : 0u; // NUMRESERVED
        case 108:
            return palettized() ? 18u : uint32_t(process.screenBits); // COLORRES
        default:
            break;
        }
        uint32_t result = 0;
        if (Error e = c.call(before, {c.arg(0), c.arg(1)}, result))
            c.abort(e.message);
        return result;
    });
}

void Win32Process::EraGdi::addPalettes() {
    Win32Process &p = process;
    p.stdcall(kGdi, "SelectPalette", 3, [this, before = p.provided(kGdi, "SelectPalette")](Cpu &c) {
        uint32_t result = 0;
        if (Error e = c.call(before, {c.arg(0), c.arg(1), c.arg(2)}, result))
            c.abort(e.message);
        else if (result)
            process.deviceContext(c.arg(0)).palettesBehind = c.arg(2) != 0;
        return result;
    });
    // RealizePalette(dc): the entries it has mapped. Windows are told when
    // that changed what the display shows.
    p.stdcall(kGdi, "RealizePalette", 1, [this](Cpu &c) {
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        const auto found = process._palettes.find(dc.palette);
        if (!palettized() || found == process._palettes.end())
            return 0u;
        SystemPalette::Realized realized = palette.realize(found->second, !dc.palettesBehind);
        const auto mapped = uint32_t(realized.slots.size());
        slots[dc.palette] = std::move(realized.slots);
        if (!realized.changed)
            return mapped;
        colorsChanged();
        if (_telling) // a window answering the message, whose own change is the last word
            return mapped;
        const uint32_t handle = c.arg(0);
        const uint32_t by = handle > kWindowDeviceContexts && handle <= kWindowDeviceContexts + 0xffff
                                ? 0x10000 | (handle & 0xffff)
                                : 0;
        std::vector<uint32_t> told;
        for (const auto &[window, w] : process._windows)
            if (!w.parent)
                told.push_back(window);
        _telling = true;
        for (const uint32_t window : told)
            process.sendAcrossThreads(window, kWmPaletteChanged, by, 0);
        _telling = false;
        return mapped;
    });
    // UnrealizeObject(palette): fitted in anew when next realized, as each is.
    p.stdcall(kGdi, "UnrealizeObject", 1, [](Cpu &) { return 1u; });
    p.stdcall(kGdi, "UpdateColors", 1, [](Cpu &) { return 1u; });
    p.stdcall(kGdi, "AnimatePalette", 4, [this, before = p.provided(kGdi, "AnimatePalette")](Cpu &c) {
        uint32_t result = 0;
        if (Error e = c.call(before, {c.arg(0), c.arg(1), c.arg(2), c.arg(3)}, result))
            c.abort(e.message);
        const auto entries = process._palettes.find(c.arg(0));
        const auto at = slots.find(c.arg(0));
        if (!result || at == slots.end())
            return result;
        bool changed = false;
        for (size_t i = c.arg(1); i < entries->second.size() && i - c.arg(1) < c.arg(2) && i < at->second.size(); ++i)
            if (entries->second[i] >> 24 & kPaletteReserved)
                changed |= palette.animate(at->second[i], entries->second[i]);
        if (changed)
            colorsChanged();
        return result;
    });
    // SetPaletteEntries, GetPaletteEntries(palette, first, count, entries);
    // with nowhere to write, how many there are.
    const auto entries = [this](Cpu &c, bool set) {
        const auto found = process._palettes.find(c.arg(0));
        if (found == process._palettes.end())
            return 0u;
        if (!c.arg(3))
            return set ? 0u : uint32_t(found->second.size());
        uint32_t n = 0;
        for (; n < c.arg(2) && uint64_t(c.arg(1)) + n < found->second.size() && c.valid(c.arg(3) + n * 4, 4); ++n) {
            uint32_t &entry = found->second[c.arg(1) + n];
            if (set)
                entry = c.read32(c.arg(3) + n * 4);
            else
                c.write32(c.arg(3) + n * 4, entry);
        }
        return n;
    };
    p.stdcall(kGdi, "SetPaletteEntries", 4, [entries](Cpu &c) { return entries(c, true); });
    p.stdcall(kGdi, "GetPaletteEntries", 4, [entries](Cpu &c) { return entries(c, false); });
    p.stdcall(kGdi, "ResizePalette", 2, [this](Cpu &c) {
        const auto found = process._palettes.find(c.arg(0));
        if (found == process._palettes.end() || c.arg(1) == 0 || c.arg(1) > 1024)
            return 0u;
        found->second.resize(c.arg(1));
        return 1u;
    });
    p.stdcall(kGdi, "GetSystemPaletteEntries", 4, [this](Cpu &c) {
        if (!palettized())
            return 0u;
        if (!c.arg(3))
            return 256u;
        uint32_t n = 0;
        for (; n < c.arg(2) && uint64_t(c.arg(1)) + n < 256 && c.valid(c.arg(3) + n * 4, 4); ++n)
            c.write32(c.arg(3) + n * 4, palette.colors()[c.arg(1) + n]);
        return n;
    });
    // SYSPAL_STATIC (1) or SYSPAL_NOSTATIC (2); SYSPAL_ERROR (0).
    p.stdcall(kGdi, "GetSystemPaletteUse", 1, [this](Cpu &) {
        return !palettized() ? 0u : palette.allSlots() ? 2u : 1u;
    });
    p.stdcall(kGdi, "SetSystemPaletteUse", 2, [this](Cpu &c) {
        if (!palettized() || c.arg(1) < 1 || c.arg(1) > 2)
            return 0u;
        const uint32_t was = palette.allSlots() ? 2 : 1;
        palette.setAllSlots(c.arg(1) == 2);
        colorsChanged();
        return was;
    });
    p.stdcall(kGdi, "GetNearestColor", 2, [this](Cpu &c) {
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        const uint32_t color = resolve(dc, c.arg(1));
        if (dc.target && dc.target->pixelOf && dc.target->colorOf)
            return dc.target->colorOf(dc.target->pixelOf(color));
        return palettized() ? palette.colors()[palette.nearest(color)] : color;
    });
}

void Win32Process::EraGdi::addText() {
    Win32Process &p = process;
    // LOGFONTA is CreateFontA's arguments, but for the bytes from italic on.
    p.stdcall(kGdi, "CreateFontIndirectA", 1, [this](Cpu &c) {
        const uint32_t at = c.arg(0);
        if (!c.valid(at, 60))
            return 0u;
        GdiFont f;
        f.height = process.cellHeight(int32_t(c.read32(at)));
        f.weight = int(c.read32(at + 16));
        f.charset = c.read8(at + 23);
        for (uint32_t i = 0; i < 32 && c.read8(at + 28 + i); ++i)
            f.face += char(c.read8(at + 28 + i));
        const uint32_t handle = process._nextGdiObject++;
        process._fonts[handle] = f;
        return handle;
    });
    // TEXTMETRICA, of the font text is drawn in.
    p.stdcall(kGdi, "GetTextMetricsA", 2, [this](Cpu &c) {
        const uint32_t out = c.arg(1);
        if (!c.valid(out, 53))
            return 0u;
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        const FontMetrics m = process.fontMetrics(dc);
        const uint32_t numbers[] = {uint32_t(m.height),
                                    uint32_t(m.ascent),
                                    uint32_t(m.descent),
                                    0, // leading, inside and outside
                                    0,
                                    uint32_t(m.average),
                                    uint32_t(m.greatest),
                                    uint32_t(process.fontOf(dc).weight),
                                    0,  // overhang
                                    96, // the display's dots to an inch
                                    96};
        for (uint32_t i = 0; i < std::size(numbers); ++i)
            c.write32(out + i * 4, numbers[i]);
        // First and last characters, the default and the break; not italic,
        // underlined or struck out; a fixed pitch; ANSI. In Japan: a modern
        // TrueType face of a fixed pitch, SHIFTJIS_CHARSET.
        const uint8_t pitchAndFamily = process.japanese() ? 0x36 : 0;
        const uint8_t charset = process.japanese() ? 0x80 : 0;
        const uint8_t bytes[] = {32, 255, '?', ' ', 0, 0, 0, pitchAndFamily, charset};
        for (uint32_t i = 0; i < std::size(bytes); ++i)
            c.write8(out + 44 + i, bytes[i]);
        return 1u;
    });
    // GetGlyphOutlineA(dc, character, format, GLYPHMETRICS*, room, out,
    // MAT2*): its pixels in black and white or in 5, 17 or 65 levels of grey,
    // each row whole DWORDs, top first; with no room, how much they take. Not
    // its outline's curves, nor turned or stretched.
    p.stdcall(kGdi, "GetGlyphOutlineA", 7, [this](Cpu &c) {
        constexpr uint32_t kFailed = 0xffffffffu; // GDI_ERROR
        const uint32_t format = c.arg(2);
        const uint32_t metrics = c.arg(3);
        const uint32_t room = c.arg(4);
        const uint32_t out = c.arg(5);
        const uint32_t matrix = c.arg(6);
        const uint32_t levels = format == 4 ? 4 : format == 5 ? 16 : format == 6 ? 64 : 1; // GGO_GRAY2, 4 and 8_BITMAP
        const bool known = format == 0 || format == 1 || levels > 1;                       // GGO_METRICS, GGO_BITMAP
        // FIXEDs of 1, 0, 0 and 1, as near as makes no odds: Galaxy Angel's
        // ones are 1 and 1/65536.
        const auto isNear = [&](uint32_t at, uint32_t whole) {
            return c.read32(matrix + at) - whole + 0x100u < 0x200u;
        };
        const bool isPlain =
            c.valid(matrix, 16) && isNear(0, 0x10000) && isNear(4, 0) && isNear(8, 0) && isNear(12, 0x10000);
        if (!known || !isPlain || !c.valid(metrics, 20)) {
            if (process.output)
                process.output("GetGlyphOutlineA: format " + std::to_string(format) +
                               (isPlain ? "" : ", turned or stretched") + " isn't there\n");
            return kFailed;
        }
        const GlyphPicture g = process.glyphPicture(process.deviceContext(c.arg(0)), c.arg(1) & 0xffff);
        // A character with nothing to draw has a box of one pixel.
        c.write32(metrics, uint32_t(std::max(g.width, 1)));
        c.write32(metrics + 4, uint32_t(std::max(g.height, 1)));
        c.write32(metrics + 8, uint32_t(g.left));
        c.write32(metrics + 12, uint32_t(g.top));
        c.write16(metrics + 16, uint16_t(g.advance));
        c.write16(metrics + 18, 0);
        if (format == 0)
            return 0u;
        const uint32_t width = uint32_t(g.width);
        const uint32_t height = uint32_t(g.height);
        const uint32_t pitch = levels > 1 ? (width + 3) / 4 * 4 : (width + 31) / 32 * 4;
        const uint32_t size = pitch * height;
        if (!room || !out)
            return size;
        if (room < size || !c.valid(out, size))
            return kFailed;
        for (uint32_t i = 0; i < size; ++i)
            c.write8(out + i, 0);
        for (uint32_t y = 0; y < height; ++y)
            for (uint32_t x = 0; x < width; ++x) {
                const uint32_t coverage = g.coverage[size_t(y) * width + x];
                const uint32_t at = out + y * pitch;
                if (levels > 1)
                    c.write8(at + x, uint8_t((coverage * levels + 127) / 255));
                else if (coverage >= 128)
                    c.write8(at + x / 8, uint8_t(c.read8(at + x / 8) | 0x80u >> (x & 7)));
            }
        return size;
    });
    // GetObjectType(object)
    p.stdcall(kGdi, "GetObjectType", 1, [this](Cpu &c) {
        const uint32_t object = c.arg(0);
        if (process._fonts.count(object))
            return 6u; // OBJ_FONT
        if (process._bitmaps.count(object))
            return 7u; // OBJ_BITMAP
        if (process._regions.count(object))
            return 8u; // OBJ_REGION
        if (process._palettes.count(object))
            return 5u; // OBJ_PAL
        if (process.isBrush(object))
            return 2u; // OBJ_BRUSH
        if (process.object<Pen>(object))
            return 1u; // OBJ_PEN
        if (const auto dc = process._deviceContexts.find(object); dc != process._deviceContexts.end())
            return dc->second.memory ? 10u : 3u; // OBJ_MEMDC, OBJ_DC
        process.setLastError(6);                 // ERROR_INVALID_HANDLE
        return 0u;
    });
    p.stdcall(kGdi, "GetTextFaceA", 3, [this](Cpu &c) {
        const std::string face = process.fontOf(process.deviceContext(c.arg(0))).face;
        if (c.arg(2) && (!c.arg(1) || !c.writeString(c.arg(2), face, c.arg(1))))
            return 0u;
        return uint32_t(c.arg(2) ? std::min<size_t>(face.size() + 1, c.arg(1)) : face.size() + 1);
    });
    p.stdcall(kGdi, "GetCharWidthA", 4, [this](Cpu &c) {
        const uint32_t last = process.japanese() ? 0xffff : 0xff;
        if (c.arg(2) < c.arg(1) || c.arg(2) > last || !c.valid(c.arg(3), (c.arg(2) - c.arg(1) + 1) * 4))
            return 0u;
        const DeviceContext &dc = process.deviceContext(c.arg(0));
        for (uint32_t i = 0; i <= c.arg(2) - c.arg(1); ++i)
            c.write32(c.arg(3) + i * 4, uint32_t(process.textWidth(dc, characterText(c.arg(1) + i))));
        return 1u;
    });

    // DrawTextA(dc, text, count or -1, RECT*, DT_ flags): the text's height.
    p.stdcall(kUser, "DrawTextA", 5, [this, output = p.provided(kGdi, "ExtTextOutA")](Cpu &c) {
        constexpr uint32_t kCenter = 1;
        constexpr uint32_t kRight = 2;
        constexpr uint32_t kVCenter = 4;
        constexpr uint32_t kBottom = 8;
        constexpr uint32_t kWordBreak = 0x10;
        constexpr uint32_t kSingleLine = 0x20;
        constexpr uint32_t kNoClip = 0x100;
        constexpr uint32_t kCalcRect = 0x400;
        constexpr uint32_t kNoPrefix = 0x800;
        const uint32_t dc = c.arg(0);
        const uint32_t flags = c.arg(4);
        auto r = readRect(c, c.arg(3));
        const auto count = c.arg(2) == ~0u ? size_t(-1) : size_t(c.arg(2));
        if (!r || (count != size_t(-1) && (count > 0x10000 || !c.valid(c.arg(1), uint32_t(count)))))
            return 0u;
        std::string text = c.string(c.arg(1));
        text.resize(std::min(text.size(), count));
        if (!(flags & kNoPrefix)) // "&" marks the letter after it; "&&" is one
            for (size_t i = 0; i < text.size(); ++i)
                if (text[i] == '&')
                    text.erase(i, 1);
        const DeviceContext &font = process.deviceContext(dc);
        const int height = process.fontMetrics(font).height;
        const auto widthOf = [&](std::string_view s) { return process.textWidth(font, s); };
        std::vector<std::string> lines(1);
        size_t breakAt = std::string::npos; // the last place the line can be broken; a space there goes
        bool wide = false;                  // the character before has two bytes
        for (size_t i = 0; i < text.size(); ++i) {
            if (!(flags & kSingleLine) && (text[i] == '\n' || text[i] == '\r')) {
                i += text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n';
                lines.emplace_back();
                breakAt = std::string::npos;
                continue;
            }
            // Between two characters if either has two bytes, else at spaces.
            const size_t bytes = text::characterBytes(process.codePage(), text, i);
            const size_t end = lines.back().size();
            if (text[i] == ' ' || (end && (bytes > 1 || wide)))
                breakAt = end;
            wide = bytes > 1;
            lines.back().append(text, i, bytes);
            i += bytes - 1;
            if (!(flags & kWordBreak) || (flags & kSingleLine) || breakAt == std::string::npos ||
                widthOf(lines.back()) <= r->width() || lines.back().size() == bytes)
                continue;
            // Too long: what's after the break goes to the next line.
            std::string rest = lines.back().substr(breakAt + (lines.back()[breakAt] == ' '));
            lines.back().resize(breakAt);
            lines.push_back(std::move(rest));
            breakAt = std::string::npos;
        }
        const int total = int(lines.size()) * height;
        if (flags & kCalcRect) {
            int longest = 0;
            for (const std::string &line : lines)
                longest = std::max(longest, widthOf(line));
            writeRect(c, c.arg(3), {r->left, r->top, r->left + longest, r->top + total});
            return uint32_t(total);
        }
        int y = r->top;
        if (flags & kSingleLine)
            y = flags & kVCenter ? (r->top + r->bottom - height) / 2 : flags & kBottom ? r->bottom - height : y;
        const uint32_t buffer = process._arena->alloc(uint32_t(text.size()) + 17);
        if (!buffer)
            return 0u;
        writeRect(c, buffer, *r);
        // The rectangle says where, not the context's alignment.
        const uint32_t align = std::exchange(process.deviceContext(dc).textAlign, 0);
        for (const std::string &line : lines) {
            const int width = widthOf(line);
            const int x = flags & kCenter  ? (r->left + r->right - width) / 2
                          : flags & kRight ? r->right - width
                                           : r->left;
            c.writeString(buffer + 16, line, uint32_t(line.size()) + 1);
            uint32_t ignored = 0;
            if (Error e = c.call(output,
                                 {dc, uint32_t(x), uint32_t(y), flags & kNoClip ? 0u : 4u, buffer, buffer + 16,
                                  uint32_t(line.size()), 0},
                                 ignored)) {
                c.abort(e.message);
                break;
            }
            y += height;
        }
        process.deviceContext(dc).textAlign = align;
        process._arena->free(buffer);
        return uint32_t(total);
    });
}

} // namespace reluva::x86
