// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GDI32's regions, as Microsoft documents CreateRectRgn, CombineRgn,
// GetRegionData and the rest: rectangles only (no ellipses or polygons),
// kept as Windows hands them back in GetRegionData, in bands from the top.
// A clip region selected into a device context is taken and not applied.

#include "emulation/x86/win32.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

using Box = std::array<int32_t, 4>; // left, top, right, bottom
using Boxes = std::vector<Box>;

// CombineRgn's modes.
constexpr uint32_t kRgnAnd = 1;
constexpr uint32_t kRgnOr = 2;
constexpr uint32_t kRgnXor = 3;
constexpr uint32_t kRgnDiff = 4;
constexpr uint32_t kRgnCopy = 5;
// What a region is, as the calls that change one return it.
constexpr uint32_t kRegionError = 0;
constexpr uint32_t kNullRegion = 1;
constexpr uint32_t kSimpleRegion = 2;
constexpr uint32_t kComplexRegion = 3;
constexpr uint32_t kRgnDataHeaderSize = 32;
constexpr uint32_t kRdhRectangles = 1;

// Windows swaps edges given the wrong way round.
Boxes rectangle(int32_t left, int32_t top, int32_t right, int32_t bottom) {
    if (left > right)
        std::swap(left, right);
    if (top > bottom)
        std::swap(top, bottom);
    if (left == right || top == bottom)
        return {};
    return {{left, top, right, bottom}};
}

bool contains(const Boxes &boxes, int32_t x, int32_t y) {
    return std::any_of(boxes.begin(), boxes.end(),
                       [x, y](const Box &b) { return x >= b[0] && x < b[2] && y >= b[1] && y < b[3]; });
}

// Cuts the plane on every edge of both, so each cell is wholly in or out of
// each; keeps the cells `keep` says, then joins them back into bands, and a
// band into the one above when their spans are the same.
template<typename Keep>
Boxes combine(const Boxes &a, const Boxes &b, Keep keep) {
    std::set<int32_t> xs;
    std::set<int32_t> ys;
    for (const Boxes *boxes : {&a, &b}) {
        for (const Box &box : *boxes) {
            xs.insert({box[0], box[2]});
            ys.insert({box[1], box[3]});
        }
    }
    const std::vector<int32_t> x(xs.begin(), xs.end());
    const std::vector<int32_t> y(ys.begin(), ys.end());
    Boxes out;
    size_t previous = 0; // where the band above starts in `out`
    size_t previousEnd = 0;
    for (size_t row = 0; row + 1 < y.size(); ++row) {
        const size_t start = out.size();
        for (size_t column = 0; column + 1 < x.size(); ++column) {
            if (!keep(contains(a, x[column], y[row]), contains(b, x[column], y[row])))
                continue;
            if (out.size() > start && out.back()[2] == x[column])
                out.back()[2] = x[column + 1];
            else
                out.push_back({x[column], y[row], x[column + 1], y[row + 1]});
        }
        const size_t count = out.size() - start;
        const bool same = count > 0 && count == previousEnd - previous && out[previous][3] == y[row] &&
                          std::equal(out.begin() + long(start), out.end(), out.begin() + long(previous),
                                     [](const Box &l, const Box &r) { return l[0] == r[0] && l[2] == r[2]; });
        if (same) {
            for (size_t i = 0; i < count; ++i)
                out[previous + i][3] = y[row + 1];
            out.resize(start);
        } else if (count > 0) {
            previous = start;
            previousEnd = out.size();
        }
    }
    return out;
}

uint32_t kind(const Boxes &boxes) {
    return boxes.empty() ? kNullRegion : boxes.size() == 1 ? kSimpleRegion : kComplexRegion;
}

Box bounds(const Boxes &boxes) {
    if (boxes.empty())
        return {0, 0, 0, 0};
    Box box = boxes.front();
    for (const Box &b : boxes)
        box = {std::min(box[0], b[0]), std::min(box[1], b[1]), std::max(box[2], b[2]), std::max(box[3], b[3])};
    return box;
}

Box readBox(Cpu &c, uint32_t address) {
    return {int32_t(c.read32(address)), int32_t(c.read32(address + 4)), int32_t(c.read32(address + 8)),
            int32_t(c.read32(address + 12))};
}

void writeBox(Cpu &c, uint32_t address, const Box &box) {
    for (uint32_t i = 0; i < 4; ++i)
        c.write32(address + i * 4, uint32_t(box[i]));
}

} // namespace

