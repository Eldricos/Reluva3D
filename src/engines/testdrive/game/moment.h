// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The moments between two steps of the driving, which the original doesn't
// have: docs/engines/testdrive/systems/road-drawing.md.

#include "engines/testdrive/game/driving.h"

namespace reluva::testdrive {

/** How many DrivingState::policeAcross is of at a moment, where a step's is of 16. */
constexpr int kMomentLane = 256;

/**
 * How a drive looks `part` of `parts` of the way from one step to the next,
 * only to be drawn. Its places are as far along the road as they are in
 * between, each by RoadThing::into counting down from Driving::kStretch, for
 * cars that come towards us too. Where the car points and is across the road
 * goes on within a stretch, where the driving waits for the next one.
 */
DrivingState momentBetween(const DrivingState &before, const DrivingState &after, int part, int parts);

} // namespace reluva::testdrive
