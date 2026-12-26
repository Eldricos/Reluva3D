// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Where the road is on the screen, ahead and in the mirror. See
// docs/engines/testdrive/systems/road-drawing.md.

#include "engines/testdrive/formats/program.h"
#include "engines/testdrive/game/driving.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::testdrive {

/** Where the road's edges are across the screen, at one row of it or one stretch of the road. */
struct RoadEdges {
    int outerLeft = 0; ///< The shoulder's.
    int left = 0;
    int right = 0;
    int outerRight = 0; ///< The other shoulder's.
};

/** A stretch of the road as it's seen from the car. */
struct RoadSlice {
    int x = 0; ///< Its middle, sideways from the car's, in the road's own units.
    int y = 0; ///< Its height above the driver's eyes, in the same.
    int row = 0;
    int centre = 0;
    RoadEdges edges;
    uint8_t object = 0; ///< What stands, lies or drives there (RoadKind::object).
};

/**
 * The road in sight, ahead or behind. On its right is a cliff, and on its
 * left a drop. It's worked out for a step at a time from the one before.
 */
class RoadSight {
public:
    enum class Way : uint8_t { kAhead, kBehind };

    static constexpr int kSlices = 40;      ///< One more than are seen, which are from 1, the nearest.
    static constexpr int kRows = 111;       ///< Of the view ahead, whose first 19 the car's roof hides.
    static constexpr int kMirrorLeft = 240; ///< Where the mirror's view starts across the screen.

    /** `program` has to outlive this. */
    RoadSight(const Program &program, Way way);

    /** Forgets the step before: for a new car. */
    void reset() { end = 0; }
    /** Looks along the road from where the car is. */
    void look(const DrivingState &state);
    /** The same for a moment between two steps (momentBetween), in fractions, and without the step before. */
    void lookBetween(const DrivingState &moment);

    /** How wide the road is ahead at a slice, from its middle to an edge, in quarters of a pixel. */
    int halfWidth(int slice) const;
    /** The road between a slice and the one that's nearer, `back` of the way to that. */
    RoadSlice between(int slice, double back) const;

    std::array<RoadSlice, kSlices> slices; ///< For a moment between two steps, 0 is what's just gone by.
    std::array<RoadEdges, kRows> rows;     ///< From the horizon down.
    int end = 0;                           ///< The slice after the last one in sight.
    int horizon = 0;                       ///< The highest row the road gets to.
    int horizonSlice = 0;                  ///< The slice that's there.
    int cliff = 0;                         ///< Where the cliff that hides the road starts across the screen.
    int cliffRow = 0;
    int cliffSlice = 0; ///< The slice that's at it, or 0 if none is.
    /**
     * Where a bend to the left goes furthest over the drop, and the row of
     * that. Below it there's ground between there and the road.
     */
    ///@{
    int bend = 0;
    int bendRow = 0;
    ///@}

private:
    struct Lens;
    static const Lens kWindscreen;
    static const Lens kMirror;

    void startLooking();
    double distanceOf(int slice) const;
    int rowOf(const RoadSlice &slice, int distance) const;
    int rowAt(double x, double y, double distance) const;
    int columnOf(int x, int distance) const;
    void placeEdges(RoadSlice &slice, int distance, int halfWidth) const;
    void limitSight(int slice, bool &hidden);
    void fillRows(int firstChanged);
    void fillRowsBetween();

    const Program &_program;
    const Lens &_lens;
    double _part = 0; ///< How much of a stretch the slices are nearer than at a step.
};

} // namespace reluva::testdrive
