// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** The sides of a tile that stop things: TileInfo::solid's bits. */
namespace side {
constexpr uint8_t kTop = 1;    // stands things on it; alone, it's a ledge jumped through from below
constexpr uint8_t kBottom = 2; // a ceiling
constexpr uint8_t kLeft = 4;   // a wall to things moving right into it
constexpr uint8_t kRight = 8;  // a wall to things moving left into it
constexpr uint8_t kAll = 15;
} // namespace side

/**
 * A floor's slope across its tile. Up rises to the right, Down falls; the
 * gentle slopes take two tiles, a low half and a high half.
 */
enum class Slope : uint8_t { kNone, kUp, kDown, kUpLow, kUpHigh, kDownHigh, kDownLow };
/** How many Slopes there are. */
constexpr int kSlopes = 7;

/** What else a tile does. */
enum class TileKind : uint8_t {
    kNone,
    kPole,         // climbed up and down
    kHazard,       // fatal to touch
    kIce,          // slippery to walk on
    kConveyorLeft, // carries what stands on it to the left
    kConveyorRight,
    kSpring,    // throws the player up, stood on
    kWater,     // swum in
    kBreakable, // broken by a shot or a pogo stick's landing
};
/** How many TileKinds there are. */
constexpr int kTileKinds = 9;

/** What one tile of a tileset does in play. */
struct TileInfo {
    uint8_t solid = 0; // side:: bits
    Slope slope = Slope::kNone;
    TileKind kind = TileKind::kNone;
    bool front = false; // drawn in front of the player and the things in the level
    int animNext = -1;  // the tile it turns into, for an animation; -1: none
    int animTicks = 0;  // after this many of the game's ticks (60 a second), 1-6000; 0 with no animation

    /** Equal when every field is. */
    bool operator==(const TileInfo &) const = default;
};

/**
 * Where a sloped floor is across its tile.
 * @param x Pixels from the tile's left, 0-15.
 * @return Pixels from the tile's top, 0-15: 0 for a flat one.
 */
int slopeHeight(Slope slope, int x);

/** A Slope's and a TileKind's names in tiles.ini, and back. */
///@{
const char *slopeName(Slope slope);
const char *tileKindName(TileKind kind);
bool parseSlope(std::string_view name, Slope &out);
bool parseTileKind(std::string_view name, TileKind &out);
///@}

/**
 * A game's tiles: their picture, 16 tiles a row of 16x16 pixels each, and
 * what each does. Tile 0 is empty, whatever the picture has there.
 */
struct TileSet {
    image::Image image;
    std::vector<TileInfo> info; // one for each tile of the picture

    /** How many tiles there are. */
    int count() const { return int(info.size()); }
    /** A tile's info; an empty one's for a tile it hasn't. */
    const TileInfo &at(int tile) const {
        static const TileInfo kNothing;
        return tile > 0 && tile < count() ? info[size_t(tile)] : kNothing;
    }
};

/** How many tiles a picture of the given width and height holds. */
int tilesInImage(int width, int height);

/**
 * Reads tiles.ini: a [tiles] section with a line for each tile that does
 * anything, `<tile>=<words>` (docs/engines/platformer/formats/tiles-ini.md).
 * `info` keeps its size: a line for a tile past its end, or an animation
 * into one, is passed over, so that a picture made smaller keeps the
 * settings of the tiles it still has. It's changed only when the whole
 * file is good, so that an error leaves it as it was.
 */
Error parseTileInfo(std::string_view text, std::vector<TileInfo> &info);

/** tiles.ini as parseTileInfo reads it back. */
std::string writeTileInfo(const std::vector<TileInfo> &info);

/** Where one sprite's frame is in its picture, and its handle. */
struct SpriteFrame {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int handleX = 0; // the point put on the thing's feet: its middle, at the bottom, mostly
    int handleY = 0;
};

/** Sprite frames by name, found by any string without making one. */
using SpriteFrames = std::map<std::string, SpriteFrame, std::less<>>;

/**
 * A game's sprites: one picture, and where each named frame is in it
 * (docs/engines/platformer/formats/sprites-ini.md).
 */
struct SpriteSheet {
    image::Image image;
    SpriteFrames frames;

    /** The frame of that name; null when there's none. */
    const SpriteFrame *find(std::string_view name) const {
        const auto it = frames.find(name);
        return it == frames.end() ? nullptr : &it->second;
    }
};

/**
 * Reads sprites.ini: a [frames] section of `<name>=<x> <y> <w> <h>
 * <handle x> <handle y>` lines, each inside a picture of the size given.
 */
Error parseSpriteFrames(std::string_view text, int width, int height, SpriteFrames &out);

/** sprites.ini as parseSpriteFrames reads it back. */
std::string writeSpriteFrames(const SpriteFrames &frames);

} // namespace reluva::platformer
