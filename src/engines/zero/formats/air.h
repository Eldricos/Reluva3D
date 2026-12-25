// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/config.h"
#include "engines/zero/formats/effects.h"
#include "engines/zero/formats/worlds.h"

#include <array>
#include <optional>
#include <string>

namespace reluva::zero {

/** Rain or snow: drops in cubes all round the eye. */
struct RainLook {
    bool streaks = false;     ///< Lines, for rain; else squares that turn.
    std::string texture;      ///< Of the squares.
    float range = 10;         ///< How far off there are any, in metres.
    float size = 0.02f;       ///< Of a square, half across.
    float speed = 10;         ///< Down, in metres a second.
    float speedRange = 1;     ///< And as much as this any way.
    int count = 30;           ///< How many in a cube.
    float alphaMin = 0.5f;    ///< Each has its own.
    float alphaMax = 0.5f;    ///< The most.
    float streak = 1.0f / 30; ///< How long a streak is, in seconds of its way.
    float turning = 0;        ///< How often a square turns a second.
    float turningRange = 2;   ///< As much either way, half and half.
    gfx::Vec3 color{1, 1, 1}; ///< RGB.
    std::string splash;       ///< The effect where it lands; empty for none.
    float splashes = 10;      ///< How many of those a second.
    float splashSpread = 20;  ///< As far as this from the eye.
};

/** Low clouds that drift about, seen only some way off. */
struct FogClouds {
    std::string texture;
    float near = 40; ///< Nearer than this there are none, and
    float far = 90;  ///< none further than this.
    std::array<float, 4> color{1, 1, 1, 1};
    std::array<float, 2> speed{}; ///< Along x and z, in metres a second.
    float turning = 0.1f;         ///< In half turns a second.
    float height = 16;            ///< Of their middles, above the ground.
    float size = 40;              ///< Metres across.
    int count = 30;               ///< In each square of 256 metres.
};

/** How the rays of light look that a map's `godray` things have. */
struct GodrayLook {
    std::string texture = "fx_godray"; // (0x576c1f)
    int most = 8;                      ///< As many at once.
    float far = 80;                    ///< Seen from this far at most,
    float fade = 70;                   ///< fading from here.
    float longest = 40;                ///< In metres.
    float angle = 0;                   ///< Turned so much from the sun's way, in radians.
    int beamsMin = 3;                  ///< How many beams the thinnest has, and
    int beamsMax = 6;                  ///< the widest.
    float widest = 2;                  ///< The radius that has the most beams.
    float textureLong = 1.5f;          ///< How often the texture goes along a metre.
};

/** A thunderstorm. Times are in seconds, from the least to the most. */
struct StormLook {
    gfx::Vec3 color{1, 1, 1};
    float sunLeft = 0.1f;  ///< How much is left of the sun's light in a flash.
    float skyLight = 0.4f; ///< How light the sky is between flashes.
    float brightnessMin = 0.9f;
    float fadeTime = 0.2f;
    std::array<float, 2> pause{3, 8};           ///< From one lightning to the next.
    std::array<float, 2> flicker{0.08f, 0.16f}; ///< From one flash of it to the next.
    std::array<float, 2> flashes{2, 5};
    std::array<float, 2> angle{0.523599f, 1.0472f}; ///< How high it is, in radians.
    std::string crack;                              ///< The sound of its first flash, and
    std::string next;                               ///< of each after.
};

/** What blows rain and snow aside. */
struct WindLook {
    std::array<float, 2> speed{}; ///< Along x and z, in metres a second.
    float range = 0;              ///< As much as this any way.
    float rate = 0;               ///< How often it changes a second.
};

/**
 * What's in a map's air, from its "fx__" chunk
 * (docs/engines/zero/games/swbf/systems/air.md). What isn't there or isn't
 * enabled is empty.
 */
struct AirLook {
    std::optional<RainLook> rain;
    std::optional<FogClouds> clouds;
    std::optional<GodrayLook> godrays;
    std::optional<StormLook> storm;
    std::optional<EffectBolt> skyBolt; ///< The lightning a storm shows.
    WindLook wind;
};

/** Reads it from a map's effects. */
AirLook readAir(const ConfigItem &effects);

/** A `dusteffect` placed in a map: a cloud of dust or mist that stays about a place. */
struct DustLook {
    std::string texture = "whitesmoke";
    int count = 32;
    gfx::Vec3 placeMin{-20, -1, -20};
    gfx::Vec3 placeMax{20, 1, 20};
    gfx::Vec3 speedMin{-1, -3, -3};
    gfx::Vec3 speedMax{1, 3, 3};
    std::array<float, 2> size{10, 15}; ///< Metres across.
    std::array<float, 2> life{2, 3};   ///< Seconds.
    float alpha = 0.5f;
    float heightScale = 0.2f; ///< How high it is for what it would be.
    float near = 0;           ///< It fades in from here, and
    float far = 200;          ///< is seen from this far at most.
    float edge = 0;           ///< It's thinner this far from its middle, and
    float edgeEnd = 0;        ///< gone here; 0 for never.
};

/** Reads it from what's placed and its class. */
DustLook readDust(const WorldObject &object, const ObjectClass &type);

/** A `godray` placed in a map: a bundle of rays that come and go. */
struct GodrayPlace {
    float radius = 2;
    std::array<float, 2> life{2, 5};
    std::array<float, 2> alpha{0.5f, 1};
    gfx::Vec3 color{1, 1, 1};
    int count = 1;    ///< How many rays,
    float spread = 0; ///< as far as this from the place any way.
};

GodrayPlace readGodray(const WorldObject &object, const ObjectClass &type);

/** A `rumbleeffect` placed in a map: a place that shakes now and then. */
struct RumbleLook {
    std::array<float, 2> pause{5, 10};
    std::array<float, 2> shake{0, 1};
    std::array<float, 2> length{0, 1};
    std::string sound;
};

RumbleLook readRumble(const WorldObject &object, const ObjectClass &type);

} // namespace reluva::zero
