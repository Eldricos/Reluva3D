// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/sparkal/formats/textures.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::sparkal {

/** One picture of a tile set: a building or a piece of ground, at one size. */
struct Tile {
    /** Its number: 1 to 499 at the smallest size, 500 and 1000 more at the next two. */
    uint16_t id = 0;
    /** Four bytes of its entry that nothing has been found to read. */
    uint32_t unknown = 0;
    /** Its size as the table gives it; the height isn't always its rows'. */
    ///@{
    int width = 0;
    int height = 0;
    ///@}
    /** Its pixels, `width` wide and a row for each of its rows; 0 is see-through. */
    Texture picture;
};

/**
 * SCURK's tile set, TILES.DB: the buildings and ground its city editor
 * draws, in three sizes, each picture's rows packed in runs, without a
 * palette of its own; WinSCURK.EXE's bitmaps hold the one they're drawn
 * with (docs/engines/sparkal/games/streets/formats/tiles.md).
 */
class TileSet {
public:
    /** Reads a tile set. */
    Error open(const std::filesystem::path &path);
    /** Reads a tile set from its bytes; every tile must unpack within its size. */
    Error read(const std::vector<uint8_t> &bytes);

    /** Its tiles, in the file's order. */
    const std::vector<Tile> &tiles() const { return _tiles; }

private:
    std::vector<Tile> _tiles;
};

/**
 * The palette tiles are drawn with: that of WinSCURK.EXE's bitmap 125,
 * its 640 by 480 picture.
 * @param exe the bytes of WinSCURK.EXE
 */
Error readScurkPalette(const std::vector<uint8_t> &exe, std::array<Color, 256> &palette);

} // namespace reluva::sparkal
