// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Renderer that times another's work, to see where a frame's time goes
// (docs/common/graphics/glide.md, Timing a frame).

#include "graphics/glide/pipeline.h"

#include <cstdint>
#include <memory>

namespace reluva::glide {

/** The time a renderer took, in nanoseconds, by what it was asked to do. */
struct RendererTimes {
    uint64_t drawing = 0;    // triangles, lines, points, fragments and clears
    uint64_t sync = 0;       // all the buffers made current (a lock)
    uint64_t syncBuffer = 0; // one buffer (a presented frame)
    uint64_t hostWrote = 0;  // pixels written straight into a buffer
    uint64_t textures = 0;   // texture memory and tables changed
    uint64_t swapped = 0;    // the buffers swapped
    uint64_t syncs = 0;      // how many syncs
    uint64_t syncBuffers = 0;
};

/**
 * `inner`, which it then owns, with each call's time added to `times`,
 * which has to outlive it.
 */
std::unique_ptr<Renderer> makeTimedRenderer(std::unique_ptr<Renderer> inner, RendererTimes &times);

} // namespace reluva::glide
