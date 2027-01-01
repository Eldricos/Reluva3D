// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/game/medals.h"
#include "engines/tilepuzzle/game/tiles.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <filesystem>

namespace reluva::tilepuzzle {

/** A tile's width and height in pixels. */
constexpr int kTileSize = 16;

/** The EGA's 16 colours, by their numbers: all that the game draws with. */
namespace ega {
constexpr uint8_t kBlack = 0;
constexpr uint8_t kBlue = 1;
constexpr uint8_t kGreen = 2;
constexpr uint8_t kCyan = 3;
constexpr uint8_t kRed = 4;
constexpr uint8_t kMagenta = 5;
constexpr uint8_t kBrown = 6;
constexpr uint8_t kGrey = 7;
constexpr uint8_t kDarkGrey = 8;
constexpr uint8_t kLightBlue = 9;
constexpr uint8_t kLightGreen = 10;
constexpr uint8_t kLightCyan = 11;
constexpr uint8_t kLightRed = 12;
constexpr uint8_t kPink = 13;
constexpr uint8_t kYellow = 14;
constexpr uint8_t kWhite = 15;
} // namespace ega

/** The 16 colours, for System::setPalette. */
const std::array<Color, 16> &palette();
/** A link colour (tiles.h), as dark and as bright as the palette has it. */
///@{
uint8_t linkDark(int linkColor);
uint8_t linkBright(int linkColor);
///@}
/** The palette's nearest colour. */
uint8_t nearestColor(uint8_t r, uint8_t g, uint8_t b);

/** The pictures the game is drawn with, in the order a sheet has them, 16 to a row. */
enum class Tile : uint8_t {
    kFloor,
    kFlagstones,
    kWall,
    kBrick,
    kIdol,
    kTorch1,
    kTorch2,
    kWater1,
    kWater2,
    kSteppingStone,
    kSand,
    kIce,
    kRollerUp,
    kRollerRight,
    kRollerDown,
    kRollerLeft,
    kDoorRed,
    kDoorBlue,
    kDoorGreen,
    kDoorYellow,
    kGateShut,
    kGateOpen,
    kSwitch,
    kPlate,
    kPlateDown,
    kSign,
    kExitShut,
    kExitOpen,
    kGem1,
    kGem2,
    kKeyRed,
    kKeyBlue,
    kKeyGreen,
    kKeyYellow,
    kBoulder,
    kVenom,
    kPlayerDown1,
    kPlayerDown2,
    kPlayerUp1,
    kPlayerUp2,
    kPlayerRight1,
    kPlayerRight2,
    kPlayerLeft1,
    kPlayerLeft2,
    kPlayerDead,
    kSpider1,
    kSpider2,
    kScorpionUp,
    kScorpionRight,
    kScorpionDown,
    kScorpionLeft,
    kBeetleUp,
    kBeetleRight,
    kBeetleDown,
    kBeetleLeft,
    kSnakeRight,
    kSnakeLeft,
    kMummy1,
    kMummy2,
    kCrackedWall,
    kCrumbling,
    kPit,
    kOneWayUp,
    kOneWayRight,
    kOneWayDown,
    kOneWayLeft,
    kTeleporter1,
    kTeleporter2,
    kBurrowShut,
    kBurrowOpen,
    kSpikedBoots,
    kFlippers,
    kHeavyBoots,
    kKeg,
    kKegLit1,
    kKegLit2,
    kBlast1,
    kBlast2,
    kGolemUp,
    kGolemRight,
    kGolemDown,
    kGolemLeft,
    kGolemRestUp,
    kGolemRestRight,
    kGolemRestDown,
    kGolemRestLeft,
    kLevelDoor,
    kLevelDoorShut,
    kLevelDoorBeaten,
    kFire1,
    kFire2,
    kJetsOff,
    kJetsOn1,
    kJetsOn2,
    kFireproofBoots,
    kMine1,
    kMine2,
    kTrapSet,
    kTrapOpen,
    kDirt,
    kSecretDoor,
    kInvisibleWall,
    kFakeWall,
    kGemGateShut,
    kGemGateOpen,
    kBrazier,
    kBrazierLit1,
    kBrazierLit2,
    kTreasure1,
    kTreasure2,
    kLantern,
    kIceCornerUpLeft,
    kIceCornerUpRight,
    kIceCornerDownRight,
    kIceCornerDownLeft,
    kSnakeUp,
    kSnakeDown,
    kStatueUp,
    kStatueRight,
    kStatueDown,
    kStatueLeft,
    kDartUp,
    kDartRight,
    kDartDown,
    kDartLeft,
    kGoal,
    kThief,
    kBoulderPlaced,
    kLever,
    kLeverPulled,
    kCrystal,
    kCrystalLit,
    kPipeUp,
    kPipeRight,
    kPipeDown,
    kPipeLeft,
    kPipeBroken,
    kFlowUp,
    kFlowRight,
    kFlowDown,
    kFlowLeft,
    kLampUp,
    kLampRight,
    kLampDown,
    kLampLeft,
    kBeamUp,
    kBeamRight,
    kBeamDown,
    kBeamLeft,
    kMirrorRising,
    kMirrorFalling,
    kMakerUp,
    kMakerRight,
    kMakerDown,
    kMakerLeft,
    kThinUpright,
    kThinLevel,
    kSpearHoleUp,
    kSpearHoleRight,
    kSpearHoleDown,
    kSpearHoleLeft,
    kSpearTipUp,
    kSpearTipRight,
    kSpearTipDown,
    kSpearTipLeft,
    kSpearUpright,
    kSpearLevel,
    kCount
};

/** A tile's palette indices, row by row; kClear where what's under it shows. */
using TilePixels = std::array<uint8_t, size_t(kTileSize) * size_t(kTileSize)>;
/** The index of a pixel left out. */
constexpr uint8_t kClear = 255;
/** A picture turned a quarter clockwise; and mirrored, left to right. */
///@{
TilePixels rotated(const TilePixels &p);
TilePixels mirrored(const TilePixels &p);
///@}

/** Reads a sheet (Art), as it's drawn; an error if it isn't as wide as one, in whole rows. */
Error readSheet(const std::filesystem::path &file, image::Image &out);
/** Puts a tile's picture in its place on a sheet, which gets the rows it takes if it's shorter. */
void putOnSheet(image::Image &sheet, Tile tile, const TilePixels &picture);

/**
 * Every tile's picture: the engine's own, or a game's (`tiles.png` in its
 * folder), a sheet laid out as docs/engines/tilepuzzle/formats/tiles.md says.
 */
class Art {
public:
    /** The engine's own pictures. */
    Art();
    /**
     * Takes the pictures a sheet has, its colours made the palette's
     * nearest; what's missing or left empty stays as it is. An error if it
     * isn't as wide as a sheet, in whole rows.
     */
    Error loadSheet(const std::filesystem::path &file);
    /** The pictures as a sheet, to be drawn over. */
    image::Image sheet() const;
    /** One tile's picture. */
    ///@{
    const TilePixels &pixels(Tile tile) const { return _tiles[size_t(tile)]; }
    void setPixels(Tile tile, const TilePixels &picture) { _tiles[size_t(tile)] = picture; }
    ///@}
    /** Whether every tile looks the same in both. */
    bool looksAs(const Art &other) const { return _tiles == other._tiles; }

