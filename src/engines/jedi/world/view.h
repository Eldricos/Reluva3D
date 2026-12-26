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

/** The part of the screen that a level is drawn on, which the player may make smaller. */
struct Frame {
    int middleX = kScreenWidth / 2;
    int middleY = kScreenHeight / 2;
    int w = kScreenWidth;
    /** Of the whole screen's, one row is left black at the top, and one at the bottom. */
    int h = kScreenHeight - 2;

    int left() const { return middleX - w / 2; }
    int right() const { return left() + w - 1; }
    int top() const { return middleY - h / 2; }
    int bottom() const { return top() + h - 1; }
    /** How far off the screen is, in its own pixels: both edges are always at 45 degrees. */
    Fixed focal() const { return fromWhole(w / 2); }
    /** How large a weapon or a mask is drawn on it, for 1 on one as wide as the screen; and the other way round. */
    ///@{
    Fixed scale() const { return divide(fromWhole(w), fromWhole(kScreenWidth)); }
    Fixed unscaled() const { return divide(kOne, scale()); }
    ///@}
};

/** The one for a size as the player sets it, from 0, the whole screen, to 9 (0xe513c). */
Frame frameOfSize(int size);

/** A camera's own directions, and how they fall on the screen. */
class View {
public:
    /** 0x50294, 0x50424 */
    explicit View(const Camera &camera, const Frame &frame = {});

    /** A place as the camera has it: x to the right, y down, z ahead. */
    Vector3 toView(const Vector3 &place) const;

    /** Where on the screen a place in the view falls. */
    ///@{
    Fixed columnOf(Fixed x, Fixed z) const {
        return add(divide(multiply(x, _frame.focal()), z), fromWhole(_frame.middleX));
    }
    Fixed rowOf(Fixed y, Fixed z) const { return add(_middle, divide(multiply(y, _frame.focal()), z)); }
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
    const Frame &frame() const { return _frame; }
    Fixed sinYaw() const { return _sin; }
    Fixed cosYaw() const { return _cos; }

private:
    Camera _camera;
    Frame _frame;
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
