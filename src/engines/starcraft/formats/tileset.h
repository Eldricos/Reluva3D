// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/starcraft/formats/pictures.h"

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace reluva::starcraft {

/** Reads one of the game's files by its name. */
using ReadFile = std::function<Error(const std::string &name, std::vector<uint8_t> &out)>;

/**
 * One of the kinds of terrain (docs/engines/starcraft/formats/terrain.md):
 * the tiles a map is made of, 32 by 32 pixels each, in groups of 16.
 */
class Tileset {
public:
    static constexpr int kTilePixels = 32;
    /** One of the flags square() gives: units on the ground can be there. */
    static constexpr uint16_t kWalkable = 1;

    /** The name, in the files' names, of the terrain a map's number stands for; "" for one the game doesn't have. */
    static std::string nameOf(unsigned number);

    /** Reads its five files, `tileset\<name>.*`. */
    Error open(const std::string &name, const ReadFile &readFile);

    const Palette &palette() const { return _palette; }
    size_t groups() const { return _groups.size() / kGroupBytes; }
    /** Draws a map's tile (its group times 16, and its place there) with its top-left corner at (x, y). */
    void draw(uint16_t tile, IndexedImage &out, int x, int y) const;
    /** The flags of one of a tile's 16 squares of 8 by 8 pixels, counted from the top left; 0 for a tile there isn't. */
    uint16_t square(uint16_t tile, int number) const;

private:
    static constexpr size_t kGroupBytes = 52;

    /** The place of a tile's record in the two files with one for each picture, or -1. */
    long record(uint16_t tile) const;

    std::vector<uint8_t> _groups;
    std::vector<uint8_t> _squares;
    std::vector<uint8_t> _flags;
    std::vector<uint8_t> _pixels;
    Palette _palette = {};
};

} // namespace reluva::starcraft
