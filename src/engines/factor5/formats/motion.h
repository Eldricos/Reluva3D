// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/factor5/formats/model.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::factor5 {

/** How a walker's parts move, a file such as `atat_walk` (docs/engines/factor5/games/rogue/formats/motion.md). */
struct Motion {
    /** One of the model's nodes, the root left out, in the model's order. */
    struct Part {
        std::vector<float> times;                // of each key, as a share of the whole motion; none when it's still
        std::vector<std::array<float, 4>> turns; // a quaternion, x y z w: one, or one for each key
        std::vector<Vector> positions;           // one, or one for each key
        Vector scale{};
    };
    std::vector<Part> parts;
};

/** Reads a motion's file. */
Error parseMotion(std::span<const uint8_t> data, Motion &out);

/** The file's sizes, for the tests that build one. */
///@{
constexpr size_t kMotionHeader = 28;
constexpr size_t kMotionPartSize = 28;
///@}

} // namespace reluva::factor5
