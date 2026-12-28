// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/look.h"

#include <algorithm>
#include <cmath>

namespace reluva::phoenixvr {

namespace {

constexpr float kPi = 3.1415927f;
constexpr float kHalfPi = 1.5707964f;
// 2π as a float, and as the double the game's fmod takes (0x476460).
constexpr float kTwoPi = 6.2831855f;
constexpr double kTwoPiDouble = 6.2831854820251465;
constexpr float kDegree = 0.017453292f;
// The pointer's step per pixel of mouse (0x47644c).
constexpr float kPointerStep = 0.005f;
// Past these, kBound turns the view (0x476438), 4/16° a frame faster each frame (0x476440).
constexpr float kEdge = 0.98f;
constexpr float kEdgePush = 4.0f;
// A sixteenth of a degree (0x476468): the speeds' unit.
constexpr float kSixteenth = 0.0010908308f;
// Speeds keep 0.9 of themselves a frame (0x476458), stopping below 0.003 radians (0x476450).
constexpr float kDamp = 0.9f;
constexpr double kStop = 0.003;
// kFollow's sensitivity's scale (0x47646c).
constexpr float kFollowScale = 1.0f / 128;
// The zoom's step and limits (0x476478, 0x476470, 0x476474).
constexpr float kZoomStep = 0.087266468f;
constexpr float kZoomMin = 0.78539819f;
constexpr float kZoomMax = 1.7453293f;

// To 0..2π, as the game does after each turn.
float wrap(float a) {
    a = float(std::fmod(double(a), kTwoPiDouble));
    return a < 0 ? a + kTwoPi : a;
}

void damp(float &speed) {
    speed *= kDamp;
    if (std::abs(double(speed * kSixteenth)) < kStop)
        speed = 0;
}

} // namespace

void Look::setDefaultMode(PointerMode mode) {
    _default = mode;
    _dx = _dy = 0;
}

void Look::setViewClip(float yawDegrees, float pitchDegrees) {
    _yawClip = yawDegrees / 180 * kPi;
    _pitchClip = pitchDegrees / 180 * kPi;
}

void Look::moveMouse(int dx, int dy) {
    _dx += dx;
    _dy += dy;
}

void Look::setView(const ViewAngles &view) {
    _view = view;
    _pointerYaw = view.yaw;
    _pointerPitch = view.pitch;
}

void Look::setMode(PointerMode mode) {
    _mode = mode;
    // 0x43ee70: following, the pointer is the view's middle.
    if (mode == PointerMode::kFollow) {
        _pointerX = _pointerY = 0;
        _pointerYaw = _view.yaw;
        _pointerPitch = _view.pitch;
    }
}

void Look::step(bool still, int width, int height) {
    // A still keeps kSystem or takes kStatic; a panorama the default (0x43e365).
    if (still) {
        if (_mode != PointerMode::kSystem && _mode != PointerMode::kStatic)
            setMode(PointerMode::kStatic);
    } else if (_mode != _default) {
        setMode(_default);
    }
    const int dx = _dx;
    const int dy = _dy;
    _dx = _dy = 0;

    switch (_mode) {
    case PointerMode::kSystem:
        break;
    case PointerMode::kStatic:
        // 0x43e881.
        _pointerX += float(dx) * kPointerStep;
        _pointerY += float(dy) * kPointerStep;
        movePointer(width, height);
        break;
    case PointerMode::kBound: {
        // 0x43e56f.
        _pointerX += float(dx) * kPointerStep;
        _pointerY += float(dy) * kPointerStep;
        movePointer(width, height);
        // The edges' pull back is undone by the pointer's keeping its
        // direction below, unless that's behind the eye.
        const ViewAngles drawn = _view;
        if (_pointerX < -kEdge) {
            _turnYaw -= kEdgePush;
            _pointerX += kPointerStep;
        }
        if (_pointerX > kEdge) {
            _turnYaw += kEdgePush;
            _pointerX -= kPointerStep;
        }
        if (_pointerY < -kEdge) {
            _turnPitch += kEdgePush;
            _pointerY += kPointerStep;
        }
        if (_pointerY > kEdge) {
            _turnPitch -= kEdgePush;
            _pointerY -= kPointerStep;
        }
        _view.yaw = wrap(_view.yaw + _turnYaw * kSixteenth);
        _view.pitch = wrap(_view.pitch + _turnPitch * kSixteenth);
        clip();
        // The pointer put back where its direction is seen, by the camera the
        // frame was drawn with (the renderer's +0x3c, 0x44b3d0), not the view
        // turned: so it stays where it is on the screen, held at an edge
        // turning the view for as long as it's there; and on a whole pixel,
        // the nearest (0x44b4a8).
        float x = 0;
        float y = 0;
        if (screenPoint(drawn, width, height, _pointerYaw, _pointerPitch, x, y)) {
            _pointerX = std::round(x) / float(width / 2) - 1;
            _pointerY = std::round(y) / float(height / 2) - 1;
        }
        damp(_turnYaw);
        damp(_turnPitch);
        break;
    }
    case PointerMode::kFollow:
        // 0x43e3ca: the mouse speeds the turning, which then coasts.
        _followYaw += float(dx * _followSensitivity) * kFollowScale;
        _followPitch -= float(dy * _followSensitivity) * kFollowScale;
        _view.yaw = wrap(_pointerYaw + _followYaw * kSixteenth);
        _view.pitch = wrap(_pointerPitch + _followPitch * kSixteenth);
        damp(_followYaw);
        damp(_followPitch);
        clip();
        _pointerYaw = _view.yaw;
        _pointerPitch = _view.pitch;
        break;
    }
}

bool Look::pointAt(float yaw, float pitch, int width, int height) {
    if (_mode == PointerMode::kSystem)
        return false;
    float x = 0;
    float y = 0;
    if (_mode == PointerMode::kFollow || !screenPoint(_view, width, height, yaw, pitch, x, y) || x < 0 ||
        x > float(width) || y < 0 || y > float(height)) {
        _view.yaw = yaw;
        _view.pitch = pitch;
        clip();
        x = float(width) / 2;
        y = float(height) / 2;
        if (_mode != PointerMode::kFollow)
            screenPoint(_view, width, height, yaw, pitch, x, y);
    }
    if (_mode == PointerMode::kFollow) {
        _pointerYaw = _view.yaw;
        _pointerPitch = _view.pitch;
        _followYaw = _followPitch = 0;
        return true;
    }
    _pointerX = x / float(width / 2) - 1;
    _pointerY = y / float(height / 2) - 1;
    movePointer(width, height);
    return true;
}

std::pair<float, float> Look::pointerAhead() const {
    if (_mode != PointerMode::kStatic && _mode != PointerMode::kBound)
        return {_pointerX, _pointerY};
    return {std::clamp(_pointerX + float(_dx) * kPointerStep, -1.0f, 1.0f),
            std::clamp(_pointerY + float(_dy) * kPointerStep, -1.0f, 1.0f)};
}

void Look::movePointer(int width, int height) {
    _pointerX = std::clamp(_pointerX, -1.0f, 1.0f);
    _pointerY = std::clamp(_pointerY, -1.0f, 1.0f);
    float yaw = 0;
    float pitch = 0;
    viewDirection(_view, width, height, (_pointerX + 1) * float(width) / 2, (_pointerY + 1) * float(height) / 2, yaw,
                  pitch);
    _pointerYaw = wrap(yaw);
    _pointerPitch = wrap(pitch);
}

void Look::clip() {
    // 0x43f0f0: yaw within its clip either side of 0, pitch either side of level.
    float yaw = _view.yaw;
    if (yaw > kPi)
        yaw -= kTwoPi;
    if (yaw < -_yawClip)
        yaw = kTwoPi - _yawClip;
    else if (yaw > _yawClip)
        yaw = _yawClip;
    float pitch = _view.pitch;
    if (pitch - kHalfPi < -_pitchClip)
        pitch = kHalfPi - _pitchClip;
    if (pitch - kHalfPi > _pitchClip)
        pitch = _pitchClip + kHalfPi;
    _view.yaw = wrap(yaw);
    _view.pitch = wrap(pitch);
}

void Look::arrowKeys(bool left, bool right, bool up, bool down) {
    if (left)
        _view.yaw -= kDegree;
    if (right)
        _view.yaw += kDegree;
    if (up)
        _view.pitch += kDegree;
    if (down)
        _view.pitch -= kDegree;
}

void Look::zoom(bool in) {
    if (in)
        _view.fov = std::max(_view.fov - kZoomStep, kZoomMin);
    else
        _view.fov = std::min(_view.fov + kZoomStep, kZoomMax);
}

} // namespace reluva::phoenixvr
