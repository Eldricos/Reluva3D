// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

// A particle effect (.eff)
// (docs/engines/tgb/games/majestymanor/formats/eff.md).

namespace reluva::tgb {

/** A value that changes with time: its points, in order of their times. */
struct Graph {
    struct Point {
        float time;
        float value;
    };
    std::string name;
    float repeats = 1; ///< How many times it runs in its longest time.
    float scale = 1;   ///< What its values are multiplied by.
    float longest = 0; ///< The last time a point can have.
    float least = 0;
    float greatest = 0;
    float normal = 0; ///< The value when nothing sets one.
    std::vector<Point> points;

    /** Its value at a time: along a line from point to point, and the last one's after it. */
    float at(float time) const;
};

/** What makes an effect's particles of one kind. */
struct Emitter {
    enum class Turned : uint32_t { kAligned, kFixed, kRandom };
    enum class Shape : uint32_t { kPoint, kLineAcross, kLineDown, kArea };

    std::string name;
    std::vector<Graph> graphs;
    bool fixedAspect = false; ///< A particle is as high as it's wide.
    float forceAngle = 0;     ///< Which way the fixed force pushes, in degrees.
    Turned turned = Turned::kAligned;
    float alignedAngle = 0;
    bool keepAligned = false;
    float randomAngle = 0;
    float randomArc = 0;
    float fixedAngle = 0;
    Shape shape = Shape::kPoint;
    float pivotX = 0; ///< The point of a particle that's at its place, 0 to 1 across it.
    float pivotY = 0;
    bool usesEffectEmission = false;
    bool turnsWithEmission = false;
    bool intense = false; ///< Drawn by adding to what's behind.
    bool single = false;
    bool movesWithEmitter = false;
    bool turnsWithEmitter = false;
    bool firstInFront = false;
    bool blended = false;
    uint32_t blendSource = 0; ///< OpenGL's numbers for the two factors.
    uint32_t blendTarget = 0;
    bool animated = false; ///< `picture` is an animation's name.
    std::string picture;
    uint32_t frame = 0;
};

/** An effect: the graphs over all of it, and its emitters. */
struct Effect {
    enum class Ending : uint32_t { kNever, kStartsAgain, kDeleted, kStops };

    std::vector<Graph> graphs;
    std::vector<Emitter> emitters;
    Ending ending = Ending::kNever; ///< What it does at the end of its life.
    float life = 0;                 ///< In seconds.

    /** Reads a file; fails, with nothing kept, if it isn't one or is damaged. */
    Error read(const std::vector<uint8_t> &file);
};

/** The effect as lines of text, for reading. */
std::vector<std::string> listEffect(const Effect &effect);

} // namespace reluva::tgb
