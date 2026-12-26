// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/editor/pixel_edit.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace reluva::platformer {

namespace {

bool overlaps(const SpriteFrame &f, int x, int y, int w, int h) {
    return x < f.x + f.w && f.x < x + w && y < f.y + f.h && f.y < y + h;
}

// How wide a sheet is kept: as it is, or 256 pixels for one that's new, or as the widest frame.
constexpr int kSheetWidth = 256;

} // namespace

namespace pixels {

Rgba at(const image::Image &img, int x, int y) {
    if (x < 0 || y < 0 || x >= img.w || y >= img.h)
        return {};
    const uint8_t *p = img.pixel(x, y);
    return {p[0], p[1], p[2], p[3]};
}

bool put(image::Image &img, int x, int y, Rgba colour) {
    if (x < 0 || y < 0 || x >= img.w || y >= img.h || at(img, x, y) == colour)
        return false;
    uint8_t *p = img.pixel(x, y);
    p[0] = colour.r;
    p[1] = colour.g;
    p[2] = colour.b;
    p[3] = colour.a;
    return true;
}

int fill(image::Image &img, int x, int y, Rgba colour) {
    if (x < 0 || y < 0 || x >= img.w || y >= img.h)
        return 0;
    const Rgba from = at(img, x, y);
    const auto alike = [&](Rgba c) { return from.clear() ? c.clear() : c == from; };
    if (alike(colour))
        return 0;
    std::vector<uint8_t> seen(size_t(img.w) * size_t(img.h), 0);
    std::vector<std::pair<int, int>> todo = {{x, y}};
    int changed = 0;
    while (!todo.empty()) {
        const auto [px, py] = todo.back();
        todo.pop_back();
        if (px < 0 || py < 0 || px >= img.w || py >= img.h)
            continue;
        uint8_t &done = seen[size_t(py) * size_t(img.w) + size_t(px)];
        if (done || !alike(at(img, px, py)))
            continue;
        done = 1;
        changed += put(img, px, py, colour) ? 1 : 0;
        todo.push_back({px + 1, py});
        todo.push_back({px - 1, py});
        todo.push_back({px, py + 1});
        todo.push_back({px, py - 1});
    }
    return changed;
}

void mirror(image::Image &img) {
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w / 2; ++x)
            std::swap_ranges(img.pixel(x, y), img.pixel(x, y) + 4, img.pixel(img.w - 1 - x, y));
}

void turn(image::Image &img) {
    image::Image out;
    out.w = img.h;
    out.h = img.w;
    out.rgba.assign(img.rgba.size(), 0);
    // Its left column becomes the top row, read from the bottom up.
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x)
            put(out, img.h - 1 - y, x, at(img, x, y));
    img = std::move(out);
}

bool line(image::Image &img, int x0, int y0, int x1, int y1, Rgba colour) {
    // Bresenham's, always from the end further up and left, so that a line is the same pixels both ways.
    if (std::pair(y1, x1) < std::pair(y0, x0)) {
        std::swap(x0, x1);
        std::swap(y0, y1);
    }
    const int spanX = std::abs(x1 - x0);
    const int spanY = -std::abs(y1 - y0);
    int error = spanX + spanY;
    bool changed = false;
    for (int x = x0, y = y0;;) {
        changed = put(img, x, y, colour) || changed;
        if (x == x1 && y == y1)
            break;
        const int twice = 2 * error;
        if (twice >= spanY) {
            error += spanY;
            x += x1 > x ? 1 : -1;
        }
        if (twice <= spanX) {
            error += spanX;
            y += y1 > y ? 1 : -1;
        }
    }
    return changed;
}

bool box(image::Image &img, int x0, int y0, int x1, int y1, Rgba colour, bool filled) {
    const int left = std::min(x0, x1);
    const int right = std::max(x0, x1);
    const int top = std::min(y0, y1);
    const int bottom = std::max(y0, y1);
    bool changed = false;
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x)
            if (filled || y == top || y == bottom || x == left || x == right)
                changed = put(img, x, y, colour) || changed;
    return changed;
}

