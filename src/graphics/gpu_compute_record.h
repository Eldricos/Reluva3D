// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A gfx::Compute's work written to a file as it's asked for, and played
// back on another device: the same buffers, uploads, kernels, dispatches
// and read-backs in the same order, so the GPU's part of a run can be
// timed on its own (docs/common/graphics/glide.md, Timing a frame). The
// file is Reluva's own: a few records, little-endian.

#include "common/types.h"
#include "graphics/gpu_compute.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

namespace reluva::gfx {

/**
 * `inner`, which it then owns, with each call also written to `file`
 * until `maxBytes` have been written; it stops at a read-back, so the
 * file ends where a replay can. Each read-back's data is written as a
 * checksum, for the replay to compare. Null, with `error` set, if the
 * file can't be made.
 */
std::unique_ptr<Compute> makeRecordingCompute(std::unique_ptr<Compute> inner, const std::filesystem::path &file,
                                              uint64_t maxBytes, std::string &error);

/** What a replay did, its read-backs timed by the device (Compute::timeWork). */
struct Replay {
    uint64_t dispatches = 0;
    uint64_t uploads = 0;
    uint64_t bytesUploaded = 0;
    uint64_t mismatches = 0;  // read-backs whose data differed from the run's
    std::vector<double> work; // each read-back's wait for the work before it, ms
    std::vector<double> copy; // and its copy, ms
    double seconds = 0;       // the whole replay
};

/**
 * Plays `file` back on `device`, timing it.
 */
Error replayCompute(const std::filesystem::path &file, Compute &device, Replay &out);

} // namespace reluva::gfx
