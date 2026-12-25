// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/editor/text_edit.h"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace reluva::platformer {

namespace {

// The byte after the first of a UTF-8 character of several.
bool following(char c) {
    return (uint8_t(c) & 0xc0) == 0x80;
}

} // namespace

TextEdit::TextEdit(std::string text, bool lines, size_t most) : _text(std::move(text)), _lines(lines), _most(most) {
    if (_text.size() > _most) {
        // Cut before a character of several that doesn't all fit, not inside it.
        size_t cut = _most;
        while (cut > 0 && following(_text[cut]))
            --cut;
        _text.resize(cut);
    }
    _cursor = _text.size();
}

void TextEdit::insert(std::string_view typed) {
    for (const char c : typed) {
        if (_text.size() >= _most)
            return;
        const bool printable = uint8_t(c) >= 32 && uint8_t(c) < 127;
        if (!printable && !(c == '\n' && _lines))
            continue;
        _text.insert(_cursor, 1, c);
        ++_cursor;
    }
}

void TextEdit::backspace() {
    const size_t to = _cursor;
    left();
    _text.erase(_cursor, to - _cursor);
}

void TextEdit::erase() {
    const size_t from = _cursor;
    right();
    _text.erase(from, _cursor - from);
    _cursor = from;
}

void TextEdit::left() {
    while (_cursor > 0) {
        --_cursor;
        if (!following(_text[_cursor]))
            break;
    }
}

void TextEdit::right() {
    if (_cursor < _text.size())
        ++_cursor;
    while (_cursor < _text.size() && following(_text[_cursor]))
        ++_cursor;
}

std::vector<size_t> TextEdit::lineStarts(int columns) const {
    columns = std::max(1, columns);
    std::vector<size_t> starts = {0};
    size_t start = 0;
    for (size_t at = 0; at < _text.size();) {
        if (_text[at] == '\n') {
            start = at + 1;
            starts.push_back(start);
            ++at;
        } else if (at - start + 1 > size_t(columns)) {
            // A full line goes on in the next, the character here first in it.
            start = at;
            starts.push_back(start);
        } else {
            ++at;
        }
    }
    // A full last line has an empty one after it, for the cursor at the end.
    if (_text.size() - start >= size_t(columns))
        starts.push_back(_text.size());
    return starts;
}

void TextEdit::cursorAt(int columns, int &line, int &column) const {
    const std::vector<size_t> starts = lineStarts(columns);
    line = int(std::upper_bound(starts.begin(), starts.end(), _cursor) - starts.begin()) - 1;
    column = int(_cursor - starts[size_t(line)]);
}

void TextEdit::moveTo(int columns, int line, int column) {
    const std::vector<size_t> starts = lineStarts(columns);
    line = std::clamp(line, 0, int(starts.size()) - 1);
    const size_t from = starts[size_t(line)];
    size_t to = _text.size();
    if (size_t(line) + 1 < starts.size()) {
        // Before the line break that ends it, or the last character of a line that's full.
        to = starts[size_t(line) + 1] - 1;
    }
    _cursor = std::min(from + size_t(std::max(0, column)), to);
    while (_cursor > 0 && _cursor < _text.size() && following(_text[_cursor]))
        --_cursor;
}

void TextEdit::home(int columns) {
    int line = 0;
    int column = 0;
    cursorAt(columns, line, column);
    moveTo(columns, line, 0);
}

void TextEdit::lineEnd(int columns) {
    int line = 0;
    int column = 0;
    cursorAt(columns, line, column);
    moveTo(columns, line, columns);
}

void TextEdit::up(int columns) {
    int line = 0;
    int column = 0;
    cursorAt(columns, line, column);
    if (line > 0)
        moveTo(columns, line - 1, column);
    else
        _cursor = 0;
}

void TextEdit::down(int columns) {
    int line = 0;
    int column = 0;
    cursorAt(columns, line, column);
    if (line + 1 < int(lineStarts(columns).size()))
        moveTo(columns, line + 1, column);
    else
        _cursor = _text.size();
}

} // namespace reluva::platformer
