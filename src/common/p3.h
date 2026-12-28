// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva {

/**
 * A Phar Lap 386|DOS-Extender program: a flat P3 image (.EXP), alone or
 * after the stub that runs its extender (docs/common/p3.md). Offsets are
 * from the file's start; addresses are the program's own, from its
 * segments' base.
 */
struct P3Image {
    /** Memory comes, and the extra after the image is counted, in pages of this. */
    static constexpr uint32_t kPage = 0x1000;

    uint32_t start = 0;       // the P3 header, after the stub; 0 without one
    uint32_t imageOffset = 0; // the load image in the file
    uint32_t imageBytes = 0;  // as stored, packed or not
    uint32_t memoryBytes = 0; // the image unpacked: its own addresses run from 0 to this
    bool packed = false;
    uint32_t minimumExtra = 0; // pages past the image, at the least
    uint32_t maximumExtra = 0;
    uint32_t eip = 0;
    uint32_t esp = 0;
};

/** Reads a P3 program's header; fails, naming what isn't supported, if it isn't one or isn't flat. */
Error parseP3(std::span<const uint8_t> file, P3Image &image);
/** The image as it's loaded, `memoryBytes` long, unpacked if it's packed. */
Error loadP3(std::span<const uint8_t> file, const P3Image &image, std::vector<uint8_t> &out);

} // namespace reluva
