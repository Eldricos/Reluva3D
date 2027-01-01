// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "common/system.h"
#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva {

/** A setting's value (settings::kColourVision); off for anything not known. */
DisplayOptions::ColourVision colourVisionFromSetting(const std::string &value);

/**
 * The colour-vision filter's matrix on linear light, by rows: Machado,
 * Oliveira and Fernandes' simulation at full severity to show one, or a
 * correction that moves what that vision loses into colours it sees;
 * the identity for off. See docs/common/graphics/presentation.md.
 */
std::array<float, 9> colourVisionMatrix(DisplayOptions::ColourVision vision);

/**
 * Brightness, contrast and the colour-vision filter worked out on the
 * processor, as the GPU post stage works them out: on a palette's colours
 * or a frame's pixels, where there's no post stage.
 */
class PictureAdjustment {
public:
    /** None: every colour as it is. */
    PictureAdjustment() = default;
    explicit PictureAdjustment(const DisplayOptions &options);

    /** Whether it leaves every colour as it is. */
    bool none() const { return _none; }
    Color apply(Color c) const;
    /** `count` pixels of RGBA32 (R, G, B, A in memory), alpha kept. */
    void applyRgba(uint8_t *pixels, size_t count) const;

private:
    bool _none = true;
    bool _matrix = false;              // the filter's on: each pixel through _vision
    std::array<uint8_t, 256> _value{}; // without it, a value's out
    std::array<float, 256> _light{};   // with it, a value's light, contrast and brightness on
    std::array<float, 9> _vision{};    // by rows
    std::vector<uint8_t> _encoded;     // light in 65536 steps, 0 to 1, as a value
};

} // namespace reluva
