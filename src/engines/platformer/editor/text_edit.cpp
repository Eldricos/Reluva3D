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

// How many bytes a UTF-8 character that starts so has: 0 for a byte no character starts with.
size_t utf8Length(char c) {
    const auto b = uint8_t(c);
    if (b < 0x80)
        return 1;
    if (b >= 0xc2 && b <= 0xdf)
        return 2;
    if (b >= 0xe0 && b <= 0xef)
        return 3;
    if (b >= 0xf0 && b <= 0xf4)
        return 4;
    return 0;
}

char lower(char c) {
    return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
}

// What selectWord takes together: a word's letters and digits (any character of several bytes among them),
// spaces, a line break alone, or the rest.
int wordKind(char c) {
    if (c == '\n')
        return 0;
    if (c == ' ')
        return 1;
    const auto b = uint8_t(c);
    const bool word = b >= 0x80 || (c >= '0' && c <= '9') || (lower(c) >= 'a' && lower(c) <= 'z') || c == '_';
    return word ? 2 : 3;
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
    _cursor = _anchor = _text.size();
}

size_t TextEdit::before(size_t at) const {
    while (at > 0) {
        --at;
        if (!following(_text[at]))
            break;
    }
    return at;
}

size_t TextEdit::after(size_t at) const {
    if (at < _text.size())
        ++at;
    while (at < _text.size() && following(_text[at]))
        ++at;
    return at;
}

void TextEdit::moved(bool extend) {
    if (!extend)
        _anchor = _cursor;
}

std::pair<size_t, size_t> TextEdit::selection() const {
    return {std::min(_anchor, _cursor), std::max(_anchor, _cursor)};
}

std::string TextEdit::selected() const {
    const auto [from, to] = selection();
    return _text.substr(from, to - from);
}

void TextEdit::select(size_t anchor, size_t cursor) {
    const auto place = [&](size_t at) {
        at = std::min(at, _text.size());
        while (at > 0 && at < _text.size() && following(_text[at]))
            --at;
        return at;
    };
    _anchor = place(anchor);
    _cursor = place(cursor);
}

void TextEdit::setCursor(size_t at) {
    select(at, at);
}

void TextEdit::selectWord() {
    size_t at = _cursor;
    // At a line's end, the word before it.
    if (at > 0 && (at == _text.size() || _text[at] == '\n'))
        at = before(at);
    if (at >= _text.size() || _text[at] == '\n') {
        setCursor(_cursor);
        return;
    }
    const int kind = wordKind(_text[at]);
    size_t from = at;
    while (from > 0 && wordKind(_text[before(from)]) == kind)
        from = before(from);
    size_t to = after(at);
    while (to < _text.size() && wordKind(_text[to]) == kind)
        to = after(to);
    select(from, to);
}

void TextEdit::put(const std::string &kept) {
    if (selecting())
        cut();
    // Whole characters, while they fit.
    size_t fits = 0;
    while (fits < kept.size()) {
        size_t next = fits + 1;
        while (next < kept.size() && following(kept[next]))
            ++next;
        if (_text.size() + next > _most)
            break;
        fits = next;
    }
    _text.insert(_cursor, kept, 0, fits);
    _cursor += fits;
    _anchor = _cursor;
}

void TextEdit::insert(std::string_view typed) {
    std::string kept;
    for (const char c : typed) {
        const bool printable = uint8_t(c) >= 32 && uint8_t(c) < 127;
        if (printable || (c == '\n' && _lines))
            kept += c;
    }
    if (!kept.empty())
        put(kept);
}

void TextEdit::paste(std::string_view text) {
    std::string kept;
    for (size_t at = 0; at < text.size();) {
        const char c = text[at];
        if (c == '\r' || c == '\n') {
            kept += _lines ? '\n' : ' ';
            at += c == '\r' && at + 1 < text.size() && text[at + 1] == '\n' ? 2 : 1;
            continue;
        }
        if (c == '\t') {
            kept += ' ';
            ++at;
            continue;
        }
        const size_t length = utf8Length(c);
        bool whole = length > 0 && at + length <= text.size();
        for (size_t i = 1; whole && i < length; ++i)
            whole = following(text[at + i]);
        if (length == 1 && !(uint8_t(c) >= 32 && uint8_t(c) < 127))
            whole = false;
        if (whole)
            kept.append(text.substr(at, length));
        at += whole ? length : 1;
    }
    if (!kept.empty())
        put(kept);
}

std::string TextEdit::cut() {
    const auto [from, to] = selection();
    std::string taken = _text.substr(from, to - from);
    _text.erase(from, to - from);
    _cursor = _anchor = from;
    return taken;
}

void TextEdit::backspace() {
    if (!selecting())
        _anchor = before(_cursor);
    cut();
}

void TextEdit::erase() {
    if (!selecting())
        _anchor = after(_cursor);
    cut();
}

void TextEdit::left(bool extend) {
    if (!extend && selecting())
        _cursor = selection().first;
    else
        _cursor = before(_cursor);
    moved(extend);
}

void TextEdit::right(bool extend) {
    if (!extend && selecting())
        _cursor = selection().second;
    else
        _cursor = after(_cursor);
    moved(extend);
}

void TextEdit::start(bool extend) {
    _cursor = 0;
    moved(extend);
}

void TextEdit::end(bool extend) {
    _cursor = _text.size();
    moved(extend);
}

