// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/render/canvas.h"

namespace reluva::cluemd {

namespace {

// What CGACLUE.EXE writes and frames in where EGACLUE.EXE has each colour. 0 for
// those it never has.
constexpr uint8_t kCgaColours[16] = {0, 1, 2, 3, 2, 0, 3, 3, 0, 0, 0, 0, 0, 0, 0, 2};

} // namespace

Canvas::Canvas(const std::vector<Surface> &font, Display display) : _font(font), _display(display) {
    draw::create(_surface, kScreenW, kScreenH);
}

void Canvas::clear() {
    draw::fill(_surface, 0);
}

void Canvas::clear(const Cells &cells) {
    const Rect r = cells.pixels();
    draw::fillRect(_surface, r.left, r.top, r.width(), r.height(), 0);
}

void Canvas::glyph(int column, int row, uint8_t colour, uint8_t c) {
    if (c >= _font.size() || !Cells(0, 0, kColumns, kRows).contains(column, row))
        return;
    if (_display == Display::kCga)
        colour = kCgaColours[colour & 15];
    for (int y = 0; y < kLetterSize; ++y)
        for (int x = 0; x < kLetterSize; ++x)
            _surface.row(row * kLetterSize + y)[column * kLetterSize + x] = _font[c].row(y)[x] ? colour : 0;
}

void Canvas::write(int column, int row, uint8_t colour, std::string_view text) {
    for (const char c : text)
        glyph(column++, row, colour, uint8_t(c));
}

// Its pieces go round from the top left corner (0ca8:1082).
void Canvas::frame(const Cells &inside, Frame frame, uint8_t colour) {
    const auto first = uint8_t(int(frame) * 8);
    const auto piece = [&](int column, int row, int which) { glyph(column, row, colour, uint8_t(first + which)); };
    for (int column = inside.left; column < inside.right; ++column) {
        piece(column, inside.top - 1, 1);
        piece(column, inside.bottom, 5);
    }
    for (int row = inside.top; row < inside.bottom; ++row) {
        piece(inside.right, row, 3);
        piece(inside.left - 1, row, 7);
    }
    piece(inside.left - 1, inside.top - 1, 0);
    piece(inside.right, inside.top - 1, 2);
    piece(inside.right, inside.bottom, 4);
    piece(inside.left - 1, inside.bottom, 6);
}

void Canvas::invert(const Cells &cells) {
    Rect r = cells.pixels();
    r.clip({0, 0, kScreenW, kScreenH});
    const auto every = uint8_t(palette(_display).size() - 1);
    for (int y = r.top; y < r.bottom; ++y)
        for (int x = r.left; x < r.right; ++x)
            _surface.row(y)[x] ^= every;
}

void Canvas::picture(const Surface &picture, int x, int y) {
    draw::blit(_surface, picture, x, y);
}

void Canvas::overlay(const Surface &picture, int x, int y) {
    draw::blit(_surface, picture, x, y, kSeeThrough);
}

} // namespace reluva::cluemd
