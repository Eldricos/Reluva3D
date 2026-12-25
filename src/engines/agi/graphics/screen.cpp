// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The screen (docs/engines/agi/games/mumg/systems/text.md).

#include "engines/agi/graphics/screen.h"
#include "graphics/cell_font.h"

#include <algorithm>

namespace reluva::agi {

namespace {

constexpr int kCell = cell_font::kCellSize;
constexpr int kPixelWidth = kScreenWidth / kPictureWidth;
constexpr int kCellWidth = kCell / kPixelWidth;

constexpr uint8_t kBlack = 0;
constexpr uint8_t kRed = 4;
constexpr uint8_t kWhite = 15;

constexpr int kMostWindowLines = 19;
constexpr int kUsualWidth = 30;

// A window's edge past its letters, in a picture's pixels (0x1e49, 0x1eac).
constexpr int kEdge = 5;

} // namespace

Screen::Screen() {
    draw::create(_surface, kScreenWidth, kScreenHeight, kBlack);
}

int Screen::pictureTop() const {
    return _pictureRow * kCell;
}

void Screen::showPicture(const Canvas &canvas, Shown shown) {
    showPart(canvas, {0, 0, kPictureWidth, kPictureHeight}, shown);
}

void Screen::showPart(const Canvas &canvas, Rect part, Shown shown) {
    part.clip({0, 0, kPictureWidth, std::min(kPictureHeight, kScreenHeight - pictureTop())});
    for (int y = part.top; y < part.bottom; ++y) {
        uint8_t *to = _surface.row(pictureTop() + y) + part.left * kPixelWidth;
        for (int x = part.left; x < part.right; ++x)
            to = std::fill_n(to, kPixelWidth, shown == Shown::kColours ? canvas.colour(x, y) : canvas.priority(x, y));
    }
}

void Screen::setTextColours(int foreground, int background) {
    // The BIOS only has black behind its letters. For the rest the original
    // gives it the letter with ink and paper swapped (0x7728, 0x2c35).
    _ink = background ? kBlack : uint8_t(foreground & 0xf);
    _paper = background ? kWhite : kBlack;
}

void Screen::write(int row, int column, std::string_view text, int firstColumn) {
    const auto nextRow = [&](int start) {
        row = std::min(row + 1, kTextRows - 1);
        column = start;
    };
    for (const char character : text) {
        if (character == '\n' || character == '\r') {
            nextRow(firstColumn);
            continue;
        }
        cell_font::draw(_surface, column * kCell, row * kCell, uint8_t(character), _ink, _paper);
        if (++column == kTextColumns)
            nextRow(firstColumn);
    }
}

void Screen::clearCells(int top, int left, int bottom, int right, int colour) {
    draw::fillRect(_surface, left * kCell, top * kCell, (right - left + 1) * kCell, (bottom - top + 1) * kCell,
                   colour ? kWhite : kBlack);
}

void Screen::fillPart(Rect part, uint8_t colour) {
    draw::fillRect(_surface, part.left * kPixelWidth, pictureTop() + part.top, part.width() * kPixelWidth,
                   part.height(), colour);
}

void Screen::openWindow(std::string_view message, const WindowPlace &place, const TextValues &values) {
    // A width of 0 is the usual one (0x1cbf).
    const int width = place.width.value_or(0);
    TextBlock block = layOutText(message, width > 0 ? width : kUsualWidth, values);
    // The original shows a message about its length in its place (0x1e10).
    block.lines = std::min(block.lines, kMostWindowLines);
    const int row = place.row.value_or((kMostWindowLines - block.lines) / 2 + 1);
    const int column = place.column.value_or((kTextColumns - block.columns) / 2);
    const int left = column * kCellWidth - kEdge;
    const int top = row * kCell - kEdge;
    _window = {left, top, left + block.columns * kCellWidth + kEdge * 2, top + block.lines * kCell + kEdge * 2};
    fillPart(_window, kWhite);

    // A line a pixel in from the edge, all round (0x9742 in ega_graf.ovl).
    const Rect inside{_window.left + 1, _window.top + 1, _window.right - 1, _window.bottom - 1};
    fillPart({inside.left, inside.top, inside.right, inside.top + 1}, kRed);
    fillPart({inside.left, inside.bottom - 1, inside.right, inside.bottom}, kRed);
    fillPart({inside.left, inside.top, inside.left + 1, inside.bottom}, kRed);
    fillPart({inside.right - 1, inside.top, inside.right, inside.bottom}, kRed);

    // The window's own colours, whatever the letters elsewhere have.
    const uint8_t ink = _ink;
    const uint8_t paper = _paper;
    setTextColours(kBlack, kWhite);
    write(_pictureRow + row, column, block.text, column);
    _ink = ink;
    _paper = paper;
}

void Screen::closeWindow(const Canvas &canvas) {
    // A window in the first row is partly above the picture, and leaves
    // that black: the original reads it from before its canvas (0x5542).
    if (_window.top < 0)
        fillPart({_window.left, _window.top, _window.right, 0}, kBlack);
    showPart(canvas, _window);
    _window = {};
}

} // namespace reluva::agi
