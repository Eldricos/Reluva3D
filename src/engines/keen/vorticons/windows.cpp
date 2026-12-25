// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/windows.h"

#include "common/events.h"
#include "engines/keen/vorticons/console.h"
#include "engines/keen/vorticons/page.h"

#include <array>

namespace reluva::keen::vorticons {

namespace {

constexpr int kLetterHeight = 8;
constexpr uint8_t kSpace = ' ';
// The turning cursor's letters.
constexpr uint8_t kCursor = 9;
constexpr int kCursorPictures = 4;
constexpr int kCursorFrames = 5;

} // namespace

void Windows::open(int width, int height) {
    // The smaller ones first, each two less until both are at most 2 (0x60be).
    if (width > 2 || height > 2)
        open(width > 2 ? width - 2 : width, height > 2 ? height - 2 : height);
    _console.frames(1);
    draw(width, height);
    show();
}

void Windows::draw(int width, int height) {
    const int left = kMiddleColumn - width / 2;
    const int top = kMiddleRow - height / 2;
    drawAt(left, top, left + width + 1, top + height + 1);
}

void Windows::drawAt(int left, int top, int right, int bottom) {
    // The frame's eight letters, row by row from its top left.
    const auto line = [&](int row, uint8_t first, uint8_t inside, uint8_t last) {
        drawLetter(left, row, first);
        for (int column = left + 1; column < right; ++column)
            drawLetter(column, row, inside);
        drawLetter(right, row, last);
    };
    line(top, 1, 2, 3);
    for (int row = top + 1; row < bottom; ++row)
        line(row, 4, kSpace, 5);
    line(bottom, 6, 7, 8);
    _left = left;
    _top = top;
    _right = right;
    _bottom = bottom;
    _margin = left + 1;
    setPlace(_margin, top + 1);
}

void Windows::print(std::string_view text, Letters letters) {
    const int from = letters == Letters::kHighlit ? 128 : 0;
    for (const char c : text) {
        if (c == '\n' || c == '\r') {
            _row += c == '\n';
            _column = _margin;
        } else {
            drawLetter(_column++, _row, uint8_t(uint8_t(c) + from));
        }
    }
}

void Windows::printInMiddle(std::string_view text, int row) {
    setPlace(kMiddleColumn + 1 - int(text.size() / 2), row);
    print(text);
}

void Windows::setPlace(int column, int row) {
    _column = column;
    _row = row;
}

void Windows::drawLetter(int column, int row, uint8_t letter, int pixels) {
    if (letter < _glyphs.size())
        _page.drawAt(_glyphs[letter], column, row * kLetterHeight + pixels);
}

void Windows::close() {
    for (int row = _top; row <= _bottom; ++row)
        for (int column = _left; column <= _right; ++column)
            drawLetter(column, row, 0);
}

char Windows::waitForKey() {
    _console.setTyping(true);
    for (int picture = 0; !_console.keyWaiting(); picture = (picture + 1) % kCursorPictures) {
        drawLetter(_column, _row, uint8_t(kCursor + picture));
        show();
        _console.frames(kCursorFrames);
    }
    _console.setTyping(false);
    drawLetter(_column, _row, kSpace);
    show();
    const char key = _console.keyWaiting();
    _console.takeKey();
    return key;
}

void Windows::waitForAnything() {
    // It looks for one more often than it turns the cursor (0xb185).
    constexpr int kTurn = kCursorFrames + 1;
    bool done = false;
    for (int frame = 0; !done; ++frame) {
        if (frame % kTurn == 0) {
            drawLetter(_column, _row, uint8_t(kCursor + frame / kTurn % kCursorPictures));
            show();
        }
        _console.frames(1);
        done = _console.controls().button() || _console.keyWaiting();
    }
    while (_console.controls().button())
        _console.frames(1);
    _console.clearKeys();
}

std::string Windows::type(size_t most) {
    std::string text;
    while (true) {
        const char key = upperCase(waitForKey());
        if (key == char(key::kReturn) || key == char(key::kEscape))
            return text;
        if (key == char(key::kBackspace) && !text.empty()) {
            text.pop_back();
            --_column;
        } else if (key >= ' ' && key <= 'z' && text.size() < most) {
            text += key;
            drawLetter(_column++, _row, uint8_t(key));
        }
    }
}

void Windows::show() {
    _console.show(_page);
}

} // namespace reluva::keen::vorticons
