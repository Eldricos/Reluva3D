// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/screen.h"
#include "engines/jedi/world/fixed_math.h"

#include <array>
#include <cstddef>

namespace reluva::jedi {

/** Where the level is seen from. */
struct Camera {
    Vector3 place;
    int yaw = 0;
    int pitch = 0; // up; the picture is only moved, not turned
    int sector = -1;
    /** The light given off by who's looking, 0 to 31. */
    int light = 0;
    /** Whether they see every sector as if it had the same, middling light. */
    bool hasGoggles = false;
};

/** A camera's own directions, and how they fall on the screen. */
class View {
public:
    /** The rows drawn on: one is left black at the top, and one at the bottom. */
    ///@{
    static constexpr int kTopRow = 1;
    static constexpr int kBottomRow = 198;
    ///@}
    static constexpr int kMiddleColumn = kScreenWidth / 2;
    /** How far off the screen is, in its own pixels. */
    static constexpr Fixed kFocal = fromWhole(160);

    /** 0x50294 */
    explicit View(const Camera &camera);

    /** A place as the camera has it: x to the right, y down, z ahead. */
    Vector3 toView(const Vector3 &place) const;

    /** Where on the screen a place in the view falls. */
    ///@{
    Fixed columnOf(Fixed x, Fixed z) const { return add(divide(multiply(x, kFocal), z), fromWhole(kMiddleColumn)); }
    Fixed rowOf(Fixed y, Fixed z) const { return add(_middle, divide(multiply(y, kFocal), z)); }
    ///@}
    /** The row level with the camera. */
    ///@{
    Fixed middle() const { return _middle; }
    int middleRow() const { return _middleRow; }
    ///@}

    /** How far down the top and bottom rows look, for each z. */
    ///@{
    Fixed topSlope() const { return _topSlope; }
    Fixed bottomSlope() const { return _bottomSlope; }
    ///@}

    /** For a column, its z for an x of 1, and its x for a z of 1; in the middle one the first has no meaning. */
    ///@{
    Fixed depthPerWidth(int column) const { return _depthPerWidth[size_t(column)]; }
    Fixed widthPerDepth(int column) const { return _widthPerDepth[size_t(column)]; }
    ///@}
    /** 1 divided by how many rows one is from the middle. */
    Fixed perRow(int row) const { return _perRow[size_t(row)]; }

    const Camera &camera() const { return _camera; }
    Fixed sinYaw() const { return _sin; }
    Fixed cosYaw() const { return _cos; }

private:
    Camera _camera;
    Fixed _sin; // of the turn back from the camera's
    Fixed _cos;
    Fixed _offsetX;
    Fixed _offsetZ;
    Fixed _middle; // the row level with the camera
    int _middleRow;
    Fixed _topSlope;
    Fixed _bottomSlope;
    std::array<Fixed, kScreenWidth> _depthPerWidth{};
    std::array<Fixed, kScreenWidth> _widthPerDepth{};
    std::array<Fixed, kScreenHeight> _perRow{};
};

} // namespace reluva::jedi
