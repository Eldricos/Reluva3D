// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/view.h"

namespace reluva::jedi {

View::View(const Camera &camera) : _camera(camera), _sin(sine(-camera.yaw)), _cos(cosine(-camera.yaw)) {
    const Vector3 &eye = camera.place;
    _offsetX = add(multiply(-eye.x, _cos), multiply(-eye.z, _sin));
    _offsetZ = add(multiply(-eye.z, _cos), multiply(-eye.x, -_sin));
    const Fixed raised = multiply(tangent(camera.pitch), kFocal);
    _middle = add(raised, fromWhole(kScreenHeight / 2));
    _middleRow = (raised >> 16) + kScreenHeight / 2;
    constexpr Fixed kHalfHeight = fromWhole((kBottomRow - kTopRow + 1) / 2);
    _topSlope = divide(-add(kHalfHeight, raised), kFocal);
    _bottomSlope = divide(subtract(kHalfHeight, raised), kFocal);
    for (int column = 0; column < kScreenWidth; ++column) {
        const Fixed across = fromWhole(column - kMiddleColumn);
        _depthPerWidth[size_t(column)] = across == 0 ? kFocal : divide(kFocal, across);
        _widthPerDepth[size_t(column)] = divide(across, kFocal);
    }
    for (int row = 0; row < kScreenHeight; ++row)
        _perRow[size_t(row)] = row == _middleRow ? kOne : divide(kOne, fromWhole(row - _middleRow));
}

Vector3 View::toView(const Vector3 &place) const {
    return {add(add(multiply(place.x, _cos), multiply(place.z, _sin)), _offsetX), subtract(place.y, _camera.place.y),
            add(add(multiply(place.z, _cos), multiply(place.x, -_sin)), _offsetZ)};
}

} // namespace reluva::jedi
