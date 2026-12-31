// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::factor5 {

/** A moment of a recorded flight, a `_DEM` file (docs/engines/factor5/games/rogue/formats/dem.md). */
struct RecordedFrame {
    float seconds = 0; // how long it lasts
    uint16_t buttons = 0;
    int8_t stickX = 0;
    int8_t stickY = 0;
};

/** Reads a `_DEM` file. */
Error parseRecording(std::span<const uint8_t> data, std::vector<RecordedFrame> &out);

/** A frame's size, for the tests that build a file. */
constexpr size_t kRecordedFrameSize = 8;

} // namespace reluva::factor5
