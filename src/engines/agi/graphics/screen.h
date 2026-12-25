// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/agi/graphics/canvas.h"
#include "engines/agi/graphics/text.h"
#include "graphics/draw.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace reluva::agi {

/** The screen's size in pixels; a picture's are two of them wide. */
///@{
constexpr int kScreenWidth = 320;
constexpr int kScreenHeight = 200;
///@}

/** The rows and columns of letters the screen holds. */
///@{
constexpr int kTextRows = 25;
constexpr int kTextColumns = 40;
///@}

/** The EGA's 16 colours, as it shows them until a program changes them. */
inline constexpr std::array<Color, 16> kColours = {{
    {0x00, 0x00, 0x00},
    {0x00, 0x00, 0xaa},
    {0x00, 0xaa, 0x00},
    {0x00, 0xaa, 0xaa},
    {0xaa, 0x00, 0x00},
    {0xaa, 0x00, 0xaa},
    {0xaa, 0x55, 0x00},
    {0xaa, 0xaa, 0xaa},
    {0x55, 0x55, 0x55},
    {0x55, 0x55, 0xff},
    {0x55, 0xff, 0x55},
    {0x55, 0xff, 0xff},
    {0xff, 0x55, 0x55},
    {0xff, 0x55, 0xff},
    {0xff, 0xff, 0x55},
    {0xff, 0xff, 0xff},
}};

/** The colours letters are written in, kept to be set again. */
struct TextColours {
    uint8_t ink = 0;
    uint8_t paper = 0;
    int foreground = 0; ///< As they were asked for, which is what matters when the text screen comes or goes.
    int background = 0;
};

/** Where a message's window goes. What isn't given is worked out from the message. */
struct WindowPlace {
    std::optional<int> row;     // of the first line, from the picture's first
    std::optional<int> column;  // of its left edge
    std::optional<int> width;   // the widest a line may be, in letters
    std::optional<int> lines{}; // how many there's room for; it's then as wide as `width`, whatever the message
};

/** The screen as an EGA shows it: the picture, and letters and messages over it. */
class Screen {
public:
    /** Black, with the picture at the top. */
    Screen();

    /** Its pixels, as numbers of `kColours` (CLUT8). */
    const Surface &surface() const { return _surface; }

    /** Puts the picture's top at a row of letters, as `configure.screen` does. */
    void setPictureRow(int row) { _pictureRow = row; }
    /** That row. */
    int pictureRow() const { return _pictureRow; }

    /** Which half of a canvas's pixels is shown. */
    enum class Shown { kColours, kPriorities };
    /** Shows a canvas, over anything there. */
    void showPicture(const Canvas &canvas, Shown shown = Shown::kColours);
    /** Shows a part of it; the rectangle is in the canvas's pixels. */
    void showPart(const Canvas &canvas, Rect part, Shown shown = Shown::kColours);

    /**
     * Sets the letters' colours, 0-15. Over pictures there are only two
     * ways: any background but 0 gives black on white, and 0 gives the
     * foreground's colour on black.
     */
    void setTextColours(int foreground, int background);
    /** The colours now, and to go back to them. */
    ///@{
    const TextColours &textColours() const { return _colours; }
    void setTextColours(const TextColours &colours) { _colours = colours; }
    ///@}
    /** Writes from a cell on. A line that's full goes on in the next row, at the first column. */
    void write(int row, int column, std::string_view text) { write(row, column, text, 0); }
    /** Clears whole cells, the last row and column among them: white for any colour but 0. */
    void clearCells(int top, int left, int bottom, int right, int colour);
    /** Clears one cell, in the colour behind the letters. */
    void clearCell(int row, int column);
    /** Writes with every other pixel white, for what can't be chosen in a menu. */
    void writeFaint(int row, int column, std::string_view text);

    /** Draws a white box with a black line around it, for a menu; the rectangle is in cells. */
    void drawBox(const Rect &cells);
    /** Takes a box away: the picture under it is shown again. */
    void eraseBox(const Rect &cells, const Canvas &canvas);

    /**
     * Shows a screen for letters alone (`text.screen`): empty, and in the
     * colours set for them, of which any will do for either. The picture
     * isn't shown there.
     */
    void openTextScreen();
    /** Goes back to the picture (`graphics`). */
    void closeTextScreen(const Canvas &canvas);
    /** Whether the text screen is shown. */
    bool textScreenOpen() const { return _textScreen; }

    /**
     * Shows a message in a window, in place of one that's open.
     * @return Where its letters are: the rows and columns inside its edge.
     */
    Rect openWindow(std::string_view message, const WindowPlace &place, const TextValues &values);
    /** Takes it away, if one is open: what's under it is drawn again. */
    void closeWindow(const Canvas &canvas);
    /** Whether a message is shown. */
    bool windowOpen() const { return !_window.isEmpty(); }

private:
    void write(int row, int column, std::string_view text, int firstColumn);
    int pictureTop() const;
    /** Fills a rectangle given in a picture's pixels, from its top. */
    void fillPart(Rect part, uint8_t colour);
    /** The same in white, with a line around it a pixel in from its edge. */
    void fillFramed(const Rect &part, uint8_t line);
    /** Cells as a rectangle in a picture's pixels, from its top. */
    Rect partOf(const Rect &cells) const;

    Surface _surface;
    int _pictureRow = 0;
    TextColours _colours;
    bool _textScreen = false;
    Rect _window; // in a picture's pixels, from its top
};

} // namespace reluva::agi
