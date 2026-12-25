// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 1 to 3's windows, with text in them. See
// docs/engines/keen/systems/vorticons-screen.md.

#include "engines/keen/picture.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::keen::vorticons {

class Console;
class Page;

/** Draws windows and writes in them, straight onto what's shown, a letter to a place of 8 x 8 pixels. */
class Windows {
public:
    /** Which of the two kinds of letters: white on blue ones are 128 further on. */
    enum class Letters { kNormal, kHighlit };
    /** The middle of most windows. */
    ///@{
    static constexpr int kMiddleColumn = 23;
    static constexpr int kMiddleRow = 11;
    ///@}

    /** All three have to outlive it. */
    Windows(const std::vector<Picture> &glyphs, Page &page, Console &console)
        : _glyphs(glyphs), _page(page), _console(console) {}

    /** Opens a window of so many letters in the middle, growing. */
    void open(int width, int height);
    /** Draws one at once, there too. */
    void draw(int width, int height);
    /** Draws one by its frame's corners. */
    void drawAt(int left, int top, int right, int bottom);

    /** Writes from where the last letter went: "\n" goes to the next line, "\r" back to the line's start. */
    void print(std::string_view text, Letters letters = Letters::kNormal);
    /** Writes in the middle of line `row` of the last window. */
    void printInMiddle(std::string_view text, int row);
    /** Where the next letter goes. */
    ///@{
    void setPlace(int column, int row);
    /** Where the last window's lines start from now on; its first column unless this says otherwise. */
    void setMargin(int column) { _margin = column; }
    int column() const { return _column; }
    int row() const { return _row; }
    ///@}

    /** Draws a letter anywhere: `pixels` further down than its row, or up if below 0. */
    void drawLetter(int column, int row, uint8_t letter, int pixels = 0);
    /** Fills the last window and its frame with nothing. */
    void close();

    /** Waits for a key that has a character, with a cursor turning; gives that. */
    char waitForKey();
    /** Waits for any key or button, likewise, and for the buttons to be let go. */
    void waitForAnything();
    /** The player types up to `most` characters, in capitals, until Enter or Escape. */
    std::string type(size_t most);
    /** Shows what has been written. */
    void show();

private:
    const std::vector<Picture> &_glyphs;
    Page &_page;
    Console &_console;
    // The last window's frame.
    int _left = 0;
    int _top = 0;
    int _right = 0;
    int _bottom = 0;
    int _margin = 0;
    int _column = 0;
    int _row = 0;
};

} // namespace reluva::keen::vorticons
