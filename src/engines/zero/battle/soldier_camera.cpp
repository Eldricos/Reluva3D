// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/soldier_camera.h"

#include "common/maths.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>

namespace reluva::zero {

void SoldierCamera::update(float seconds, const Fighter &fighter, const CollisionWorld &world, bool firstPerson) {
    const Soldier &body = fighter.body;
    const SoldierClass &type = body.type();
    const bool zoomed = fighter.zoom() > 1;
    const CameraView &view = type.views[size_t(body.posture())][zoomed ? 1 : 0];
    const float s = maths::sin(body.yaw());
    const float c = maths::cos(body.yaw());
    _right = {-c, 0, s};
    _back = times(body.aim(), -1);
    _up = cross(_back, _right);
    const float wide =
        2 * maths::atan2(maths::tan((firstPerson ? type.firstPersonFov : type.thirdPersonFov) / 2), fighter.zoom());

    constexpr float kTooFar = 80; // metres it jumps over (0x449aa0)
    const gfx::Vec3 centre = gfx::transformPoint(frameOf({c, 0, -s}, {0, 1, 0}, {s, 0, c}, body.place()),
                                                 {-view.centre[0], view.centre[1], view.centre[2]});
    if (length(minus(centre, _centre)) > kTooFar)
        _settled = false;
    // Up and down more slowly than across, so steps don't shake it.
    constexpr float kAcross = 40; // of the way left, a second
    constexpr float kUpwards = 12;
    constexpr float kOffset = 10;
    constexpr float kZooms = 12;
    const auto ease = [&](float &value, float to, float rate) {
        value = _settled ? value + (to - value) * std::min(1.0f, rate * seconds) : to;
    };
    ease(_centre[0], centre[0], kAcross);
    ease(_centre[1], centre[1], kUpwards);
    ease(_centre[2], centre[2], kAcross);
    for (size_t i = 0; i < 3; ++i)
        ease(_offset[i], view.offset[i], kOffset);
    ease(_fov, wide, kZooms);
    _settled = true;
    if (firstPerson) {
        _eye = body.eye();
        return;
    }

    // Behind along the view, looking down by the tilt; four rays about its
    // edges keep it on this side of walls.
    const float tilted = maths::sin(view.tilt);
    const gfx::Vec3 back = unit(along(_back, _up, tilted));
    const gfx::Vec3 up = unit(cross(back, _right));
    const gfx::Vec3 wanted = along(along(along(_centre, _right, _offset[0]), up, _offset[1]), back, _offset[2]);
    const gfx::Vec3 way = minus(wanted, _centre);
    constexpr float kEdge = 0.2f;
    float share = 1;
    for (const auto &[x, y] : {std::pair{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}}) {
        const gfx::Vec3 aside = along(times(_right, x * kEdge), up, y * kEdge);
        if (const std::optional<RayHit> hit =
                world.ray(plus(_centre, times(aside, 0.5f)), plus(wanted, aside), Stops::kSoldiers))
            share = std::min(share, hit->fraction);
    }
    _eye = along(_centre, way, std::max(0.05f, share * 0.95f));
}

} // namespace reluva::zero
