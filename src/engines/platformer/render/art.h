// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/formats/tileset.h"

#include <cstdint>

namespace reluva::platformer {

/**
 * The tiles of the engine's own tileset, by number: what a game without a
 * tiles.png of its own draws with, and the sample game's levels are made
 * of (docs/engines/platformer/systems/art.md).
 */
namespace tile {
enum : uint16_t {
    kEmpty = 0,
    // Ground, solid all round.
    kGrass = 1,
    kDirt = 2,
    kDirtStones = 3,
    kGrassLeft = 4,
    kGrassRight = 5,
    kStone = 6,
    kBrick = 7,
    kMetal = 8,
    kCrate = 9,
    // Ledges, stood on and jumped through from below.
    kPlank = 10,
    kGirder = 11,
    kCloud = 12,
    kPole = 13,
    kPoleTop = 14,
    kPoleBase = 15,
    kSlopeUp = 16,
    kSlopeDown = 17,
    kSlopeUpLow = 18,
    kSlopeUpHigh = 19,
    kSlopeDownHigh = 20,
    kSlopeDownLow = 21,
    kSpikes = 22,
    kLava = 23,
    kLava2 = 24,
    kLavaDeep = 25,
    kIce = 26,
    kDoorRed = 27,
    kDoorBlue = 28,
    kDoorGreen = 29,
    kDoorYellow = 30,
    kDoorPlain = 31,
    // Behind: decoration, but for the bush and the tall grass, drawn in front.
    kCave = 32,
    kCave2 = 33,
    kWallBrick = 34,
    kWindow = 35,
    kStars = 36,
    kStars2 = 37,
    kTrunk = 38,
    kLeaves = 39,
    kBush = 40,
    kFlowers = 41,
    kFence = 42,
    kTallGrass = 43,
    kPanel = 44,
    kPipeAcross = 45,
    kPipeDown = 46,
    kLamp = 47,
    kLamp2 = 48,
    kBridge = 49,
    kChain = 50,
    kMushroom = 51,
    kCrystal = 52,
    kTorch = 53,
    kTorch2 = 54,
    kHill = 55,
    kHillTop = 56,
    kCaveFloor = 57,
    kCaveRock = 58,
    kCaveSlopeUp = 59,
    kCaveSlopeDown = 60,
    // The ends of grass and of the caves' floor, for the tile groups.
    kGrassBoth = 61,
    kCaveFloorLeft = 62,
    kCaveFloorRight = 63,
    // The world map's.
    kMapGrass = 64,
    kMapPath = 65,
    kMapWater = 66,
    kMapWater2 = 67,
    kMapTree = 68,
    kMapRock = 69,
    kMapSand = 70,
    kMapBridge = 71,
    kMapFlowers = 72,
    kMapHill = 73,
    kMapFence = 74,
    kMapGate = 75,
    // The moon base's.
    kBaseFloor = 80,
    kBaseBlock = 81,
    kBaseWall = 82,
    kBaseStripe = 83,
    kBaseLedge = 84,
    kBaseGrate = 85,
    kBaseScreen = 86,
    kBaseScreen2 = 87,
    kBaseWindow = 88,
    kMoonRock = 89,
    kMoonSurface = 90,
    kBaseSlopeUp = 91,
    kBaseSlopeDown = 92,
    kBaseFloorLeft = 93,
    kBaseFloorRight = 94,
    // That do more: conveyors, a spring, water (drawn in front, half see-through), breakable blocks, and walls
    // drawn in front of the player, for a secret area's way in.
    kConveyorLeft = 96,
    kConveyorLeft2 = 97,
    kConveyorRight = 98,
    kConveyorRight2 = 99,
    kSpring = 100,
    kWater = 101,
    kWater2 = 102,
    kWaterDeep = 103,
    kCrackedBrick = 104,
    kCrackedRock = 105,
    kSecretDirt = 106,
    kSecretStone = 107,
    // Climbed: a ladder, stood on at its top, and a vine hanging, with its end; and a wall too smooth to cling to.
    kLadder = 108,
    kVine = 109,
    kVineEnd = 110,
    kSlickWall = 111,
    kCount = 112
};
} // namespace tile

/** The engine's own tileset, its picture and what each tile does. */
const TileSet &builtinTiles();

/** The engine's own sprites: every frame the game draws (systems/art.md lists them). */
const SpriteSheet &builtinSprites();

/**
 * The engine's own pictures for a level's backdrop layers, drawn as its
 * tiles are (systems/art.md#backdrops): far mountains and nearer hills,
 * to repeat across along a level's foot; clouds, to repeat every way; a
 * planet in a black sky, alone. Clear where the sky shows through.
 */
enum class BackdropArt { kMountains, kHills, kClouds, kPlanet };

/** One of them. */
image::Image backdropArt(BackdropArt which);

/** The file the sample game keeps it as, in its folder: "mountains.png" and so on. */
const char *backdropArtFile(BackdropArt which);

/** A key colour's symbol's size, in pixels, across and down. */
constexpr int kKeySymbolSize = 7;

/**
 * Whether pixel (x, y) of a key colour's symbol is in it: red's is a disc,
 * blue's a square, green's a triangle and yellow's a diamond, the shapes of
 * their gems, so that gems, holders and doors are told apart without their
 * colour (systems/art.md).
 * @param colour 0-3, in kKeyColorNames' order.
 */
bool inKeySymbol(int colour, int x, int y);

/** The colours of the engine's own art: the 16 of the EGA, and a skin tone. */
Color artColor(char code);

} // namespace reluva::platformer
