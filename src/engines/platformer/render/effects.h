// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/tileset.h"

#include <cstdint>
#include <vector>

namespace reluva::platformer {

/** How much of a level's weather and darkness the player has Options show. */
enum class Effects {
    kOff,     // none: no weather, and a dark level as lit as any
    kReduced, // the weather a quarter as thick, and the dark half as deep
    kOn,
};

/**
 * The weather repeats every so many pixels each way across a level, so
 * that it's the same wherever the view is and only so much is worked out.
 */
constexpr int kWeatherField = 512;

/** A piece of weather in the view: its pixel, and how it's drawn. */
struct WeatherBit {
    int x = 0; // from the view's top left, in the level's pixels
    int y = 0;
    int look = 0; // which of its kind's colours and shapes, 0-3

    /** Equal when every field is. */
    bool operator==(const WeatherBit &) const = default;
};

/**
 * How many pieces of a level's weather there are in each kWeatherField
 * square: its kind's own number, by its density, by Options' Effects.
 */
int weatherCount(const LevelEffects &effects, Effects shown);

/**
 * A level's weather in a view at a tick: every piece whose place falls in
 * it, each piece's place worked out afresh from the level's seed
 * (levelSeed) and the tick with whole numbers alone, carried across the
 * level and round each kWeatherField square, so it's the same each time.
 * @param viewX The view's top left in the level, in pixels.
 */
std::vector<WeatherBit> weatherIn(const LevelEffects &effects, uint32_t seed, uint64_t ticks, int viewX, int viewY,
                                  int viewW, int viewH, Effects shown);

/**
 * Draws weather into `s` with the view's top left at (x, y): each piece
 * `scale` pixels to a level's pixel, or with a scale of 1, `shrink`
 * times smaller, as drawTile does.
 */
void drawWeather(Surface &s, Weather weather, const std::vector<WeatherBit> &bits, int x = 0, int y = 0, int scale = 1,
                 int shrink = 1);

/** A light in a dark level: its middle and how far it reaches, in pixels of what's drawn. */
struct Light {
    int x = 0;
    int y = 0;
    int radius = 0;

    /** Equal when every field is. */
    bool operator==(const Light &) const = default;
};

/** The most lights a dark level's view is drawn with: the players' first, those past it left out. */
constexpr int kMaxLights = 96;

/**
 * The lights of a level's objects as it begins, in the level's pixels:
 * its `light` objects but those off at first, then its moving platforms'
 * lamps, each in the order of the objects.
 */
std::vector<Light> objectLights(const Level &level);

/**
 * The lights of a level in a view, in the level's pixels: its objects'
 * and its tiles that light (TileInfo::light), those whose light reaches
 * into the view, in the order of the objects and then the tiles row by row.
 * @param objects The objects' lights as they are now, in place of
 *     objectLights' as the level begins; null for those.
 */
std::vector<Light> levelLights(const Level &level, const TileSet &tiles, int viewX, int viewY, int viewW, int viewH,
                               const std::vector<Light> *objects = nullptr);

/**
 * How bright a dark level's pixel is, in 256ths, `dx` and `dy` pixels
 * from a light reaching `radius`: whole in its inner half, then in three
 * rings each darker, then as dark as the level is beyond its reach.
 * @param dark How deep the dark is, in percent (LevelEffects::dark): 100 black.
 */
int lightAt(int dx, int dy, int radius, int dark);

/**
 * Dims what's in a box of `s` as a dark level is dimmed, `dark` percent
 * where no light reaches, by the brightest of the lights at each pixel
 * (lightAt): each colour's red, green and blue times its brightness, in
 * whole numbers.
 * @param lights In pixels of `s`.
 */
void drawDarkness(Surface &s, int dark, const std::vector<Light> &lights, int x, int y, int w, int h);

/** How deep a level's dark is drawn, in percent, as Options' Effects has it: half with Reduced, none Off. */
int shownDark(const LevelEffects &effects, Effects shown);

} // namespace reluva::platformer
