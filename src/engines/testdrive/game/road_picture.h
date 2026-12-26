// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The view through the windscreen: the road, what's on it and beside it,
// and the mirror. See docs/engines/testdrive/systems/road-drawing.md.

#include "common/types.h"
#include "engines/testdrive/formats/pictures.h"
#include "engines/testdrive/game/canvas.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/road_sight.h"
#include "engines/testdrive/game/shape_finder.h"
#include "engines/testdrive/game_data.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace reluva::testdrive {

/** Draws the view, as the original does at each turn of its loop. */
class RoadPicture {
public:
    /** The rows of it that show; those above are behind the car's roof. */
    static constexpr int kTop = 19;
    static constexpr int kBottom = RoadSight::kRows;

    /**
     * `data` has to outlive this.
     * @param isSmooth What's drawn are moments between two steps (momentBetween), and not steps.
     */
    explicit RoadPicture(const GameData &data, bool isSmooth = false);

    /** Finds the shapes for the road and for a car's mirror. */
    Error load(size_t car);
    /** For a new car on the road: looks at it afresh. */
    void reset();
    /** The police car sets off after us, whether that step is drawn or not. */
    void sendPolice();
    /** The view after a step, or at a moment. */
    void draw(const DrivingState &state);
    /**
     * After a wreck, the view as it was last looked at (between steps, as
     * it is), with the cracks of one moment more, from 0 to
     * Program::kCracks - 1 in turn.
     */
    void drawCracks(const DrivingState &state, size_t moment);

    /** All of it, colours 0 to 7. */
    const Canvas &canvas() const { return _canvas; }
    /** The mirror's frame, an outline that's drawn over the view. */
    const Shape &mirror() const { return *_mirror; }

private:
    static constexpr size_t kSizes = 4;
    static constexpr size_t kCarSizes = 5;
    static constexpr size_t kCarKinds = 10;
    static constexpr size_t kSigns = 7;
    static constexpr size_t kObstacles = 4;

    /** A shape at its size for how far away it is. */
    template<class T, size_t N = kSizes>
    using BySize = std::array<T, N>;

    /** One of the things that are drawn from the furthest to the nearest, once all are found. */
    struct Sprite {
        OutlinedShape what;
        const Shape *post = nullptr; ///< What it stands on, drawn over it.
        Point at;
        int right;  ///< Where the cliff that's nearer hides it.
        int bottom; ///< And a hill.
    };

    /** A car's or the police's place on the road. */
    struct Spot {
        RoadSlice road;
        int size;       ///< The slice that it's as large as at.
        int row;        ///< Of its wheels.
        bool isNearest; ///< Nothing on the road hides it.
    };

    void look(const DrivingState &state);
    std::optional<Spot> spotAt(const RoadSight &sight, const DrivingState &state, Point place, int n,
                               bool isPolice) const;
    static int bottomOf(const Spot &spot, int hill);
    void drawView(const DrivingState &state);
    void drawSky();
    void drawGround();
    void drawThings(const DrivingState &state);
    void drawCarsOnHorizon(const DrivingState &state, int right, int bottom);
    void drawMirror(const DrivingState &state);
    void drawMirrorGround();
    void drawMirrorThings(const DrivingState &state);
    void drawFrame(const DrivingState &state);
    void drawSprites(const Rect &window, int down);
    void addPolice(const DrivingState &state, const Spot &spot, const Rect &window, bool mirror);

    const GameData &_data;
    const bool _isSmooth;
    Canvas _canvas;
    RoadSight _ahead;
    RoadSight _behind;
    int _policeSlice = 0; ///< Where the police car was last given a size.
    std::vector<Sprite> _sprites;

    const Shape *_mirror = nullptr;
    const Shape *_ticket = nullptr;
    OutlinedShape _cliff;
    OutlinedShape _mirrorCliff;
    BySize<OutlinedShape> _poles;
    BySize<const Shape *> _posts{};
    std::array<BySize<const Shape *>, CliffMark::kKinds> _cliffMarks{};
    std::array<BySize<const Shape *>, kObstacles> _obstacles{};
    std::array<BySize<OutlinedShape>, kSigns> _signs;
    std::array<BySize<OutlinedShape, kCarSizes>, kCarKinds> _cars;
    BySize<OutlinedShape, kCarSizes> _policeBehind; ///< From the front, for the mirror.
    BySize<OutlinedShape, kCarSizes> _policeAhead;
    BySize<OutlinedShape, kCarSizes> _policeLights;
    OutlinedShape _policeNearest; ///< More of it, when it's nearest.
};

} // namespace reluva::testdrive
