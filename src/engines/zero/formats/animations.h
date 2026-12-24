// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/models.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::zero {

/**
 * The hash animations keep bones' and their own names as, unlike the rest
 * of the files: a CRC-32 taken from the highest bit down (polynomial
 * 0x04c11db7), of the name in lower case.
 */
uint32_t hashAnimationName(std::string_view name);

/** A bone's turn (a quaternion: x, y, z, w) and move, at each frame of an animation. */
struct BoneTrack {
    uint32_t bone = 0; ///< hashAnimationName of its name.
    std::vector<std::array<float, 4>> turns;
    std::vector<gfx::Vec3> moves;
};

/** One animation: a walk, a jump. */
struct Animation {
    uint32_t name = 0; ///< hashAnimationName of it.
    size_t frames = 0;
    std::vector<BoneTrack> tracks;

    /**
     * Each of the skeleton's bones to its parent's space at `frame`, a
     * fraction being between two. A bone it has no track for stays at rest.
     */
    std::vector<gfx::Mat4> locals(const Skeleton &skeleton, float frame) const;
    /** How many of its tracks the skeleton has a bone for. */
    size_t bonesIn(const Skeleton &skeleton) const;
};

/** A "zaa_" chunk: a set of animations. */
struct AnimationSet {
    std::string name;
    std::vector<Animation> animations;
};

/** Reads a "zaa_" chunk (docs/engines/zero/games/swbf/formats/animations.md). */
Error readAnimations(const UcfbChunk &chunk, AnimationSet &out);

} // namespace reluva::zero
