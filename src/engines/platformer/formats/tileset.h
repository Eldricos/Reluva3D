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

/** A tile's neighbours, a bit each, for a TileRule: the sides, then the corners. */
namespace neighbour {
constexpr uint8_t kUp = 1;
constexpr uint8_t kRight = 2;
constexpr uint8_t kDown = 4;
constexpr uint8_t kLeft = 8;
constexpr uint8_t kUpRight = 16;
constexpr uint8_t kDownRight = 32;
constexpr uint8_t kDownLeft = 64;
constexpr uint8_t kUpLeft = 128;
constexpr uint8_t kSides = 15;
} // namespace neighbour

/**
 * One of a tile group's rules: which neighbours must be the group's, which
 * mustn't, and the tiles it gives a place whose neighbours are so.
 */
struct TileRule {
    uint8_t same = 0;  // neighbour:: bits
    uint8_t other = 0; // neighbour:: bits, none of them in `same`
    // Picked among by the place, the same each time: one listed twice comes twice as often.
    std::vector<uint16_t> tiles;

    /** Whether a place with these neighbours of the group (neighbour:: bits) is one it's for. */
    bool matches(uint8_t neighbours) const { return (neighbours & same) == same && (neighbours & other) == 0; }
    /** Equal when every field is. */
    bool operator==(const TileRule &) const = default;
};

/**
 * Tiles that go together, such as a ground's top, edges and inside: what a
 * place is given of them by its neighbours, first rule that matches first
 * (docs/engines/platformer/formats/tiles-ini.md#groups).
 */
struct TileGroup {
    std::string name;
    std::vector<TileRule> rules;
    std::vector<uint16_t> joins; // tiles that aren't its own but count as the group's, as neighbours
    bool openEdge = false;       // past the level's edges is not the group's; else it is, as ground goes on

    /** Whether the tile is one of its rules'. */
    bool isPiece(uint16_t tile) const;
    /** Whether the tile counts as the group's for its neighbours: a piece, or one it joins. */
    bool has(uint16_t tile) const;
    /** The tile for (x, y), its neighbours of the group (neighbour:: bits) as they are; 0 when no rule is for it. */
    uint16_t pick(uint8_t neighbours, int x, int y) const;
    /** Equal when every field is. */
    bool operator==(const TileGroup &) const = default;
};

/** The most groups a tileset has, characters a group's name, rules a group, and tiles a rule. */
///@{
constexpr int kMaxGroups = 64;
constexpr int kMaxGroupName = 32;
constexpr int kMaxRules = 256;
constexpr int kMaxRuleTiles = 64;
///@}

/** A number for a place in a level, the same each time: what picks among a rule's tiles. */
uint32_t placeHash(int x, int y, int seed);

/**
 * A rule's neighbours as tiles.ini has them: the four sides, from the top
 * round to the left, then, where any is set, the four corners, from the
 * top right round; `1` the group's, `0` not, `*` either.
 */
///@{
std::string writePattern(const TileRule &rule);
bool parsePattern(std::string_view text, TileRule &out);
///@}

/**
 * A game's tiles: their picture, 16 tiles a row of 16x16 pixels each, what
 * each does, and the groups the editor paints with. Tile 0 is empty,
 * whatever the picture has there.
 */
struct TileSet {
    image::Image image;
    std::vector<TileInfo> info; // one for each tile of the picture
    std::vector<TileGroup> groups;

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
 * anything, `<tile>=<words>`, and a [group <name>] section for each group
 * (docs/engines/platformer/formats/tiles-ini.md).
 * `info` keeps its size: a line for a tile past its end, or an animation
 * into one, is passed over, as is such a tile in a group, so that a
 * picture made smaller keeps the settings of the tiles it still has.
 * They're changed only when the whole file is good, so that an error
 * leaves them as they were.
 * @param groups Where its groups go, all it has; null to pass them over.
 */
Error parseTileInfo(std::string_view text, std::vector<TileInfo> &info, std::vector<TileGroup> *groups = nullptr);

/** tiles.ini as parseTileInfo reads it back. */
std::string writeTileInfo(const std::vector<TileInfo> &info, const std::vector<TileGroup> &groups = {});

/** Where one sprite's frame is in its picture, and its handle. */
struct SpriteFrame {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int handleX = 0; // the point put on the thing's feet: its middle, at the bottom, mostly
    int handleY = 0;

    /** Equal when every field is. */
    bool operator==(const SpriteFrame &) const = default;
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
