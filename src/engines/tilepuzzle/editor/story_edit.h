// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "engines/tilepuzzle/formats/story.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::tilepuzzle {

/** A story being written, with undo. Text goes in where the caret is, which goes by the lines as they're shown. */
class StoryEdit {
public:
    /** A place in the text. */
    struct Caret {
        size_t page = 0;
        size_t line = 0; // of the page's, as written
        size_t at = 0;   // in bytes, between two characters
        /** Equal when they're the same place. */
        bool operator==(const Caret &) const = default;
    };
    /** Where to take the caret. */
    enum class Move { kLeft, kRight, kUp, kDown, kRowStart, kRowEnd };

    /** Edits a copy of the story, from its start. */
    explicit StoryEdit(const Story &story);

    /** The story as it is now, each page with one line at least. */
    const Story &story() const { return _now.story; }
    /** The same as it's kept: without the empty lines pages end in, and the spaces lines do. */
    Story finished() const;
    /** The page the caret is on, and the caret. */
    ///@{
    const StoryPage &page() const { return _now.story.pages[_now.caret.page]; }
    const Caret &caret() const { return _now.caret; }
    ///@}
    /** Which of the page's rows (storyRows) the caret is on. */
    size_t row() const;

    /** Text at the caret: a word is one step to undo. */
    void type(std::string_view utf8);
    /** Ends the line at the caret. */
    void breakLine();
    /** Takes away the character before the caret or after it; between two lines, their break. */
    void erase(bool before);
    /** Moves the caret, on its page. */
    void go(Move move);
    /** Puts the caret on a row of its page, before the character in that column. */
    void place(size_t row, size_t column);

    /** Goes to the page before or after. */
    void turnPage(bool back);
    /** Puts an empty page after this one, and goes there; false if there are as many as a story can have. */
    bool addPage();
    /** Takes the page away; the last one left is emptied. */
    void removePage();
    /** The page's picture, and the story's tune. */
    ///@{
    void setPicture(const std::string &file);
    void setMusic(const std::string &file);
    ///@}

    /** Takes back the last change, or makes it again; false if there's none. */
    ///@{
    bool undo();
    bool redo();
    ///@}

private:
    struct State {
        Story story;
        Caret caret;
    };

    std::string &line() { return _now.story.pages[_now.caret.page].lines[_now.caret.line]; }
    void change();
    size_t columnOf(size_t row) const;

    State _now;
    std::vector<State> _undo;
    std::vector<State> _redo;
    bool _typing = false;          // the last thing done was typing
    std::optional<size_t> _column; // the one Up and Down keep to over shorter rows
};

} // namespace reluva::tilepuzzle
