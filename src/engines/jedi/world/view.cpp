// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/view.h"

#include <algorithm>

namespace reluva::jedi {

Frame frameOfSize(int size) {
    constexpr std::array<Frame, 10> kFrames = {{{160, 100, 320, 198},
                                                {160, 95, 320, 172},
                                                {160, 95, 320, 160},
                                                {160, 95, 320, 120},
                                                {160, 95, 304, 144},
                                                {160, 95, 288, 140},
                                                {160, 95, 256, 130},
                                                {160, 95, 240, 120},
                                                {160, 95, 224, 110},
                                                {160, 95, 192, 100}}};
    return kFrames[size_t(std::clamp(size, 0, int(kFrames.size()) - 1))];
}

View::View(const Camera &camera, const Frame &frame)
    : _camera(camera), _frame(frame), _sin(sine(-camera.yaw)), _cos(cosine(-camera.yaw)) {
    const Vector3 &eye = camera.place;
    _offsetX = add(multiply(-eye.x, _cos), multiply(-eye.z, _sin));
    _offsetZ = add(multiply(-eye.z, _cos), multiply(-eye.x, -_sin));
    const Fixed focal = frame.focal();
    const Fixed raised = multiply(tangent(camera.pitch), focal);
    _middle = add(raised, fromWhole(frame.middleY));
    _middleRow = (raised >> 16) + frame.middleY;
    const Fixed halfHeight = fromWhole(frame.h) / 2;
    _topSlope = divide(-add(halfHeight, raised), focal);
    _bottomSlope = divide(subtract(halfHeight, raised), focal);
    for (int column = 0; column < kScreenWidth; ++column) {
        const Fixed across = fromWhole(column - frame.middleX);
        _depthPerWidth[size_t(column)] = across == 0 ? focal : divide(focal, across);
        _widthPerDepth[size_t(column)] = divide(across, focal);
    }
    for (int row = 0; row < kScreenHeight; ++row)
        _perRow[size_t(row)] = row == _middleRow ? kOne : divide(kOne, fromWhole(row - _middleRow));
}

Vector3 View::toView(const Vector3 &place) const {
    return {add(add(multiply(place.x, _cos), multiply(place.z, _sin)), _offsetX), subtract(place.y, _camera.place.y),
            add(add(multiply(place.z, _cos), multiply(place.x, -_sin)), _offsetZ)};
}

} // namespace reluva::jedi
