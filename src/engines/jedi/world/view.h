// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/screen.h"
#include "engines/jedi/world/fixed_math.h"

#include <cstddef>
#include <vector>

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
    /** How far off the screen is, in its own pixels: both edges of the original's are always at 45 degrees. */
    int distance = kScreenWidth / 2;
    ScreenSize screen = {};

    int left() const { return middleX - w / 2; }
    int right() const { return left() + w - 1; }
    int top() const { return middleY - h / 2; }
    int bottom() const { return top() + h - 1; }
    /** Whether the player has made it narrower than the screen, and all in it smaller. */
    bool isNarrow() const { return distance < screen.scale * kScreenWidth / 2; }
    /** How large a weapon or a mask is drawn on it, for 1 on the original's whole screen; and the other way round. */
    ///@{
    template<typename Number>
    Number scale() const {
        return divide(wholeNumber<Number>(2 * distance), wholeNumber<Number>(kScreenWidth));
    }
    template<typename Number>
    Number unscaled() const {
        return divide(wholeNumber<Number>(1), scale<Number>());
    }
    ///@}
};

/** The one for a size as the player sets it, from 0, the whole screen, to 9 (0xe513c). */
Frame frameOfSize(int size, const ScreenSize &screen = {});

/** A camera's own directions, and how they fall on the screen. */
template<typename Number>
class ViewOf {
public:
    /** 0x50294, 0x50424 */
    explicit ViewOf(const Camera &camera, const Frame &frame = {});

    /** A place as the camera has it: x to the right, y down, z ahead. */
    VectorOf<Number> toView(const Vector3 &place) const;

    /** Where on the screen a place in the view falls. */
    ///@{
    Number columnOf(Number x, Number z) const {
        return add(divide(multiply(x, _distance), z), wholeNumber<Number>(_frame.middleX));
    }
    Number rowOf(Number y, Number z) const { return add(_middle, divide(multiply(y, _distance), z)); }
    ///@}
    /** The row level with the camera. */
    ///@{
    Number middle() const { return _middle; }
    int middleRow() const { return _middleRow; }
    ///@}

    /** How far to the right the right edge looks, and how far down the top and bottom rows do, for each z. */
    ///@{
    Number sideSlope() const { return _sideSlope; }
    Number topSlope() const { return _topSlope; }
    Number bottomSlope() const { return _bottomSlope; }
    ///@}

    /** For a column, its z for an x of 1, and its x for a z of 1; in the middle one the first has no meaning. */
    ///@{
    Number depthPerWidth(int column) const { return _depthPerWidth[size_t(column)]; }
    Number widthPerDepth(int column) const { return _widthPerDepth[size_t(column)]; }
    ///@}
    /** 1 divided by how many rows one is from the middle. */
    Number perRow(int row) const { return _perRow[size_t(row)]; }

    const Camera &camera() const { return _camera; }
    const Frame &frame() const { return _frame; }
    /** Frame::distance. */
    Number distance() const { return _distance; }
    Number sinYaw() const { return _sin; }
    Number cosYaw() const { return _cos; }

private:
    Camera _camera;
    Frame _frame;
    Number _distance;
    Number _sin; // of the turn back from the camera's
    Number _cos;
    Number _offsetX;
    Number _offsetZ;
    Number _middle; // the row level with the camera
    int _middleRow;
    Number _sideSlope;
    Number _topSlope;
    Number _bottomSlope;
    std::vector<Number> _depthPerWidth;
    std::vector<Number> _widthPerDepth;
    std::vector<Number> _perRow;
};
/** As the original has it. */
using View = ViewOf<Fixed>;

} // namespace reluva::jedi
