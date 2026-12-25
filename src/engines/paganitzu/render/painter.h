// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/formats/messages.h"
#include "engines/paganitzu/game/part_state.h"
#include "engines/paganitzu/render/artwork.h"
#include "graphics/draw.h"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace reluva::paganitzu {

/** EGA's colours, as the game uses them. */
namespace ega {
constexpr uint8_t kBlack = 0;
constexpr uint8_t kBlue = 1;
constexpr uint8_t kGreen = 2;
constexpr uint8_t kCyan = 3;
constexpr uint8_t kRed = 4;
constexpr uint8_t kMagenta = 5;
constexpr uint8_t kBrown = 6;
constexpr uint8_t kGray = 7;
constexpr uint8_t kLightBlue = 9;
constexpr uint8_t kLightGreen = 10;
constexpr uint8_t kLightCyan = 11;
constexpr uint8_t kLightRed = 12;
constexpr uint8_t kLightMagenta = 13;
constexpr uint8_t kYellow = 14;
constexpr uint8_t kWhite = 15;
} // namespace ega

/** CGA's, by what they are in play; elsewhere they're cyan, magenta and white (CgaColors). */
namespace cga {
constexpr uint8_t kGreen = 1;
constexpr uint8_t kRed = 2;
constexpr uint8_t kBrown = 3;
} // namespace cga

/** What something is drawn in on either display. */
struct Ink {
    uint8_t ega = 0;
    uint8_t cga = 0;

    constexpr Ink() = default;
    /** BASIC draws a colour CGA hasn't got as its last (seen in films). */
    constexpr Ink(uint8_t color) : Ink(color, std::min(color, kLastCga)) {} // NOLINT(google-explicit-constructor)
    constexpr Ink(uint8_t onEga, uint8_t onCga) : ega(onEga), cga(onCga) {}

    static constexpr uint8_t kLastCga = 3;
};

enum class PanelNumber { kRoom, kScore, kLives, kBonus, kKeys };

/** How BASIC's PUT brings a picture's colours together with the screen's. */
enum class Put { kOr, kAnd, kXor };

/** How a part's panel looks where the parts differ. */
struct PanelLook {
    int left;    ///< Its box's left edge, in pixels.
    int message; ///< Its labels.
    Ink color;
    int key; ///< The room tile of one.
};

/**
 * A part's screen of 320x200, drawn on a piece at a time as the original
 * does: what isn't drawn over stays. Takes no time; that's the Stage's.
 */
class Painter {
public:
    /** The pictures must outlive it. */
    explicit Painter(const Artwork &art);

    Surface &screen() { return _screen; }
    const Artwork &art() const { return _art; }
    bool isCga() const { return _art.display == Display::kCga; }
    /** What a pixel of it is on this display. */
    uint8_t shade(Ink ink) const { return isCga() ? ink.cga : ink.ega; }

    /** Where a cell's top left corner is. */
    static Point placeOf(int cell);
    /** The rectangle from one cell's top left to another's bottom right. */
    static Rect areaOf(int first, int last);

    /** One of the room's tiles. */
    ///@{
    void tile(int number, Point at);
    void tile(int number, int cell) { tile(number, placeOf(cell)); }
    void tile(int number, int cell, Put how);
    /** From now on they're Part 3's other world's, or the room's own again. */
    void showOtherTiles(bool on) { _tiles = on ? &_art.otherTiles : &_art.tiles; }
    ///@}
    /** Swaps every pixel for the opposite colour. */
    void invert(Rect area);

    /** The panel's edges and labels, and its numbers. */
    ///@{
    static constexpr Rect kLivesPicture{6, 79, 22, 95};
    void panel(const PanelLook &look);
    void number(PanelNumber which, const PartState &state);
    ///@}
    /** A number in so many digits, its ones' picture at `ones`. */
    void number(int value, int digits, Point ones);

    void text(std::span<const MessageLine> lines);
    /** The same, in another colour than its own. */
    void text(std::span<const MessageLine> lines, Ink ink);
    void message(int number) { text(_art.messages.message(size_t(number))); }
    /** Writes on, from `pen`, its place after it. */
    void write(std::string_view text, Point &pen, Ink ink) { _art.font.write(_screen, text, pen, shade(ink)); }

    struct Edges {
        Ink dark;
        Ink bright;
    };
    /** The part's own for its boxes. */
    Edges edges() const;
    /** An empty box. */
    void box(Rect area) { box(area, edges()); }
    void box(Rect area, Edges edges);
    void fill(Rect area, Ink ink);
    void line(Point from, Point to, Ink ink);
    /** The area's edges, a pixel each. */
    void outline(Rect area, Ink ink);
    /** An arrow, its point at `tip`. */
    ///@{
    void arrowRight(Point tip, Ink ink);
    void arrowDown(Point tip, Ink ink);
    void arrowLeft(Point tip, Ink ink);
    ///@}

    void clear() { fill({0, 0, _screen.w, _screen.h}, ega::kBlack); }
    /** The lines with each letter's edge in black, to be read over a picture. */
    void outlined(std::span<const MessageLine> lines);
    /** A line's two arrows, their points towards it. */
    void arrows(Point left, Point right, Ink ink);
    /** A cross of five pixels each way. */
    void star(Point middle, Ink ink);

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
    const Artwork &_art;
    const std::vector<Surface> *_tiles;
    Surface _screen;
};

} // namespace reluva::paganitzu
