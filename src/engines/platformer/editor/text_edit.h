// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::platformer {

/** The most a typed value holds, in bytes: as much as a level file takes in one. */
constexpr size_t kMaxTyped = 4096;

/**
 * Text being typed, with a cursor and a selection: the editor's fields.
 * Printable ASCII is typed, and with `lines` line breaks too, stored as
 * `\n`; other bytes a text is given are kept, and a UTF-8 character of
 * several is stepped over, selected and deleted whole. Shown as lines of
 * so many columns, a character to a column (as the font draws them, not a
 * byte to one), each line broken where its text breaks, or after the last
 * space that fits, or, for a word longer than a line, where it fills the
 * columns.
 *
 * The selection runs from an anchor to the cursor; none when they're the
 * same. A move with `extend` takes the selection with it; without, it
 * drops it.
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

    /** Whether some text is selected, and which: from its first byte to the one after its last. */
    ///@{
    bool selecting() const { return _anchor != _cursor; }
    std::pair<size_t, size_t> selection() const;
    std::string selected() const;
    ///@}
    /** Selects from `anchor` to `cursor`, each kept on the text and between characters. */
    void select(size_t anchor, size_t cursor);
    /** Selects the whole text, the cursor at its end. */
    void selectAll() { select(0, _text.size()); }
    /** Selects the word the cursor is in or just after: its letters and digits, or its run of spaces or of others. */
    void selectWord();
    /** The cursor to a place, kept between characters; the selection dropped. */
    void setCursor(size_t at);

    /**
     * Puts what can be typed of `typed` at the cursor, in place of the
     * selection, up to most() in all; a line break only with `lines`. A
     * selection is left as it is when nothing of `typed` can be typed.
     */
    void insert(std::string_view typed);
    /**
     * As insert(), for text pasted from elsewhere: `\r\n` and `\r` are line
     * breaks, a tab is a space, a line break is a space where there are no
     * lines, and a whole UTF-8 character of several bytes is kept.
     */
    void paste(std::string_view text);
    /** Takes the selection away. @return What it held. */
    std::string cut();
    /** Backspace takes the character before the cursor, and Delete the one after; either takes a selection. */
    ///@{
    void backspace();
    void erase();
    ///@}
    /** Moves the cursor a character back or on, to the text's start or end; without `extend`, to the selection's side. */
    ///@{
    void left(bool extend = false);
    void right(bool extend = false);
    void start(bool extend = false);
    void end(bool extend = false);
    ///@}
    /**
     * Home and End: to the start or the end of the line shown that the
     * cursor is on, at `columns`.
     */
    ///@{
    void home(int columns, bool extend = false);
    void lineEnd(int columns, bool extend = false);
    ///@}
    /** Up and down a line shown, at `columns`, keeping the column where the line is long enough. */
    void up(int columns, bool extend = false);
    void down(int columns, bool extend = false);

    /**
     * Selects the next place that has `what`, after the cursor, or the one
     * before the selection with `back`; letters match in either case. One
     * past the text's end is looked for from its other end.
     * @param wrapped Set to whether it went round so.
     * @return Whether there's one.
     */
    bool find(std::string_view what, bool back, bool *wrapped = nullptr);

    /** Where each line shown starts in the text, at `columns`: the first at 0; one at least. */
    std::vector<size_t> lineStarts(int columns) const;
    /** The line shown that the cursor is on, and its column in it, at `columns`: `columns` at most. */
    void cursorAt(int columns, int &line, int &column) const;
    /** The cursor to a line shown and a column of it, at `columns`: to the line's end where it's shorter. */
    void moveTo(int columns, int line, int column, bool extend = false);
    /**
     * The columns of a line shown that the selection covers, at `columns`:
     * from `first` to before `last`, one past the line's characters where
     * the selection takes its line break too, `last` `columns` + 1 at most.
     * @return Whether it covers any.
     */
    bool selectedColumns(int columns, int line, int &first, int &last) const;

private:
    size_t before(size_t at) const; // the character before, or after, a place
    size_t after(size_t at) const;
    void moved(bool extend); // a move's end: the selection taken along or dropped
    void put(const std::string &kept);

    std::string _text;
    size_t _cursor = 0;
    size_t _anchor = 0;
    bool _lines = false;
    size_t _most = kMaxTyped;
};

} // namespace reluva::platformer
