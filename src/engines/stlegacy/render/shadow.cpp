// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/render/shadow.h"

#include "common/maths.h"

#include <cmath>

namespace reluva::stlegacy {

int shadowMapSize(GraphicsDetail detail, float screenSize) {
    // The bounds 32, 64, 128, 256 and 512 (0x6d8800, 0x6c9a20, 0x6cbb2c,
    // 0x6cbed8, 0x6d87fc); each level past Medium one step bigger.
    if (detail == GraphicsDetail::kLow)
        return 0;
    static constexpr float kBounds[5] = {32, 64, 128, 256, 512};
    int step = 0;
    while (step < 5 && screenSize >= kBounds[step])
        ++step;
    const int shift = int(detail) - int(GraphicsDetail::kMedium);
    const int level = step + shift; // 32 << (level - 2) from level 2
    return level < 2 ? 0 : 32 << (level - 2);
}

float shadowScreenSize(float radius, float distance, float fovY, int screenHeight) {
    const float t = maths::tan(fovY / 2);
    if (distance <= 0 || t <= 0)
        return 0;
    return radius * float(screenHeight) * 0.5f / (distance * t);
}

ShadowView shadowView(const gfx::Vec3 &toLight, const gfx::Vec3 &centre, float radius, const gfx::Vec3 &up,
                      const ShadowSettings &settings) {
    ShadowView out;
    const float dist = settings.camNear + settings.camDist + radius;
    out.eye = {centre[0] + toLight[0] * dist, centre[1] + toLight[1] * dist, centre[2] + toLight[2] * dist};
    const gfx::Vec3 forward{-toLight[0], -toLight[1], -toLight[2]};
    gfx::Vec3 u = up;
    const float along = forward[0] * up[0] + forward[1] * up[1] + forward[2] * up[2];
    if (std::fabs(along) > 0.999f)
        u = std::fabs(up[0]) < 0.5f ? gfx::Vec3{1, 0, 0} : gfx::Vec3{0, 1, 0};
    out.view = gfx::lookAlong(out.eye, forward, u);
    // D3DXMatrixOrthoLH(2r, 2r, near, near + 2r + camDist): depth 0 at the
    // near plane to 1 at the far, along the way the light looks (Reluva's
    // view looks down -z).
    const float zn = settings.camNear;
    const float zf = settings.camNear + 2 * radius + settings.camDist;
    gfx::Mat4 p{};
    p[0] = 1 / radius;
    p[5] = 1 / radius;
    p[10] = -1 / (zf - zn);
    p[14] = -zn / (zf - zn);
    p[15] = 1;
    out.projection = p;
    out.viewProj = gfx::multiply(p, out.view);
    return out;
}

bool receiverInMap(float screenSize, const ShadowSettings &settings) {
    return !(screenSize < settings.receiverCutoff);
}

} // namespace reluva::stlegacy