bool ellipse(image::Image &img, int x0, int y0, int x1, int y1, Rgba colour, bool filled) {
    int left = std::min(x0, x1);
    int right = std::max(x0, x1);
    const int top = std::min(y0, y1);
    const int bottom = std::max(y0, y1);
    const int boxLeft = left;
    const int wide = right - left + 1;
    // Its outline, from the middles of its top and bottom outwards, a quarter mirrored into each corner: the
    // midpoint method for an ellipse in any box of whole pixels, its error kept in integers (A. Zingl, "A
    // Rasterizing Algorithm for Drawing Curves", 2012), so that an odd width or height is as exact as an even.
    const int64_t a = right - left;
    const int64_t b = bottom - top;
    const int64_t odd = b & 1;
    int64_t stepX = 4 * (1 - a) * b * b;
    int64_t stepY = 4 * (odd + 1) * a * a;
    int64_t error = stepX + stepY + odd * a * a;
    int lower = top + int((b + 1) / 2);
    int upper = lower - int(odd);
    const int64_t growX = 8 * b * b;
    const int64_t growY = 8 * a * a;
    std::vector<uint8_t> outline(size_t(wide) * size_t(b + 1), 0);
    const auto mark = [&](int x, int y) {
        if (y >= top && y <= bottom && x >= boxLeft && x < boxLeft + wide)
            outline[size_t(y - top) * size_t(wide) + size_t(x - boxLeft)] = 1;
    };
    do {
        mark(right, lower);
        mark(left, lower);
        mark(left, upper);
        mark(right, upper);
        const int64_t twice = 2 * error;
        if (twice <= stepY) {
            ++lower;
            --upper;
            stepY += growY;
            error += stepY;
        }
        if (twice >= stepX || 2 * error > stepY) {
            ++left;
            --right;
            stepX += growX;
            error += stepX;
        }
    } while (left <= right);
    // One so narrow that it stopped early: its ends, up and down to the box's top and bottom.
    while (lower - upper <= b) {
        mark(left - 1, lower);
        mark(right + 1, lower++);
        mark(left - 1, upper);
        mark(right + 1, upper--);
    }
    bool changed = false;
    for (int y = top; y <= bottom; ++y) {
        const uint8_t *row = &outline[size_t(y - top) * size_t(wide)];
        int from = wide;
        int to = -1;
        for (int i = 0; i < wide; ++i)
            if (row[i]) {
                from = std::min(from, i);
                to = i;
            }
        // Filled, every row from its leftmost pixel of the outline to its rightmost.
        for (int i = from; i <= to; ++i)
            if (filled || row[i])
                changed = put(img, boxLeft + i, y, colour) || changed;
    }
    return changed;
}

image::Image cut(const image::Image &img, int x, int y, int w, int h) {
    image::Image out;
    out.w = std::max(0, w);
    out.h = std::max(0, h);
    out.rgba.assign(size_t(out.w) * size_t(out.h) * 4, 0);
    for (int j = 0; j < out.h; ++j)
        for (int i = 0; i < out.w; ++i)
            put(out, i, j, at(img, x + i, y + j));
    return out;
}

void paste(image::Image &into, const image::Image &from, int x, int y) {
    for (int j = 0; j < from.h; ++j)
        for (int i = 0; i < from.w; ++i)
            put(into, x + i, y + j, at(from, i, j));
}

std::vector<Rgba> colours(const image::Image &img, size_t most) {
    std::map<std::tuple<uint8_t, uint8_t, uint8_t, uint8_t>, int> counts;
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x)
            if (const Rgba c = at(img, x, y); !c.clear())
                ++counts[{c.r, c.g, c.b, c.a}];
    std::vector<std::pair<int, Rgba>> byUse;
    for (const auto &[c, n] : counts)
        byUse.push_back({n, {std::get<0>(c), std::get<1>(c), std::get<2>(c), std::get<3>(c)}});
    // The map's order, by colour, settles those used alike.
    std::stable_sort(byUse.begin(), byUse.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    std::vector<Rgba> out;
    for (size_t i = 0; i < byUse.size() && i < most; ++i)
        out.push_back(byUse[i].second);
    return out;
}

} // namespace pixels

