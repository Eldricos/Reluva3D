// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Windows, words and pictures over a page, as episodes 4 and 5 put them
// there. See docs/engines/keen/systems/galaxy-windows.md.

#include "engines/keen/galaxy/page.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace reluva::keen::galaxy {

class Console;
struct Font;
struct Graphics;

/** The fonts, by number. */
enum class Letters : uint8_t { kUsual, kSmall, kStory };

/** Draws by places on the screen, and keeps where words come next. */
class Canvas {
public:
    /** Part of the screen, in pixels like all here. */
    struct Area {
        int left = 0;
        int top = 0;
        int width = 0;
        int height = 0;
    };
    /** How big something is, in pixels. */
    struct Size {
        int width = 0;
        int height = 0;
    };
    /** What a line that's typed may be. */
    struct Limits {
        size_t characters = 0;
        int width = 0; ///< In pixels; 0 for any.
        bool canCancel = true;
    };
    /** The colour of words on white. */
    static constexpr uint8_t kBlackOnWhite = 15;

    /** Draws on a page. All three have to outlive it. */
    Canvas(Console &console, const Graphics &graphics, Page &page)
        : _console(console), _graphics(graphics), _page(&page) {}

    /** Draws on another page from now on. */
    void setPage(Page &page) { _page = &page; }
    /** Which of the game's letters it writes with. */
    void setLetters(Letters letters) { _letters = letters; }
    /** What letters turn over in the colours under them. */
    void setColor(uint8_t color) { _color = color; }

    // Words, line by line.

    /** Opens a white window in the middle of the screen, of so many 8x8 places, and has the words go in it. */
    void open(int columns, int rows);
    /** Where words go: they're in its middle when centred, and a new line starts at its left. */
    void setArea(const Area &area);
    /** Where words go now. */
    const Area &area() const { return _area; }
    /** Where the next words come. */
    ///@{
    void setX(int x) { _x = x; }
    void setY(int y) { _y = y; }
    int x() const { return _x; }
    int y() const { return _y; }
    ///@}
    /** Writes from there on. */
    void print(std::string_view text);
    /** Writes each line in the middle. */
    void printCentred(std::string_view text);
    /** Writes one line in the middle of the area both ways. */
    void printInMiddle(std::string_view text);

    /** Writes a line at a place, and says where one that goes on from it begins. */
    int write(int x, int y, std::string_view text);
    /** How big some lines are. */
    Size measure(std::string_view text) const;
    /**
     * Has the player type a line at a place.
     * @param text What's there at first.
     * @return     None if it's cancelled.
     */
    std::optional<std::string> type(int x, int y, const std::string &text, const Limits &limits);
    /** Opens a window that asks for a number from 0 up to `most`; none if that isn't what's typed. */
    std::optional<int> askNumber(int columns, std::string_view question, int most);

    // Pictures. Those of whole bytes start at one.

    /** One of Graphics::pictures, by its chunk. */
    void picture(size_t chunk, int x, int y);
    /** One of Graphics::glyphs. */
    void glyph(int number, int x, int y);
    /** A picture of what moves, by its chunk, from its thing's place. */
    void sprite(size_t chunk, int x, int y);
    /** Fills a part of the page with a colour. */
    void fill(const Area &area, uint8_t color);
    /** A line from one place to another, both in it. */
    ///@{
    void across(int left, int right, int y, uint8_t color);
    void down(int top, int bottom, int x, uint8_t color);
    ///@}

    /** Shows the page. */
    void show();
    /** Shows it, and waits for a key for which the player had so many pictures of the monitor's to see it. */
    void showAndWait(int frames);

private:
    const Font &font() const;
    void corner(int number, int x, int y);

    Console &_console;
    const Graphics &_graphics;
    Page *_page;
    Letters _letters = Letters::kUsual;
    uint8_t _color = kBlackOnWhite;
    Area _area;
    int _x = 0;
    int _y = 0;
};

} // namespace reluva::keen::galaxy