bool TextEdit::find(std::string_view what, bool back, bool *wrapped) {
    if (wrapped)
        *wrapped = false;
    const size_t n = _text.size();
    if (what.empty() || what.size() > n)
        return false;
    const auto matches = [&](size_t at) {
        for (size_t i = 0; i < what.size(); ++i)
            if (lower(_text[at + i]) != lower(what[i]))
                return false;
        return !following(_text[at]);
    };
    const size_t last = n - what.size(); // the last place one can start
    const auto [from, to] = selection();
    if (!back) {
        for (size_t at = to; at <= last; ++at)
            if (matches(at)) {
                select(at, at + what.size());
                return true;
            }
        for (size_t at = 0; at < to && at <= last; ++at)
            if (matches(at)) {
                if (wrapped)
                    *wrapped = true;
                select(at, at + what.size());
                return true;
            }
        return false;
    }
    for (size_t at = std::min(from, last + 1); at-- > 0;)
        if (matches(at)) {
            select(at, at + what.size());
            return true;
        }
    for (size_t at = last + 1; at-- > from;)
        if (matches(at)) {
            if (wrapped)
                *wrapped = true;
            select(at, at + what.size());
            return true;
        }
    return false;
}

std::vector<size_t> TextEdit::lineStarts(int columns) const {
    columns = std::max(1, columns);
    const size_t n = _text.size();
    std::vector<size_t> starts = {0};
    // Columns are characters, as the font draws them, not bytes.
    for (size_t line = 0;;) {
        size_t at = line;
        int filled = 0;
        while (at < n && _text[at] != '\n' && filled < columns) {
            at = after(at);
            ++filled;
        }
        if (at >= n) {
            // A full last line has an empty one after it, for the cursor at the end.
            if (filled >= columns)
                starts.push_back(n);
            break;
        }
        if (_text[at] == '\n') {
            line = at + 1;
            starts.push_back(line);
            continue;
        }
        // Full, with more to come: broken after the last space in it, or one just past its end, which hangs
        // past the columns; a word as long as the line where it fills it.
        size_t next = at;
        for (size_t q = at + 1; q-- > line;)
            if (_text[q] == ' ') {
                next = q + 1;
                break;
            }
        if (next < n && _text[next] == '\n')
            ++next;
        starts.push_back(next);
        line = next;
    }
    return starts;
}

void TextEdit::cursorAt(int columns, int &line, int &column) const {
    const std::vector<size_t> starts = lineStarts(columns);
    line = int(std::upper_bound(starts.begin(), starts.end(), _cursor) - starts.begin()) - 1;
    column = 0;
    for (size_t at = starts[size_t(line)]; at < _cursor; ++at)
        column += following(_text[at]) ? 0 : 1;
    // After a space hanging past a full line, before its line break, it's at the line's end, not past the columns.
    column = std::min(column, std::max(1, columns));
}

void TextEdit::moveTo(int columns, int line, int column, bool extend) {
    const std::vector<size_t> starts = lineStarts(columns);
    line = std::clamp(line, 0, int(starts.size()) - 1);
    size_t to = _text.size();
    if (size_t(line) + 1 < starts.size()) {
        // Before the line break or the space that ends it, or the last character of a word broken there.
        to = starts[size_t(line) + 1] - 1;
        while (to > 0 && following(_text[to]))
            --to;
    }
    _cursor = starts[size_t(line)];
    for (int i = 0; i < column && _cursor < to; ++i)
        _cursor = after(_cursor);
    _cursor = std::min(_cursor, to);
    moved(extend);
}

bool TextEdit::selectedColumns(int columns, int line, int &first, int &last) const {
    const std::vector<size_t> starts = lineStarts(columns);
    if (!selecting() || line < 0 || line >= int(starts.size()))
        return false;
    const size_t from = starts[size_t(line)];
    const size_t to = size_t(line) + 1 < starts.size() ? starts[size_t(line) + 1] : _text.size();
    const auto [s0, s1] = selection();
    const size_t a = std::max(s0, from);
    const size_t b = std::min(s1, to);
    if (a >= b)
        return false;
    const auto count = [&](size_t upTo) {
        int n = 0;
        for (size_t at = from; at < upTo; ++at)
            n += following(_text[at]) ? 0 : 1;
        return n;
    };
    // A space hanging past a full line, and the line break after it, are one column past its end.
    const int most = std::max(1, columns);
    first = std::min(count(a), most);
    last = std::min(count(b), most + 1);
    return true;
}

void TextEdit::home(int columns, bool extend) {
    int line = 0;
    int column = 0;
    cursorAt(columns, line, column);
    moveTo(columns, line, 0, extend);
}

void TextEdit::lineEnd(int columns, bool extend) {
    int line = 0;
    int column = 0;
    cursorAt(columns, line, column);
    moveTo(columns, line, columns + 1, extend);
}

void TextEdit::up(int columns, bool extend) {
    int line = 0;
    int column = 0;
    cursorAt(columns, line, column);
    if (line > 0)
        moveTo(columns, line - 1, column, extend);
    else
        start(extend);
}

void TextEdit::down(int columns, bool extend) {
    int line = 0;
    int column = 0;
    cursorAt(columns, line, column);
    if (line + 1 < int(lineStarts(columns).size()))
        moveTo(columns, line + 1, column, extend);
    else
        end(extend);
}

} // namespace reluva::platformer
