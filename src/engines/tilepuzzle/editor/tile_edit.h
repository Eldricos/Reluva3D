// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/render/art.h"
#include "graphics/draw.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

/** What the tile painter says of a tile: "Water, second picture". */
const char *tileName(Tile tile);
/** Whether it's drawn in link colours, its magenta and pink standing for them (Art::drawLinked). */
bool isLinked(Tile tile);
/** Whether it fills cells by itself; else it's something on the floor. */
bool isOfGround(Tile tile);
/** The picture shown in turn with this one, as in water or a walking player; the same one if it stands still. */
Tile otherFrame(Tile tile);
/** The same thing's pictures the other ways it goes, turned or mirrored from this one's; none for most tiles. */
std::vector<std::pair<Tile, TilePixels>> otherWays(Tile tile, const TilePixels &picture);

/**
 * A game's pictures being drawn, with undo. What's done between begin() and
 * commit() is one step. A picture with nothing in it stands for the engine's
 * own, as it does in the game's file.
 */
class TileEdit {
public:
    /** Edits a copy of the pictures; nothing is unsaved yet. */
    explicit TileEdit(const Art &art);

    /** A tile's picture as it is now, and the engine's own. */
    ///@{
    const TilePixels &pixels(Tile tile) const { return _now[size_t(tile)]; }
    const TilePixels &own(Tile tile) const { return _own.pixels(tile); }
    ///@}
    /** Whether the tile is drawn otherwise than by the engine's own picture. */
    bool isGames(Tile tile) const;

    /** Starts a change to that tile; goes back to where that was; ends it. */
    ///@{
    void begin(Tile tile);
    void restart() { _now = _before.pictures; }
    void commit();
    ///@}
    /** Draws a line of a colour, or of kClear; what's outside the tile is left out. */
    void line(Tile tile, Point from, Point to, uint8_t color);
    /** Fills the area of one colour around a pixel, which is inside the tile. */
    void fill(Tile tile, Point at, uint8_t color);
    /** Gives it another picture. */
    void set(Tile tile, const TilePixels &picture) { _now[size_t(tile)] = picture; }
    /** Moves the picture by a pixel; what leaves one side comes in at the other. */
    void shift(Tile tile, Direction way);

    /** Takes back the last change, or makes it again, and says which tile it began with; false if there's none. */
    ///@{
    bool undo(Tile &tile) { return step(_undo, _redo, tile); }
    bool redo(Tile &tile) { return step(_redo, _undo, tile); }
    ///@}

    /** Whether something isn't saved. */
    bool isUnsaved() const { return _now != _saved; }
    /**
     * Writes the tiles changed since they were last saved into the game's
     * sheet, which is made if there's none. The rest of it stays as it is,
     * whatever another program has done to it; a tile that's the engine's
     * again is left empty in it.
     */
    Error save(const std::filesystem::path &file);
    /** Has the game drawn with these. */
    void showIn(Art &art) const;

private:
    using Pictures = std::array<TilePixels, size_t(Tile::kCount)>;
    struct Step {
        Tile tile = Tile::kFloor;
        Pictures pictures;
    };

    bool step(std::vector<Step> &from, std::vector<Step> &to, Tile &tile);

    Art _own;
    Pictures _now;
    Pictures _saved;
    Step _before;
    std::vector<Step> _undo;
    std::vector<Step> _redo;
};

} // namespace reluva::tilepuzzle