void putFrame(SpriteSheet &sheet, const std::string &name, const image::Image &pixels, int handleX, int handleY) {
    constexpr int kMostHandle = 1024; // as sprites.ini takes
    SpriteFrame f;
    f.w = pixels.w;
    f.h = pixels.h;
    f.handleX = std::clamp(handleX, -kMostHandle, kMostHandle);
    f.handleY = std::clamp(handleY, -kMostHandle, kMostHandle);
    const auto it = sheet.frames.find(name);
    const bool had = it != sheet.frames.end();
    const SpriteFrame old = had ? it->second : SpriteFrame{};
    if (had && old.w == f.w && old.h == f.h) {
        f.x = old.x;
        f.y = old.y;
    } else {
        if (had)
            takeFrame(sheet, name);
        // The first place with room, top first then left, among the corners other frames' sides make.
        const int width = std::max({sheet.image.w > 0 ? sheet.image.w : kSheetWidth, f.w});
        std::vector<int> xs = {0};
        std::vector<int> ys = {0};
        for (const auto &[other, o] : sheet.frames) {
            xs.push_back(o.x + o.w);
            ys.push_back(o.y + o.h);
        }
        int bestX = 0;
        int bestY = -1;
        for (const int y : ys)
            for (const int x : xs) {
                if (x + f.w > width || (bestY >= 0 && std::pair(y, x) >= std::pair(bestY, bestX)))
                    continue;
                const bool free = std::none_of(sheet.frames.begin(), sheet.frames.end(),
                                               [&](const auto &o) { return overlaps(o.second, x, y, f.w, f.h); });
                if (free) {
                    bestX = x;
                    bestY = y;
                }
            }
        f.x = bestX;
        f.y = std::max(0, bestY);
        if (f.x + f.w > sheet.image.w || f.y + f.h > sheet.image.h) {
            image::Image larger =
                pixels::cut(sheet.image, 0, 0, std::max(width, sheet.image.w), std::max(sheet.image.h, f.y + f.h));
            sheet.image = std::move(larger);
        }
    }
    pixels::paste(sheet.image, pixels, f.x, f.y);
    sheet.frames[name] = f;
}

void takeFrame(SpriteSheet &sheet, const std::string &name) {
    const auto it = sheet.frames.find(name);
    if (it == sheet.frames.end())
        return;
    const SpriteFrame old = it->second;
    sheet.frames.erase(it);
    // Cleared, unless another frame has pixels there too.
    const bool shared = std::any_of(sheet.frames.begin(), sheet.frames.end(), [&](const auto &other) {
        return overlaps(other.second, old.x, old.y, old.w, old.h);
    });
    if (!shared)
        pixels::paste(sheet.image, pixels::cut({}, 0, 0, old.w, old.h), old.x, old.y);
}

std::vector<FrameGroup> frameGroups(const SpriteFrames &builtin, const SpriteFrames &own) {
    std::set<std::string> names;
    for (const auto &[name, f] : builtin)
        names.insert(name);
    for (const auto &[name, f] : own)
        names.insert(name);
    std::vector<FrameGroup> groups;
    std::set<std::string> grouped;
    for (const std::string &name : names) {
        if (grouped.count(name))
            continue;
        const std::string stem = name.substr(0, name.size() - 1);
        const bool first = name.size() > 1 && name.back() == '0' && !std::isdigit(uint8_t(stem.back()));
        FrameGroup group{name, {name}};
        for (int n = 1; first && n <= 9 && names.count(stem + std::to_string(n)); ++n) {
            group.frames.push_back(stem + std::to_string(n));
            grouped.insert(group.frames.back());
            group.label = stem + "0-" + std::to_string(n);
        }
        groups.push_back(std::move(group));
    }
    return groups;
}

void PixelHistory::done(PixelState before) {
    _redo.clear();
    _undo.push_back(std::move(before));
    if (_undo.size() > kMaxSteps)
        _undo.erase(_undo.begin());
}

PixelState PixelHistory::undo(PixelState now) {
    PixelState back = std::move(_undo.back());
    _undo.pop_back();
    _redo.push_back(std::move(now));
    return back;
}

PixelState PixelHistory::redo(PixelState now) {
    PixelState on = std::move(_redo.back());
    _redo.pop_back();
    _undo.push_back(std::move(now));
    return on;
}

} // namespace reluva::platformer
