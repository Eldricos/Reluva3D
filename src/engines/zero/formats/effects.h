// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/catalog.h"
#include "engines/zero/formats/config.h"

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::zero {

/** Two numbers something is between, at random. */
struct EffectRange {
    float low = 0;
    float high = 0;

    /** One of them, by a chance from 0 to 1. */
    float at(float chance) const { return low + (high - low) * chance; }
};

/** What a part of a particle's life does to its speed, size or colour. */
enum class StageKind : uint8_t {
    kStay,
    kAdd,   ///< Adds this much, evenly over the stage.
    kReach, ///< Becomes this by the stage's end.
    kScale, ///< Becomes this many times what it was.
};

/** A part of a particle's life. */
struct EffectStage {
    float length = 1; ///< Seconds.
    StageKind kind = StageKind::kStay;
    std::array<float, 4> value{};
};

/** How a particle is drawn. */
enum class ParticleShape : uint8_t {
    kSprite,   ///< A square facing the eye.
    kStreak,   ///< A ribbon through all of its emitter's particles.
    kEmitter,  ///< Not itself, but as an emitter going along.
    kAnimated, ///< A square showing a sixteenth of its picture after another.
    kModel,
    kFlat, ///< A square lying level.
    kSpark ///< A line, as long as it's fast.
};

enum class ParticleBlend : uint8_t { kNormal, kAdditive, kBlur };

/** Something that gives off particles, all alike. */
struct EffectEmitter {
    EffectRange most{1, 1}; ///< Particles in all; below 0 without an end.
    EffectRange startDelay;
    EffectRange burstDelay{0.1f, 0.1f};
    EffectRange burstCount{1, 1};
    EffectRange scale{1, 1};                ///< Of its particles' sizes.
    std::array<float, 4> color{1, 1, 1, 1}; ///< Times its particles'.
    float farthest = 0;                     ///< It gives none off further from the eye.
    bool follows = false;                   ///< Bursts come from where it is, not all along its way.

    std::array<EffectRange, 3> spread; ///< A particle's direction, across, up and ahead.
    bool even = false;                 ///< Directions are made as long as 1.
    std::array<EffectRange, 3> offset;
    EffectRange placeScale;           ///< How far along its direction it starts,
    EffectRange speed;                ///< and how fast it goes that way.
    EffectRange inherit;              ///< How much of the emitter's own speed it has.
    EffectRange size{0.3f, 0.3f};     ///< Metres across.
    std::array<EffectRange, 4> first; ///< Its colour, 0 to 1.
    bool hues = false;                ///< Colours are hue, saturation and value.
    EffectRange turn;                 ///< Degrees,
    EffectRange turning;              ///< and degrees a second.
    float fadeIn = 0;

    float life = 1; ///< Of a particle, in seconds.
    std::vector<EffectStage> speeds;
    std::vector<EffectStage> sizes;
    std::vector<EffectStage> colors;

    ParticleShape shape = ParticleShape::kSprite;
    ParticleBlend blend = ParticleBlend::kNormal;
    std::string texture;
    std::string model;
    float sparkLength = 0; ///< Seconds of its way.
    float frameTime = 0.03f;
    std::vector<EffectEmitter> carried; ///< What a particle that's an emitter gives off.
};

/** An effect that isn't particles: the ball around a droideka, or the dome over a field. */
struct EffectShield {
    std::string texture;
    std::array<float, 4> color{1, 1, 1, 1};
    float radius = 1;
    float height = 1;     ///< Half of it.
    float turnOnTime = 0; ///< Seconds it takes to show, and to go.
    float turnOffTime = 0;
    float scrollRate = 0; ///< How often a second its texture goes over it.
};

/** Another: a stroke of lightning. */
struct EffectBolt {
    std::string texture;
    std::array<float, 4> color{1, 1, 1, 1};
    float width = 0.5f;
    float fadeTime = 0.5f;
};

/** An effect: all its emitters start together. */
struct Effect {
    std::vector<EffectEmitter> emitters;
    std::optional<EffectShield> shield;
    std::optional<EffectBolt> bolt;
    float length = 0; ///< Seconds until it's all gone; 0: only when it's stopped.
};

/**
 * Takes an effect from an "fx__" chunk's settings
 * (docs/engines/zero/games/swbf/formats/effects.md). One without emitters
 * is something else's, like water.
 */
Effect readEffect(const ConfigItem &settings);

/** A game's effects, each read once, as it's asked for. */
class EffectBook {
public:
    /** The catalog must outlive it. */
    explicit EffectBook(const Catalog &catalog) : _catalog(catalog) {}

    /** One by its name, as seen from a file (Catalog::find); null without it. */
    const Effect *find(const std::string &name, size_t file);

private:
    const Catalog &_catalog;
    std::map<const CatalogEntry *, std::unique_ptr<Effect>> _effects;
};

/** What some stages make of a speed or colour of `parts` parts, `age` seconds in. */
std::array<float, 4> staged(const std::vector<EffectStage> &stages, std::array<float, 4> value, float age, int parts);

/** How far something with a speed goes in `age` seconds as the stages change it. */
std::array<float, 3> stagedWay(const std::vector<EffectStage> &stages, std::array<float, 3> speed, float age);

/** RGB of a hue, saturation and value, all 0 to 1. */
std::array<float, 3> colorOfHue(float hue, float saturation, float value);

} // namespace reluva::zero