    /** Draws a tile with its top left at (x, y), clipped to the surface. */
    void draw(Surface &out, Tile tile, int x, int y) const;
    /** Draws the top `rows` rows of a tile, lowered to where the tile's bottom would be: something half under water. */
    void drawSunk(Surface &out, Tile tile, int rows, int x, int y) const;
    /** Draws every second pixel of a tile, in pale colours. */
    void drawGhost(Surface &out, Tile tile, int x, int y) const;
    /** Draws a tile of a link colour (tiles.h): its magenta in that colour, its pink in the bright one. */
    void drawLinked(Surface &out, Tile tile, int linkColor, int x, int y) const;
    /** Draws a door's or a key's tile, of a colour (doorColor, keyColor). */
    void drawKeyed(Surface &out, Tile tile, int color, int x, int y) const;
    /** Whether what differs by its colour alone has a symbol for it as well, for eyes that can't tell them apart. */
    ///@{
    void setSymbols(bool symbols) { _symbols = symbols; }
    bool hasSymbols() const { return _symbols; }
    ///@}
    /** Draws a roller's tile, or running water's, moved on by `shift` pixels the way it goes; `up` is the one for up. */
    void drawRolling(Surface &out, Tile up, Direction way, int shift, int x, int y) const;

    /** Draws what a level has in a cell, in its link colour if it's linked. */
    ///@{
    void drawGround(Surface &out, Ground ground, int linkColor, int x, int y) const;
    void drawThing(Surface &out, Thing thing, int x, int y) const;
    ///@}
    /** Draws the thin walls (Level::thinWalls) of the cell with its top left at (x, y), each half over its neighbour. */
    void drawThinWalls(Surface &out, uint8_t sides, int x, int y) const;

    /** The picture of a thing as a level has it (the player facing down); the thing isn't kNone. */
    static Tile thingTile(Thing thing);
    /** The picture of ground as a level has it: an exit shut, a plate up. */
    static Tile groundTile(Ground ground);

private:
    // A link colour's in a tile's top right corner, if they're shown; doors and keys have the first four.
    void drawSymbol(Surface &out, int color, int x, int y) const;

    std::array<TilePixels, size_t(Tile::kCount)> _tiles;
    bool _symbols = false;
};

/** A symbol for a link colour: its width and height in pixels. */
constexpr int kColorSymbolSize = 7;
/** Draws a link colour's symbol with its top left at (x, y). */
void drawColorSymbol(Surface &out, int linkColor, int x, int y);

/** Draws a number of up to three digits, small, on black, with its middle at (x, y). */
void drawSmallNumber(Surface &out, int number, int x, int y, uint8_t color);

/** A medal's width and height in pixels; it's no tile, and the same in every game. */
constexpr int kMedalSize = 9;
/** Draws a medal with its top left at (x, y); nothing for kNone. */
void drawMedal(Surface &out, Medal medal, int x, int y);

} // namespace reluva::tilepuzzle
