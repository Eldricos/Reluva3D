// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/formats/maps.h"

#include "engines/gamepp/formats/fields.h"

#include <algorithm>
#include <string>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kLargestSide = 4096;
constexpr std::array<uint32_t, 2> kViewSizes = {9, 15}; // rows, and cells in each

Error damaged() {
    return Error::fail("its size isn't what it says");
}

// The start height and grade maps share; false if the cells after it aren't as many as it says.
bool readGrid(Fields &f, uint32_t cellSize, uint32_t &width, uint32_t &depth, MapBounds &bounds) {
    width = f.u32();
    depth = f.u32();
    const uint32_t size = f.u32();
    bounds.least = f.floats<3>();
    bounds.most = f.floats<3>();
    return !f.failed() && width && depth && width <= kLargestSide && depth <= kLargestSide && size == cellSize &&
           f.left() == size_t(width) * depth * cellSize;
}

// A step of a view's packing.
struct Step {
    bool seen = false;
    bool rows = false; // passes over rows, not cells
    bool last = false; // ends its row
    uint8_t count = 0;
};

Step stepOf(uint8_t b) {
    if (b & 0x80)
        return {true, false, (b & 0x20) != 0, uint8_t(b & 0x1f)};
    return {false, (b & 0x40) != 0, false, uint8_t(b & 0x3f)};
}

// Where the view from `at` ends, if views are `size` rows of at most as
// many cells; past the end of `runs` if it doesn't.
uint32_t viewEnd(std::span<const uint8_t> runs, uint32_t at, uint32_t size) {
    const uint32_t none = uint32_t(runs.size()) + 1;
    uint32_t row = 0;
    uint32_t x = 0;
    while (row < size) {
        if (at >= runs.size())
            return none;
        const Step step = stepOf(runs[at++]);
        if (step.rows) {
            row += step.count;
            continue;
        }
        x += step.count;
        if (x > size)
            return none;
        if (step.last) {
            ++row;
            x = 0;
        }
    }
    return row == size ? at : none;
}

// Whether views of `size` rows fill the map's runs, each ending where the next begins.
bool viewsAre(const VisibleMap &map, uint32_t size) {
    std::vector<uint32_t> starts = map.views;
    std::sort(starts.begin(), starts.end());
    starts.erase(std::unique(starts.begin(), starts.end()), starts.end());
    starts.push_back(uint32_t(map.runs.size()));
    for (size_t i = 0; i + 1 < starts.size(); ++i)
        if (viewEnd(map.runs, starts[i], size) != starts[i + 1])
            return false;
    return true;
}

} // namespace

Error readHeightMap(std::span<const uint8_t> data, HeightMap &out) {
    out = HeightMap();
    Fields f(data);
    if (!readGrid(f, 2, out.width, out.depth, out.bounds))
        return damaged();
    out.heights.resize(size_t(out.width) * out.depth);
    for (uint16_t &h : out.heights)
        h = f.u16();
    return Error::success();
}

Error readGradeMap(std::span<const uint8_t> data, GradeMap &out) {
    out = GradeMap();
    Fields f(data);
    if (!readGrid(f, 4, out.width, out.depth, out.bounds))
        return damaged();
    out.grades.resize(size_t(out.width) * out.depth);
    for (GradeMap::Grade &g : out.grades) {
        g.up = f.u16();
        g.downhill = f.u16();
    }
    return Error::success();
}

Error readVisibleMap(std::span<const uint8_t> data, VisibleMap &out) {
    out = VisibleMap();
    Fields f(data);
    const uint32_t version = f.u32();
    const uint32_t blocks = f.u32();
    out.width = f.u32();
    out.depth = f.u32();
    out.least = f.floats<2>();
    out.most = f.floats<2>();
    if (f.failed() || version > 1 || !out.width || !out.depth || out.width > kLargestSide || out.depth > kLargestSide)
        return Error::fail("isn't a visible map of a version that's known");
    const uint32_t cells = f.fits(out.width * out.depth, 4);
    if (!cells)
        return damaged();
    std::vector<uint16_t> block(cells);
    for (uint16_t &b : block)
        b = f.u16();
    std::vector<uint16_t> place(cells);
    for (uint16_t &p : place)
        p = f.u16();

    // Where each block starts. The older version doesn't say: there a
    // block ends with the last view in it, so only a size that's right
    // finds the next.
    std::vector<uint32_t> starts;
    if (version > 0) {
        for (uint32_t i = 0; i < blocks && !f.failed(); ++i) {
            starts.push_back(uint32_t(out.runs.size()));
            const std::span<const uint8_t> bytes = f.bytes(f.u16());
            out.runs.insert(out.runs.end(), bytes.begin(), bytes.end());
        }
    } else {
        const std::span<const uint8_t> bytes = f.bytes(f.left());
        out.runs.assign(bytes.begin(), bytes.end());
    }
    const uint32_t most = *std::max_element(block.begin(), block.end());
    if (!f.whole() || most >= blocks || out.runs.empty())
        return damaged();
    std::vector<uint32_t> lastPlace(size_t(most) + 1);
    for (size_t i = 0; i < cells; ++i)
        lastPlace[block[i]] = std::max<uint32_t>(lastPlace[block[i]], place[i]);

    out.views.resize(cells);
    for (const uint32_t size : kViewSizes) {
        if (version == 0) {
            starts = {0};
            for (const uint32_t last : lastPlace)
                starts.push_back(viewEnd(out.runs, starts.back() + last, size));
        }
        for (size_t i = 0; i < cells; ++i)
            out.views[i] = starts[block[i]] + place[i];
        if (viewsAre(out, size)) {
            out.size = size;
            return Error::success();
        }
    }
    return Error::fail("its views don't fit it");
}

std::vector<VisibleMap::Run> VisibleMap::view(uint32_t cell) const {
    std::vector<Run> out;
    uint8_t row = 0;
    uint8_t x = 0;
    for (size_t at = views[cell]; row < size && at < runs.size(); ++at) {
        const Step step = stepOf(runs[at]);
        if (step.rows) {
            row = uint8_t(row + step.count);
            continue;
        }
        if (step.seen && step.count)
            out.push_back({row, x, step.count});
        x = uint8_t(x + step.count);
        if (step.last) {
            ++row;
            x = 0;
        }
    }
    return out;
}

Error readPassabilityMap(std::span<const uint8_t> data, PassabilityMap &out) {
    out = PassabilityMap();
    Fields f(data);
    const uint32_t version = f.u32();
    const uint32_t regions = f.u32();
    out.least = f.floats<2>();
    out.most = f.floats<2>();
    if (f.failed() || version != 0)
        return Error::fail("isn't a passability map of a version that's known");
    std::vector<uint16_t> cells(f.fits(PassabilityMap::kSize * PassabilityMap::kSize, 2));
    for (uint16_t &c : cells)
        c = f.u16();
    out.regions.resize(f.fits(regions, 10));
    for (PassabilityMap::Region &r : out.regions)
        for (uint16_t *n : {&r.x, &r.z, &r.width, &r.depth, &r.kind})
            *n = f.u16();
    if (!f.whole())
        return damaged();
    // A cell has its region's number and, in the low 4 bits, the region's kind again.
    for (uint16_t &c : cells) {
        const uint16_t region = c >> 4;
        if (region >= out.regions.size() || out.regions[region].kind != (c & 15))
            return Error::fail("a cell is in a region it doesn't have");
        c = region;
    }
    out.cells = std::move(cells);
    return Error::success();
}

} // namespace reluva::gamepp
