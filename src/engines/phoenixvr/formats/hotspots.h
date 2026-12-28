// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Phoenix VR's hot spots (.tst). See docs/engines/phoenixvr/games/shmummy/formats/tst.md.

#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::phoenixvr {

/**
 * A hot spot of a warp: a part of its view, in radians. `yaw0` and `yaw1`,
 * from 0 to 2π, bound it in either order, by the shorter way round;
 * `pitch0` and `pitch1` from 0 (straight down) to π (straight up).
 */
struct HotSpot {
    float yaw0 = 0;
    float yaw1 = 0;
    float pitch0 = 0;
    float pitch1 = 0;

    /** Whether the direction (yaw, pitch) is in it. */
    bool contains(float yaw, float pitch) const;

    /** The yaws it is from and to, `to` past 2π when it goes round past 0. */
    void yawSpan(float &from, float &to) const;
};

/** Reads a .tst file: its hot spots, in the order of the tests they start (0, 1, 2...). */
Error parseHotSpots(const std::vector<uint8_t> &data, std::vector<HotSpot> &out);

} // namespace reluva::phoenixvr
