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
    if (_textScreen)
        return;
    part.clip({0, 0, kPictureWidth, std::min(kPictureHeight, kScreenHeight - pictureTop())});
    for (int y = part.top; y < part.bottom; ++y) {
        uint8_t *to = _surface.row(pictureTop() + y) + part.left * kPixelWidth;
        for (int x = part.left; x < part.right; ++x)
            to = std::fill_n(to, kPixelWidth, shown == Shown::kColours ? canvas.colour(x, y) : canvas.priority(x, y));
    }
}

void Screen::setTextColours(int foreground, int background) {
    _colours.foreground = foreground & 0xf;
    if (_textScreen) {
        // In a PC's text mode the background's highest bit makes the letters
        // blink instead of making it light; here they are left steady.
        _colours.ink = uint8_t(foreground & 0xf);
        _colours.paper = uint8_t(background & 7);
        // The original forgets the background there (0x77d2).
        _colours.background = kBlack;
        return;
    }
    // Over a picture the BIOS only has black behind its letters. For the
    // rest the original gives it the letter with ink and paper swapped
    // (0x7728, 0x2c35).
    _colours.ink = background ? kBlack : uint8_t(foreground & 0xf);
    _colours.paper = _colours.background = background ? kWhite : kBlack;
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
        cell_font::draw(_surface, column * kCell, row * kCell, uint8_t(character), _colours.ink, _colours.paper);
        if (++column == kTextColumns)
            nextRow(firstColumn);
    }
}

void Screen::clearCells(int top, int left, int bottom, int right, int colour) {
    draw::fillRect(_surface, left * kCell, top * kCell, (right - left + 1) * kCell, (bottom - top + 1) * kCell,
                   colour && !_textScreen ? kWhite : kBlack);
}

void Screen::clearCell(int row, int column) {
    clearCells(row, column, row, column, _colours.background);
}

void Screen::writeFaint(int row, int column, std::string_view text) {
    write(row, column, text);
    // 0x2c44
    for (int y = row * kCell; y < (row + 1) * kCell; ++y)
        for (int x = column * kCell + (y + 1) % 2; x < (column + int(text.size())) * kCell && x < _surface.w; x += 2)
            _surface.row(y)[x] = kWhite;
}

Rect Screen::partOf(const Rect &cells) const {
    return {cells.left * kCellWidth, (cells.top - _pictureRow) * kCell, cells.right * kCellWidth,
            (cells.bottom - _pictureRow) * kCell};
}

void Screen::drawBox(const Rect &cells) {
    fillFramed(partOf(cells), kBlack);
}

void Screen::eraseBox(const Rect &cells, const Canvas &canvas) {
    showPart(canvas, partOf(cells));
}

void Screen::openTextScreen() {
    _textScreen = true;
    setTextColours(_colours.foreground, _colours.background);
    draw::fillRect(_surface, 0, 0, kScreenWidth, kScreenHeight, _colours.paper);
}

void Screen::closeTextScreen(const Canvas &canvas) {
    _textScreen = false;
    setTextColours(_colours.foreground, _colours.background);
    draw::fillRect(_surface, 0, 0, kScreenWidth, kScreenHeight, kBlack);
    showPicture(canvas);
}

void Screen::fillPart(Rect part, uint8_t colour) {
    draw::fillRect(_surface, part.left * kPixelWidth, pictureTop() + part.top, part.width() * kPixelWidth,
                   part.height(), colour);
}

// As ega_graf.ovl draws it (0x9742).
void Screen::fillFramed(const Rect &part, uint8_t line) {
    fillPart(part, kWhite);
    const Rect inside{part.left + 1, part.top + 1, part.right - 1, part.bottom - 1};
    fillPart({inside.left, inside.top, inside.right, inside.top + 1}, line);
    fillPart({inside.left, inside.bottom - 1, inside.right, inside.bottom}, line);
    fillPart({inside.left, inside.top, inside.left + 1, inside.bottom}, line);
    fillPart({inside.right - 1, inside.top, inside.right, inside.bottom}, line);
}

Rect Screen::openWindow(std::string_view message, const WindowPlace &place, const TextValues &values) {
    // A width of 0 is the usual one (0x1cbf).
    const int width = place.width.value_or(0);
    TextBlock block = layOutText(message, width > 0 ? width : kUsualWidth, values);
    if (place.lines) {
        block.lines = *place.lines;
        block.columns = width;
    }
    // The original shows a message about its length in its place (0x1e10).
    block.lines = std::min(block.lines, kMostWindowLines);
    const int row = place.row.value_or((kMostWindowLines - block.lines) / 2 + 1);
    const int column = place.column.value_or((kTextColumns - block.columns) / 2);
    const int left = column * kCellWidth - kEdge;
    const int top = row * kCell - kEdge;
    _window = {left, top, left + block.columns * kCellWidth + kEdge * 2, top + block.lines * kCell + kEdge * 2};
    fillFramed(_window, kRed);

    // The window's own colours, whatever the letters elsewhere have.
    const TextColours colours = _colours;
    setTextColours(kBlack, kWhite);
    write(_pictureRow + row, column, block.text, column);
    _colours = colours;
    return {column, _pictureRow + row, column + block.columns, _pictureRow + row + block.lines};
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
