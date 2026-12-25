// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/render/canvas.h"

#include <algorithm>

namespace reluva::carmen {

void Canvas::setClip(const Rect &area) {
    _clip = area;
    _clip.clip(kWholeScreen);
}

template<typename ColorAt>
void Canvas::plot(int x, int y, int width, int height, const ColorAt &color) {
    Rect area{x, y, x + width, y + height};
    area.clip(_clip);
    for (int row = area.top; row < area.bottom; ++row)
        for (int column = area.left; column < area.right; ++column)
            if (const int c = color(column - x, row - y); c >= 0)
                *draw::at(_surface, column, row) = uint8_t(c);
}

void Canvas::fill(const Rect &area, uint8_t color) {
    plot(area.left, area.top, area.width(), area.height(), [&](int, int) { return int(color); });
}

void Canvas::frame(const Rect &area, uint8_t color) {
    fill({area.left, area.top, area.right, area.top + 1}, color);
    fill({area.left, area.bottom - 1, area.right, area.bottom}, color);
    fill({area.left, area.top, area.left + 1, area.bottom}, color);
    fill({area.right - 1, area.top, area.right, area.bottom}, color);
}

void Canvas::flip(const Rect &area, uint8_t color) {
    plot(area.left, area.top, area.width(), area.height(),
         [&](int column, int row) { return at(area.left + column, area.top + row) ^ color; });
}

void Canvas::flipLetter(int x, int y, const Font::Character &letter, uint8_t color) {
    plot(x, y, letter.width, letter.height,
         [&](int column, int row) { return letter.pixel(column, row) ? at(x + column, y + row) ^ color : -1; });
}

void Canvas::picture(int x, int y, const Picture &picture) {
    plot(x, y, picture.width, picture.height, [&](int column, int row) { return int(picture.pixel(column, row)); });
}

void Canvas::seeThrough(int x, int y, const Picture &picture) {
    plot(x, y, picture.width, picture.height, [&](int column, int row) {
        const int c = picture.pixel(column, row);
        return c ? c : -1;
    });
}

void Canvas::shape(int x, int y, const Picture &shape, uint8_t color) {
    plot(x, y, shape.width, shape.height,
         [&](int column, int row) { return shape.pixel(column, row) ? int(color) : -1; });
}

void Canvas::letter(int x, int y, const Font::Character &letter, uint8_t color) {
    plot(x, y, letter.width, letter.height,
         [&](int column, int row) { return letter.pixel(column, row) ? int(color) : -1; });
}

void Canvas::copy(const Canvas &from, const Rect &area, Point by) {
    Rect part = area;
    part.clip(kWholeScreen);
    plot(part.left + by.x, part.top + by.y, part.width(), part.height(),
         [&](int column, int row) { return int(from.at(part.left + column, part.top + row)); });
}

} // namespace reluva::carmen