void Win32Process::addRegionStandIns() {
    const char *g = "GDI32.dll";
    const auto made = [this](Boxes boxes) {
        const uint32_t handle = _nextGdiObject++;
        _regions[handle] = std::move(boxes);
        return handle;
    };
    stdcall(g, "CreateRectRgn", 4, [made](Cpu &c) {
        return made(rectangle(int32_t(c.arg(0)), int32_t(c.arg(1)), int32_t(c.arg(2)), int32_t(c.arg(3))));
    });
    stdcall(g, "CreateRectRgnIndirect", 1, [made](Cpu &c) {
        if (!c.arg(0) || !c.valid(c.arg(0), 16))
            return 0u;
        const Box box = readBox(c, c.arg(0));
        return made(rectangle(box[0], box[1], box[2], box[3]));
    });
    stdcall(g, "SetRectRgn", 5, [this](Cpu &c) {
        const auto region = _regions.find(c.arg(0));
        if (region == _regions.end())
            return 0u;
        region->second = rectangle(int32_t(c.arg(1)), int32_t(c.arg(2)), int32_t(c.arg(3)), int32_t(c.arg(4)));
        return 1u;
    });
    // CombineRgn(destination, first, second, mode): the destination may be
    // either of the others.
    stdcall(g, "CombineRgn", 4, [this](Cpu &c) {
        const auto destination = _regions.find(c.arg(0));
        const auto first = _regions.find(c.arg(1));
        const auto second = _regions.find(c.arg(2));
        const uint32_t mode = c.arg(3);
        if (destination == _regions.end() || first == _regions.end() || (mode != kRgnCopy && second == _regions.end()))
            return kRegionError;
        const Boxes &a = first->second;
        Boxes result;
        if (mode == kRgnCopy)
            result = a;
        else if (mode == kRgnAnd)
            result = combine(a, second->second, [](bool l, bool r) { return l && r; });
        else if (mode == kRgnOr)
            result = combine(a, second->second, [](bool l, bool r) { return l || r; });
        else if (mode == kRgnXor)
            result = combine(a, second->second, [](bool l, bool r) { return l != r; });
        else if (mode == kRgnDiff)
            result = combine(a, second->second, [](bool l, bool r) { return l && !r; });
        else
            return kRegionError;
        destination->second = std::move(result);
        return kind(destination->second);
    });
    stdcall(g, "OffsetRgn", 3, [this](Cpu &c) {
        const auto region = _regions.find(c.arg(0));
        if (region == _regions.end())
            return kRegionError;
        const auto dx = int32_t(c.arg(1));
        const auto dy = int32_t(c.arg(2));
        for (Box &box : region->second)
            box = {box[0] + dx, box[1] + dy, box[2] + dx, box[3] + dy};
        return kind(region->second);
    });
    stdcall(g, "GetRgnBox", 2, [this](Cpu &c) {
        const auto region = _regions.find(c.arg(0));
        if (region == _regions.end() || !c.arg(1) || !c.valid(c.arg(1), 16))
            return kRegionError;
        writeBox(c, c.arg(1), bounds(region->second));
        return kind(region->second);
    });
    stdcall(g, "PtInRegion", 3, [this](Cpu &c) {
        const auto region = _regions.find(c.arg(0));
        return region != _regions.end() && contains(region->second, int32_t(c.arg(1)), int32_t(c.arg(2))) ? 1u : 0u;
    });
    stdcall(g, "RectInRegion", 2, [this](Cpu &c) {
        const auto region = _regions.find(c.arg(0));
        if (region == _regions.end() || !c.arg(1) || !c.valid(c.arg(1), 16))
            return 0u;
        const Box r = readBox(c, c.arg(1));
        const Boxes cut =
            combine(region->second, rectangle(r[0], r[1], r[2], r[3]), [](bool l, bool rr) { return l && rr; });
        return cut.empty() ? 0u : 1u;
    });
    stdcall(g, "EqualRgn", 2, [this](Cpu &c) {
        const auto a = _regions.find(c.arg(0));
        const auto b = _regions.find(c.arg(1));
        if (a == _regions.end() || b == _regions.end())
            return kRegionError;
        return combine(a->second, b->second, [](bool l, bool r) { return l != r; }).empty() ? 1u : 0u;
    });
    // GetRegionData(region, size, RGNDATA *): with no buffer, or one too
    // small, the size it needs.
    stdcall(g, "GetRegionData", 3, [this](Cpu &c) {
        const auto region = _regions.find(c.arg(0));
        if (region == _regions.end())
            return 0u;
        const Boxes &boxes = region->second;
        const auto rects = uint32_t(boxes.size() * 16);
        const uint32_t needed = kRgnDataHeaderSize + rects;
        const uint32_t out = c.arg(2);
        if (!out)
            return needed;
        if (c.arg(1) < needed || !c.valid(out, needed))
            return 0u;
        c.write32(out, kRgnDataHeaderSize);
        c.write32(out + 4, kRdhRectangles);
        c.write32(out + 8, uint32_t(boxes.size()));
        c.write32(out + 12, rects);
        writeBox(c, out + 16, bounds(boxes));
        for (size_t i = 0; i < boxes.size(); ++i)
            writeBox(c, out + kRgnDataHeaderSize + uint32_t(i) * 16, boxes[i]);
        return c.arg(1);
    });
    // ExtCreateRegion(XFORM *, size, const RGNDATA *): the transform isn't
    // applied; the rectangles are joined, as they may overlap.
    stdcall(g, "ExtCreateRegion", 3, [made](Cpu &c) {
        const uint32_t data = c.arg(2);
        if (!data || !c.valid(data, kRgnDataHeaderSize))
            return 0u;
        const uint32_t count = c.read32(data + 8);
        const uint32_t first = data + c.read32(data);
        if (!c.valid(first, count * 16))
            return 0u;
        Boxes boxes;
        for (uint32_t i = 0; i < count; ++i) {
            const Box box = readBox(c, first + i * 16);
            boxes = combine(boxes, rectangle(box[0], box[1], box[2], box[3]), [](bool l, bool r) { return l || r; });
        }
        return made(std::move(boxes));
    });
    // SelectClipRgn(dc, region): the context clipped to a copy of the
    // region's bounds (none for 0), which FillRect and PatBlt keep within;
    // blits and text aren't clipped yet.
    stdcall(g, "SelectClipRgn", 2, [this](Cpu &c) {
        DeviceContext &dc = deviceContext(c.arg(0));
        if (!c.arg(1)) {
            dc.clip.reset();
            return kSimpleRegion;
        }
        const auto region = _regions.find(c.arg(1));
        if (region == _regions.end())
            return 0u;
        const Box box = bounds(region->second);
        dc.clip = std::array<int, 4>{box[0], box[1], box[2], box[3]};
        return kind(region->second);
    });
}

} // namespace reluva::x86
