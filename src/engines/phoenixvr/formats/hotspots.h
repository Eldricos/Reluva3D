// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Phoenix VR's hot spots (.tst). See docs/engines/phoenixvr/games/shmummy/formats/tst.md.

#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::phoenixvr {

/**
 * A hot spot of a warp: a part of its view, in radians. `yaw0` to `yaw1`
 * is from 0 to 2π, going past 2π back to 0 when `yaw0` is the greater;
 * `pitch0` and `pitch1` bound it from 0 (straight up) to π (straight
 * down), in either order.
 */
struct HotSpot {
    float yaw0 = 0;
    float yaw1 = 0;
    float pitch0 = 0;
    float pitch1 = 0;

    /** Whether the direction (yaw, pitch) is in it. */
    bool contains(float yaw, float pitch) const;
};

/** Reads a .tst file: its hot spots, in the order of the tests they start (0, 1, 2...). */
Error parseHotSpots(const std::vector<uint8_t> &data, std::vector<HotSpot> &out);

} // namespace reluva::phoenixvr
