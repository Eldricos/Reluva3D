// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/canvas.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdlib>
#include <utility>

namespace reluva::testdrive {

namespace {

constexpr int kByte = 8; // pixels
constexpr int kLetter = 8;

// A shape's pixels when the window hides its first `hidden` bytes, and it's
// `shift` pixels to the right of a whole one. The last hidden byte should
// be moved left into the first one shown, but is moved right (0x4f25, 0x8442).
std::vector<uint8_t> cutPixels(const std::vector<uint8_t> &pixels, int width, int hidden, int shift) {
    std::vector<uint8_t> out = pixels;
    for (size_t shown = size_t(hidden * kByte); shown < out.size(); shown += size_t(width)) {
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

void Canvas::fill(const Rect &part, uint8_t color) {
    Rect inside = part;
    inside.clip(_window);
    for (int y = inside.top; y < inside.bottom; ++y)
        std::fill_n(_pixels.begin() + ptrdiff_t(y) * _width + inside.left, inside.width(), uint8_t(color & _planes));
}

void Canvas::drawFrame(const Rect &part, uint8_t color) {
    fill({part.left, part.top, part.right, part.top + 1}, color);
    fill({part.left, part.bottom - 1, part.right, part.bottom}, color);
    fill({part.left, part.top, part.left + 1, part.bottom}, color);
    fill({part.right - 1, part.top, part.right, part.bottom}, color);
}

void Canvas::invert(const Rect &part) {
    Rect inside = part;
    inside.clip(_window);
    for (int y = inside.top; y < inside.bottom; ++y)
        for (int x = inside.left; x < inside.right; ++x)
            _pixels[size_t(y) * size_t(_width) + size_t(x)] ^= _planes;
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

void Canvas::drawCut(const std::vector<uint8_t> &pixels, int width, Point corner, Way way, uint8_t planes) {
    constexpr int kFurthestMuddled = 3;
    const int hidden = (_window.left >> 3) - (corner.x >> 3);
    if (hidden <= 0) {
        drawAt(pixels, width, corner, way, _window, planes);
        return;
    }
    if (hidden * kByte >= width)
        return;
    const Rect window(_window.left, _window.top, _width, _window.bottom);
    const int shift = corner.x & (kByte - 1);
    if (way == Way::kCopy || shift == 0 || shift > kFurthestMuddled)
        drawAt(pixels, width, corner, way, window, planes);
    else
        drawAt(cutPixels(pixels, width, hidden, shift), width, corner, way, window, planes);
}

void Canvas::draw(const Shape &shape, Point at, Way way) {
    drawFrom(shape, {at.x - shape.hotSpot.x, at.y - shape.hotSpot.y}, way);
}

void Canvas::drawFrom(const Shape &shape, Point corner, Way way) {
    drawCut(shape.pixels, shape.width, corner, way);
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
    drawCut(from._pixels, from._width, at, Way::kCopy, from._planes);
}

// By 0x768b: rows 12 apart, then those next to them in this order, each with
// the next of these masks, which turns by a pixel from each byte to the next.
void Canvas::dissolveTo(const Canvas &to, int step) {
    constexpr std::array kRows = {0, 6, 3, 9, 1, 7, 4, 10, 2, 8, 5, 11};
    constexpr std::array<uint8_t, 8> kMasks = {0x01, 0x08, 0x40, 0x02, 0x10, 0x80, 0x04, 0x20};
    auto turn = size_t(step);
    for (const int first : kRows)
        for (int y = first; y < _height; y += int(kRows.size())) {
            uint8_t mask = kMasks[turn % kMasks.size()];
            turn++;
            for (int byte = 0; byte < _width / kByte; ++byte) {
                const int x = byte * kByte + std::countl_zero(mask);
                const size_t at = size_t(y) * size_t(_width) + size_t(x);
                _pixels[at] = to._pixels[at];
                mask = std::rotr(mask, 1);
            }
        }
}

void Canvas::copyRow(const Canvas &from, int fromY, int y) {
    std::copy_n(from._pixels.begin() + ptrdiff_t(fromY) * _width, _width, _pixels.begin() + ptrdiff_t(y) * _width);
}

void Canvas::moveUp(int top, int bottom) {
    for (int y = top; y + 1 < bottom; ++y)
        copyRow(*this, y + 1, y);
}

void Canvas::moveDown(int top, int bottom) {
    for (int y = bottom - 1; y > top; --y)
        copyRow(*this, y - 1, y);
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
    std::vector<uint8_t> pixels(size_t(kLetter) * kLetter);
    at.x -= at.x % kLetter;
    for (const char letter : text) {
        const std::array<uint8_t, kLetter> &rows = program.letters[size_t(uint8_t(letter)) % program.letters.size()];
        for (size_t i = 0; i < pixels.size(); ++i)
            pixels[i] = rows[i / kLetter] >> (kLetter - 1 - i % kLetter) & 1 ? color : ground;
        drawAt(pixels, kLetter, at, Way::kCopy, {0, 0, _width, _height});
        at.x += kLetter;
    }
}

// By 0x9507.
void Canvas::drawCentred(const Program &program, std::string_view text, int y, uint8_t color, uint8_t ground) {
    drawText(program, text, {_width / 2 - int(text.size()) * kLetter / 2, y}, color, ground);
}

} // namespace reluva::testdrive
