// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/formats/tileset.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::platformer {

/** A picture's pixel, with its alpha: under 128, clear, as the game draws it. */
struct Rgba {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 0;

    /** Whether the game draws nothing for it. */
    bool clear() const { return a < 128; }
    /** Equal when every field is. */
    bool operator==(const Rgba &) const = default;
};

/** Drawing on a picture, pixel by pixel, for the editor's Pixels panel. */
namespace pixels {

/** The pixel at (x, y); clear outside the picture. */
Rgba at(const image::Image &img, int x, int y);
/** Sets the pixel at (x, y); nothing outside the picture. @return Whether it changed. */
bool put(image::Image &img, int x, int y, Rgba colour);
/**
 * Gives the pixels of one colour joined to (x, y) across and down the
 * colour: every clear pixel counts as one colour, whatever it holds.
 * @return How many changed.
 */
int fill(image::Image &img, int x, int y, Rgba colour);
/** Turns the picture round left to right. */
void mirror(image::Image &img);
/** Turns the picture a quarter round clockwise: `w` x `h` becomes `h` x `w`. */
void turn(image::Image &img);
/**
 * Shapes of whole pixels, from (x0, y0) to (x1, y1), each end's pixel in
 * them, clipped to the picture; the same for the same ends whichever is
 * first. A box or an ellipse is drawn within the box those two pixels are
 * the corners of; `filled`, its inside too.
 * @return Whether a pixel changed.
 */
///@{
bool line(image::Image &img, int x0, int y0, int x1, int y1, Rgba colour);
bool box(image::Image &img, int x0, int y0, int x1, int y1, Rgba colour, bool filled);
bool ellipse(image::Image &img, int x0, int y0, int x1, int y1, Rgba colour, bool filled);
///@}
/** A `w` x `h` part of the picture from (x, y); clear where it's past the picture. */
image::Image cut(const image::Image &img, int x, int y, int w, int h);
/** Copies `from` into `into` with its top left at (x, y), clipped, its clear pixels too. */
void paste(image::Image &into, const image::Image &from, int x, int y);
/** The colours a picture has, clear left out, the most used first, at most `most`. */
std::vector<Rgba> colours(const image::Image &img, size_t most);

} // namespace pixels

/**
 * Puts a frame's pixels into a sprite sheet: where it is if it's as big
 * as before; else at the first place with room, top first, the sheet made
 * taller, or wider for a frame wider than it, as it needs. The place it had
 * is cleared, unless another frame shares it.
 * @param handleX Its handle, from its top left, kept within what sprites.ini takes.
 */
void putFrame(SpriteSheet &sheet, const std::string &name, const image::Image &pixels, int handleX, int handleY);

/** A sprite frame, or an animation's frames, as the editor lists them: its frames' names, in order. */
struct FrameGroup {
    std::string label;
    std::vector<std::string> frames;
};

/**
 * The engine's frames and the game's, by name, an animation's together:
 * frames named as one with a digit at the end, from 0 ("walker0",
 * "walker1"), but not those whose names end in a number ("item.100").
 */
std::vector<FrameGroup> frameGroups(const SpriteFrames &builtin, const SpriteFrames &own);

/** Takes a frame out of a sheet, its pixels cleared unless another frame shares them. */
void takeFrame(SpriteSheet &sheet, const std::string &name);

/** What the Pixels panel draws on: a tile, or a sprite frame by name. */
struct PixelTarget {
    bool frame = false;
    int tile = 0;
    std::string name;

    /** Equal when every field is. */
    bool operator==(const PixelTarget &) const = default;
};

/** A picture being drawn, as it was before a step of drawing, to go back to. */
struct PixelState {
    PixelTarget target;
    image::Image pixels;
    int handleX = 0;
    int handleY = 0;
    bool own = true; // a frame: the game's own, not the engine's
    // A step that made tiles.png taller (undone, or redone): its height to go back to, in pixels, 0 for any other
    // step; what was below its last whole row of tiles, which the new row cleared; and how many times the tiles had
    // been saved, since a save lets other levels use the new tiles.
    int tilesHeight = 0;
    image::Image tilesBelow;
    int tileSaves = 0;
};

/**
 * The Pixels panel's undo and redo, its own: each step the picture of one
 * tile or frame as it was before it. The oldest go past kMaxSteps.
 */
class PixelHistory {
public:
    static constexpr size_t kMaxSteps = 200;

    /** A step done: what it changed, as it was before. What was undone can't be redone after it. */
    void done(PixelState before);
    /** The step undo or redo would go back to; null when there's none. */
    ///@{
    const PixelState *nextUndo() const { return _undo.empty() ? nullptr : &_undo.back(); }
    const PixelState *nextRedo() const { return _redo.empty() ? nullptr : &_redo.back(); }
    ///@}
    /**
     * Goes back a step, or on one: `now` is what nextUndo's or nextRedo's
     * target is now, kept to go the other way.
     * @return What it's to be.
     */
    ///@{
    PixelState undo(PixelState now);
    PixelState redo(PixelState now);
    ///@}
    /** The steps that can be undone, and redone. */
    ///@{
    size_t undoSteps() const { return _undo.size(); }
    size_t redoSteps() const { return _redo.size(); }
    ///@}

private:
    std::vector<PixelState> _undo; // the last done at the back
    std::vector<PixelState> _redo; // the last undone at the back
};

} // namespace reluva::platformer
