// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/canvas.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <utility>

namespace reluva::testdrive {

namespace {

constexpr int kByte = 8; // pixels

// A shape's pixels when the window hides its first `hidden` bytes, and it's
// `shift` pixels to the right of a whole one. The last hidden byte should
// be moved left into the first one shown, but is moved right (0x4f25, 0x8442).
std::vector<uint8_t> cutPixels(const Shape &shape, int hidden, int shift) {
    std::vector<uint8_t> out = shape.pixels;
    for (size_t shown = size_t(hidden * kByte); shown < out.size(); shown += size_t(shape.width)) {
        for (size_t i = shown; i < shown + size_t(kByte - shift); ++i)
            out[i] |= out[i - kByte];
        std::fill_n(out.begin() + ptrdiff_t(shown) - shift, shift, uint8_t(0));
    }
    return out;
}

} // namespace

Canvas::Canvas(int width, int height, uint8_t planes)
    : _width(width), _height(height), _planes(planes), _window(0, 0, width, height),
      _pixels(size_t(width) * size_t(height)) {
}

void Canvas::setWindow(const Rect &window) {
    _window = window;
    _window.clip({0, 0, _width, _height});
}

void Canvas::fill(uint8_t color) {
    for (int y = _window.top; y < _window.bottom; ++y)
        std::fill_n(_pixels.begin() + ptrdiff_t(y) * _width + _window.left, _window.width(), uint8_t(color & _planes));
}

void Canvas::addRun(int x, int y, int count, uint8_t color) {
    const int64_t start = int64_t(y) * _width + x;
    const int64_t end = std::min(start + count, int64_t(_pixels.size()));
    for (int64_t i = std::max<int64_t>(start, 0); i < end; ++i)
        _pixels[size_t(i)] |= color & _planes;
}

void Canvas::drawAt(const std::vector<uint8_t> &pixels, int width, Point corner, Way way, const Rect &window,
                    uint8_t planes) {
    if (width == 0)
        return;
    Rect part(corner.x, corner.y, corner.x + width, corner.y + int(pixels.size()) / width);
    part.clip(window);
    for (int y = part.top; y < part.bottom; ++y)
        for (int x = part.left; x < part.right; ++x) {
            const uint8_t from = pixels[size_t(y - corner.y) * size_t(width) + size_t(x - corner.x)] & _planes;
            uint8_t &to = _pixels[size_t(y) * size_t(_width) + size_t(x)];
            switch (way) {
            case Way::kCopy:
                to = uint8_t((to & ~planes) | from);
                break;
            case Way::kAnd:
                to &= from;
                break;
            case Way::kOr:
                to |= from;
                break;
            case Way::kXor:
                to ^= from;
                break;
            }
        }
}

void Canvas::draw(const Shape &shape, Point at, Way way) {
    constexpr int kFurthestMuddled = 3;
    const Point corner(at.x - shape.hotSpot.x, at.y - shape.hotSpot.y);
    const int hidden = (_window.left >> 3) - (corner.x >> 3);
    if (hidden <= 0) {
        drawAt(shape.pixels, shape.width, corner, way, _window);
        return;
    }
    if (hidden * kByte >= shape.width)
        return;
    const Rect window(_window.left, _window.top, _width, _window.bottom);
    const int shift = corner.x & (kByte - 1);
    if (shift == 0 || shift > kFurthestMuddled)
        drawAt(shape.pixels, shape.width, corner, way, window);
    else
        drawAt(cutPixels(shape, hidden, shift), shape.width, corner, way, window);
}

void Canvas::drawInPlace(const Shape &shape, Way way) {
    drawAt(shape.pixels, shape.width, {shape.place.x & ~3, shape.place.y}, way, _window);
}

void Canvas::draw(const Shape &outline, const Shape &shape, Point at) {
    draw(outline, at, Way::kAnd);
    draw(shape, at, Way::kOr);
}

void Canvas::drawInPlace(const Shape &outline, const Shape &shape) {
    drawInPlace(outline, Way::kAnd);
    drawInPlace(shape, Way::kOr);
}

void Canvas::copy(const Canvas &from, Point at) {
    drawAt(from._pixels, from._width, at, Way::kCopy, _window, from._planes);
}

// By 0x85d5: from the left end, or from the top one if it's steep, a pixel
// at a time, and across that by 65,536ths, which it drops.
void Canvas::drawLine(const Line &line) {
    constexpr int kWhole = 1 << 16;
    constexpr uint8_t kWhite = 15;
    Point from = line.from;
    Point to = line.to;
    const bool steep = std::abs(to.y - from.y) > std::abs(to.x - from.x);
    if (steep ? to.y < from.y : to.x < from.x)
        std::swap(from, to);
    const int along = (steep ? to.y - from.y : to.x - from.x) + 1;
    const int change = steep ? to.x - from.x : to.y - from.y;
    const int step = int(int64_t(std::abs(change) + 1) * kWhole / along) * (change < 0 ? -1 : 1);
    // A line that doesn't go across at all is one of its own (0x8622, 0x8680).
    int64_t across = int64_t(steep ? from.x : from.y) * kWhole;
    for (int i = 0; i < along; ++i) {
        const int at = int(across >> 16);
        const Point pixel = steep ? Point(at, from.y + i) : Point(from.x + i, at);
        if (_window.contains(pixel))
            _pixels[size_t(pixel.y) * size_t(_width) + size_t(pixel.x)] |= kWhite & _planes;
        if (change != 0)
            across += step;
    }
}

void Canvas::drawText(const Program &program, std::string_view text, Point at, uint8_t color, uint8_t ground) {
    constexpr int kLetter = 8;
    std::vector<uint8_t> pixels(size_t(kLetter) * kLetter);
    for (const char letter : text) {
        const std::array<uint8_t, kLetter> &rows = program.letters[size_t(uint8_t(letter)) % program.letters.size()];
        for (size_t i = 0; i < pixels.size(); ++i)
            pixels[i] = rows[i / kLetter] >> (kLetter - 1 - i % kLetter) & 1 ? color : ground;
        drawAt(pixels, kLetter, at, Way::kCopy, _window);
        at.x += kLetter;
    }
}

} // namespace reluva::testdrive
