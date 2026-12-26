// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** The most a typed value holds, in bytes: as much as a level file takes in one. */
constexpr size_t kMaxTyped = 4096;

/**
 * Text being typed, with a cursor: the editor's fields. Printable ASCII
 * only, and with `lines` line breaks too, stored as `\n`; other bytes a
 * text is given are kept, and a UTF-8 character of several is stepped
 * over and deleted whole. Shown as lines of so many columns, a character
 * to a column (as the font draws them, not a byte to one), each line
 * broken where its text breaks or where it fills the columns.
 */
class TextEdit {
public:
    TextEdit() = default;
    /** The text, with the cursor at its end; cut to `most` bytes, between characters, if it's longer. */
    explicit TextEdit(std::string text, bool lines = false, size_t most = kMaxTyped);

    const std::string &text() const { return _text; }
    /** Where the cursor is: before the character of this place, or at the end. */
    size_t cursor() const { return _cursor; }
    bool lines() const { return _lines; }
    /** The most bytes it holds. */
    size_t most() const { return _most; }

    /** Puts what can be typed of `typed` at the cursor, up to most() in all; a line break only with `lines`. */
    void insert(std::string_view typed);
    /** Backspace takes the character before the cursor, and Delete the one after. */
    ///@{
    void backspace();
    void erase();
    ///@}
    /** Moves the cursor a character back or on, to the text's start or end. */
    ///@{
    void left();
    void right();
    void start() { _cursor = 0; }
    void end() { _cursor = _text.size(); }
    ///@}
    /**
     * Home and End: to the start or the end of the line shown that the
     * cursor is on, at `columns`.
     */
    ///@{
    void home(int columns);
    void lineEnd(int columns);
    ///@}
    /** Up and down a line shown, at `columns`, keeping the column where the line is long enough. */
    void up(int columns);
    void down(int columns);

    /** Where each line shown starts in the text, at `columns`: the first at 0; one at least. */
    std::vector<size_t> lineStarts(int columns) const;
    /** The line shown that the cursor is on, and its column in it, at `columns`. */
    void cursorAt(int columns, int &line, int &column) const;
    /** The cursor to a line shown and a column of it, at `columns`: to the line's end where it's shorter. */
    void moveTo(int columns, int line, int column);

private:
    std::string _text;
    size_t _cursor = 0;
    bool _lines = false;
    size_t _most = kMaxTyped;
};

} // namespace reluva::platformer
