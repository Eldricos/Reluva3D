// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Draws a menu's layout (formats/gui.h) into an RGBA32 surface: each
// control's border, fill and text, with the game's pictures and fonts.
// The game draws them through OpenGL; Reluva draws on the CPU, the surface
// going over the 3D frame as its overlay, so that a frame's pixels are the
// same on every system (systems/menus.md).

#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/formats/txi.h"
#include "engines/odyssey/kotor/resources.h"

#include "common/types.h"
#include "image/image.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {

/** A picture of the interface's, decoded, with what its TXI says of it. */
struct GUIPicture {
    image::Image image; ///< Its top row first
    bool read = false;
    bool additive = false; ///< Its TXI's `blending additive`
    // A font's: each character's box, by its code, and the TXI's numbers.
    std::vector<TXI::Glyph> glyphs;
    float fontHeight = 0; ///< In pixels
    float spacingR = 0;   ///< Pixels between characters
};

/** The interface's pictures, each read once: its TPC, or else its TGA, as textures are. */
class GUIPictures {
public:
    explicit GUIPictures(const kotor::Resources &resources) : _resources(resources) {}

    /** The picture of a resref, case ignored; its `read` false if there's none. */
    const GUIPicture &get(std::string_view name);
    /** Forgets them all, as a module's change of packs needs. */
    void clear() { _pictures.clear(); }

private:
    const kotor::Resources &_resources;
    std::map<std::string, GUIPicture> _pictures;
};

/** How a menu puts its panel in a window bigger than the layout's (gui.md). */
enum class GUIPlacement {
    kAsGiven,    ///< At its extent, as the main menus made for a size are
    kCentred640, ///< Moved by half the window's excess over 640 x 480 (flags 0x30)
    kCentredBox, ///< Its own box centred in the window (flag 0x8)
};

/** The panel's box on a window `screenW` by `screenH`, by 0x40a830. */
GUIExtent placePanel(const GUIExtent &panel, GUIPlacement placement, int screenW, int screenH);

/**
 * The main menu's layout for a window `screenW` wide: those made for 800,
 * 1024, 1280 and 1600, and `mainmenu` (for 640 x 480) for any other
 * width, by 0x6775fe.
 */
std::string mainMenuLayout(int screenW);

/** How a control is to be drawn, beyond what its layout says. */
struct GUIControlState {
    bool highlighted = false; ///< The pointer is over it: its HILIGHT is drawn
    bool selected = false;    ///< A toggle that's on
    std::string text;         ///< Takes the place of its TEXT's when not empty
    int value = -1;           ///< A slider's or progress bar's, 0 to its MAXVALUE; else its CURVALUE is drawn
    std::string picture;      ///< When not empty, drawn over its box in place of its border's fill
    bool hidden = false;      ///< Not drawn at all
};

/** Draws layouts. */
class GUIPainter {
public:
    /** Reads pictures through `pictures`, and strings through `talk` (which may be null). */
    GUIPainter(GUIPictures &pictures, const TalkTable *talk) : _pictures(pictures), _talk(talk) {}

    /**
     * Draws a layout on `target`, an RGBA32 surface the window's size:
     * the panel where `placement` puts it, then each control in the
     * file's order, from the panel's top left. `state` gives each
     * control's state, by its tag in lower case.
     */
    void draw(Surface &target, const GUILayout &layout, GUIPlacement placement,
              const std::map<std::string, GUIControlState> &state = {});
    /** Draws one control, its extent counted from (x, y). */
    void drawControl(Surface &target, const GUIControl &c, int x, int y, const GUIControlState &state);
    /** Draws a border over a box: its fill, its edges and its corners. */
    void drawBorder(Surface &target, const GUIBorder &b, const GUIExtent &box, float alpha);
    /** Writes `s` in a font within a box, as `alignment` puts it; with `clip`, only the lines that fit in it. */
    void drawText(Surface &target, std::string_view font, std::string_view s, const GUIExtent &box, int32_t alignment,
                  const std::array<float, 3> &color, float alpha, bool clip = false, int firstLine = 0);

    /**
     * Draws a list's scroll bar, its extent counted from (x, y), for a
     * list of `total` rows showing `shown` from `first`.
     */
    void drawScrollBar(Surface &target, const GUIControl &bar, int x, int y, int first, int shown, int total);

    /** Which of a scroll bar's arrows (x, y) is on, as drawScrollBar() puts them: -1 up or left, 1 down or right, 0 none. */
    int scrollBarArrowAt(const GUIControl &bar, int x, int y, int px, int py);
    /** How wide `s` is in a font, in pixels. */
    int textWidth(std::string_view font, std::string_view s);
    /** How many lines drawText() breaks `s` into at `width`. */
    int lineCount(std::string_view font, std::string_view s, int width);
    /** A font's line's height, in pixels; 0 for a font that isn't there. */
    int lineHeight(std::string_view font);

    /** The text a control shows: its TEXT's string, or else its STRREF's. */
    std::string textOf(const GUIText &t) const;
    /** The pictures it draws with. */
    GUIPictures &pictures() const { return _pictures; }

private:
    GUIPictures &_pictures;
    const TalkTable *_talk;
};

/**
 * Draws a picture's rectangle (u0, v0)-(u1, v1), fractions of it, into
 * (x, y, w, h) of `target`, by bilinear sampling, tinted by `tint` and
 * `alpha`: blended by its alpha, or added if it's additive. `turns`
 * quarter-turns it clockwise first.
 */
void drawPicture(Surface &target, const GUIPicture &p, float u0, float v0, float u1, float v1, int x, int y, int w,
                 int h, const std::array<float, 3> &tint, float alpha, int turns = 0);

/**
 * Draws a whole picture into the box (x, y, w, h), turned `radians`
 * clockwise about the box's centre, as drawPicture() blends it.
 */
void drawPictureTurned(Surface &target, const GUIPicture &p, int x, int y, int w, int h,
                       const std::array<float, 3> &tint, float alpha, float radians);

} // namespace reluva::odyssey
