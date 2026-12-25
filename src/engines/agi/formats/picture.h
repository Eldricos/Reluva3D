// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::agi {

/** A picture's size, in the pixels it's drawn in: each two of the screen's wide. */
///@{
constexpr int kPictureWidth = 160;
constexpr int kPictureHeight = 168;
///@}

/** What a step of a picture does, by its byte. */
enum class PictureOp : uint8_t {
    kColour = 0xf0, ///< Draw in a colour from now on.
    kNoColour,
    kPriority, ///< Draw in a priority from now on.
    kNoPriority,
    kStepsDown,   ///< Lines across and down by turns, the first down.
    kStepsAcross, ///< The same, the first across.
    kLines,
    kShortLines, ///< Lines too, each point given by how far it is from the last.
    kFill,
    kPen,
    kPlot, ///< Marks made with the pen.
};

/** A point of a picture. */
struct PicturePoint {
    uint8_t x = 0; ///< 0-159.
    uint8_t y = 0; ///< 0-167.
};

/** One step of drawing a picture. */
struct PictureStep {
    PictureOp op = PictureOp::kColour;
    uint8_t value = 0; ///< The colour, the priority or the pen.
    /** The corners of lines, one after another; where to fill from, or to mark. */
    std::vector<PicturePoint> points;
    std::vector<uint8_t> textures; ///< kPlot with a pen that has a texture: one for each point.
};

/** Set in a pen's value when each of its marks is given a texture. */
constexpr uint8_t kTexturedPen = 0x20;

/** A picture resource: the steps that draw it. */
struct Picture {
    std::vector<PictureStep> steps;
    size_t size = 0; ///< Bytes read, with the end mark.
};

/**
 * Reads a picture resource, its points kept inside the picture as the original does.
 * @return An error if it has no end mark.
 */
Error parsePicture(std::span<const uint8_t> resource, Picture &out);

} // namespace reluva::agi
