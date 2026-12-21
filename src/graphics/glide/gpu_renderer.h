// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The Glide stand-in's GPU backend (docs/common/graphics/glide.md, The GPU
// backend): a Renderer that draws on a gfx::Compute device by the same
// rules as the software reference (the same set-up on the CPU, the pixel
// pipeline in a compute kernel, rasterize.comp), keeping the frame buffer
// and texture memory on the GPU and copying them back when the pipeline's
// buffers are read or written from outside. And a renderer that draws
// every call both ways to compare them.

#include "graphics/glide/pipeline.h"
#include "graphics/gpu_compute.h"

#include <functional>
#include <memory>
#include <string>

namespace reluva::glide {

/**
 * What the GPU backend's batches held, added up over its life: each batch
 * is one dispatch, a workgroup a 16x16 tile with primitives, whose
 * threads take the tile's primitives one after another.
 */
struct GpuBatchStats {
    uint64_t batches = 0;
    uint64_t prims = 0;
    uint64_t tiles = 0;   // tiles with a primitive, each batch's added
    uint64_t entries = 0; // primitives in a tile's list, over all of them
    uint64_t longest = 0; // each batch's longest list, added up
    uint64_t most = 0;    // the longest list of any batch
};

/**
 * The GPU backend on `gpu`, which it then owns. Null (with `error` set) if
 * the device can't run the kernel.
 * @param stats Added to at each batch, if given; it has to outlive the
 *        renderer. Read on the thread that draws.
 */
std::unique_ptr<Renderer> makeGpuRenderer(std::unique_ptr<gfx::Compute> gpu, std::string &error,
                                          GpuBatchStats *stats = nullptr);

/**
 * How a frame drawn by one renderer differs from the same drawn by the
 * software reference, at a buffer swap: both 5:6:5 frames widened to 8
 * bits a channel (the top bits repeated).
 */
struct FrameComparison {
    uint64_t swap = 0;            // the pipeline's swap count
    double meanDifference = 0;    // per channel, of 255, over the frame
    uint64_t pixelsDiffering = 0; // any channel off at all
    uint64_t pixelsOver24 = 0;    // any channel off by more than 24
    int maxDifference = 0;
};

/**
 * Draws with `tested` (the GPU backend) into the pipeline as usual, and
 * every call with the software reference too, into buffers of its own
 * with the same state and textures; `onSwap` gets each frame's comparison.
 * What's written into the buffers from outside (the linear frame buffer)
 * is copied to the reference's.
 */
std::unique_ptr<Renderer> makeComparingRenderer(std::unique_ptr<Renderer> tested,
                                                std::function<void(const FrameComparison &)> onSwap);

} // namespace reluva::glide
