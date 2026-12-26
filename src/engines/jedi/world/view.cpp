// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/view.h"

#include <algorithm>
#include <array>

namespace reluva::jedi {

Frame frameOfSize(int size, const ScreenSize &screen) {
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
    const Frame &own = kFrames[size_t(std::clamp(size, 0, int(kFrames.size()) - 1))];
    // A wider screen's is wider by as much, and always an even number of pixels.
    const int width = own.w * screen.width / kScreenWidth & ~1;
    return {screen.w() / 2,       own.middleY * screen.scale, width * screen.scale,
            own.h * screen.scale, own.w / 2 * screen.scale,   screen};
}

template<typename Number>
ViewOf<Number>::ViewOf(const Camera &camera, const Frame &frame)
    : _camera(camera), _frame(frame), _distance(wholeNumber<Number>(frame.distance)),
      _sin(toNumber<Number>(sine(-camera.yaw))), _cos(toNumber<Number>(cosine(-camera.yaw))) {
    const VectorOf<Number> eye = toNumbers<Number>(camera.place);
    _offsetX = add(multiply(-eye.x, _cos), multiply(-eye.z, _sin));
    _offsetZ = add(multiply(-eye.z, _cos), multiply(-eye.x, -_sin));
    const Number raised = multiply(toNumber<Number>(tangent(camera.pitch)), _distance);
    _middle = add(raised, wholeNumber<Number>(frame.middleY));
    _middleRow = wholePart(raised) + frame.middleY;
    const Number halfHeight = wholeNumber<Number>(frame.h) / 2;
    _sideSlope = divide(wholeNumber<Number>(frame.w / 2), _distance);
    _topSlope = divide(-add(halfHeight, raised), _distance);
    _bottomSlope = divide(subtract(halfHeight, raised), _distance);
    for (int column = 0; column < frame.screen.w(); ++column) {
        const Number across = wholeNumber<Number>(column - frame.middleX);
        _depthPerWidth.push_back(across == 0 ? _distance : divide(_distance, across));
        _widthPerDepth.push_back(divide(across, _distance));
    }
    for (int row = 0; row < frame.screen.h(); ++row)
        _perRow.push_back(row == _middleRow ? wholeNumber<Number>(1)
                                            : divide(wholeNumber<Number>(1), wholeNumber<Number>(row - _middleRow)));
}

template<typename Number>
VectorOf<Number> ViewOf<Number>::toView(const Vector3 &place) const {
    const VectorOf<Number> at = toNumbers<Number>(place);
    return {add(add(multiply(at.x, _cos), multiply(at.z, _sin)), _offsetX),
            toNumber<Number>(subtract(place.y, _camera.place.y)),
            add(add(multiply(at.z, _cos), multiply(at.x, -_sin)), _offsetZ)};
}

template class ViewOf<Fixed>;
template class ViewOf<Fine>;

} // namespace reluva::jedi
