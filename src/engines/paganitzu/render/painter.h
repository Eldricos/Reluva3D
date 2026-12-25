// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/formats/messages.h"
#include "engines/paganitzu/game/state.h"
#include "engines/paganitzu/render/artwork.h"
#include "graphics/draw.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace reluva::paganitzu {

/** The numbers of the tiles that a room's cells alone don't call for. */
namespace tile {
constexpr int kAl = 0; ///< To the right; then half way, and both to the left.
constexpr int kFirstPuff = 4;
constexpr int kLastPuff = 9;
constexpr int kSnakeRight = 10; ///< Four each way.
constexpr int kSnakeLeft = 14;
constexpr int kKey = 18;
constexpr int kStoneCrumbles = 19; ///< Four.
constexpr int kWallCrumbles = 20;  ///< Two.
constexpr int kGlow = 25;
constexpr int kFloor = 27;
constexpr int kBoulder = 28;
constexpr int kSunkBoulder = 29;
constexpr int kGem = 30;
constexpr int kFirstSparkle = 31;
constexpr int kSpiderHalfWay = 42;
constexpr int kShot = 43;
constexpr int kBurning = 44; ///< Two.
constexpr int kStone = 46;
constexpr int kBrokenPipe = 81;
constexpr int kBaldAl = 83;    ///< Four, as kAl.
constexpr int kFlyingWig = 87; ///< Four, the last as it lies.
constexpr int kDoor = 91;
constexpr int kSpearPoint = 92;
constexpr int kAlStruck = 93;
constexpr int kAlCrumbles = 94; ///< Six; the last is what's left of him.
constexpr int kAlsRemains = 99;
} // namespace tile

/** EGA's colours, as the game uses them. */
namespace ega {
constexpr uint8_t kBlack = 0;
constexpr uint8_t kBlue = 1;
constexpr uint8_t kGreen = 2;
constexpr uint8_t kCyan = 3;
constexpr uint8_t kRed = 4;
constexpr uint8_t kGray = 7;
constexpr uint8_t kLightBlue = 9;
constexpr uint8_t kLightGreen = 10;
constexpr uint8_t kLightCyan = 11;
constexpr uint8_t kYellow = 14;
constexpr uint8_t kWhite = 15;
} // namespace ega

/** How Al looks as his state doesn't tell: half way to his cell, or how he died. */
struct AlsLook {
    bool halfWay = false;
    bool turnedToStone = false;
};

/**
 * Part 1's screen of 320x200, drawn on a piece at a time as the original
 * does: what isn't drawn over stays. Takes no time; that's the Stage's.
 */
class Painter {
public:
    /** The pictures must outlive it. */
    explicit Painter(const Artwork &art);

    Surface &screen() { return _screen; }
    const Artwork &art() const { return _art; }

    /** Where a cell's top left corner is. */
    static Point placeOf(int cell);
    /** The rectangle from one cell's top left to another's bottom right. */
    static Rect areaOf(int first, int last);

    /** One of the room's tiles. */
    ///@{
    void tile(int number, Point at);
    void tile(int number, int cell) { tile(number, placeOf(cell)); }
    ///@}
    /** A cell as it stands, or the cells from one to another; not Al, whom the state's cells don't show. */
    ///@{
    void cell(const State &state, int cell);
    void cells(const State &state, int first, int last);
    ///@}
    void al(const State &state, AlsLook look);
    void room(const State &state, AlsLook look);
    /** A creature half way: floor where it was, the tile short of its cell by nearly half. */
    void halfWay(int number, int cell, int step);
    /** Clears what halfWay() left short of the cell, if it's floor there. */
    void clearHalfWay(const State &state, int cell, int step);
    /** A spear's shaft, in the rows from `top` to `bottom`. */
    void shaft(int cell, int top, int bottom);
    /** Swaps every pixel for the opposite colour. */
    void invert(Rect area);

    /** The panel's edges and labels, and its numbers. */
    ///@{
    void panel();
    void numbers(const State &state);
    ///@}
    /** A number in so many digits, its ones' picture at `ones`. */
    void number(int value, int digits, Point ones);

    void text(std::span<const MessageLine> lines) { text(lines, -1); }
    /** The same, in another colour than its own unless `color` is -1. */
    void text(std::span<const MessageLine> lines, int color);
    void message(int number) { text(_art.messages.message(size_t(number))); }
    /** Writes on, from `pen`, its place after it. */
    void write(std::string_view text, Point &pen, uint8_t color) { _art.font.write(_screen, text, pen, color); }

    /** An empty box with the game's edges. */
    void box(Rect area);
    void fill(Rect area, uint8_t color);
    /** An arrow, its point at `tip`. */
    ///@{
    void arrowRight(Point tip, uint8_t color);
    void arrowDown(Point tip, uint8_t color);
    void arrowLeft(Point tip, uint8_t color);
    ///@}

    void clear() { fill({0, 0, _screen.w, _screen.h}, ega::kBlack); }
    /** The lines with each letter's edge in black, to be read over a picture. */
    void outlined(std::span<const MessageLine> lines);
    /** A line's two arrows, their points towards it. */
    void arrows(Point left, Point right, uint8_t color);
    /** A cross of five pixels each way. */
    void star(Point middle, uint8_t color);

    /** A picture, or a part of one, and a part of the screen as a picture. */
    ///@{
    void picture(const Surface &picture, Point at) { part(picture, {0, 0, picture.w, picture.h}, at); }
    void part(const Surface &picture, Rect part, Point at);
    Surface grab(Rect area) const;
    ///@}
    /** A picture's tiles, column by column, from one of the art's lists. */
    void columns(const std::vector<Surface> &tiles, size_t first, Rect area);
    void picture(const std::vector<Surface> &pictures, size_t number, Point at);

private:
    void line(Point from, Point to, uint8_t color);

    const Artwork &_art;
    Surface _screen;
};

} // namespace reluva::paganitzu
