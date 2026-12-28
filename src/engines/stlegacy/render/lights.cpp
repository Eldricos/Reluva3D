// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/render/lights.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace reluva::stlegacy {

gfx::Vec3 sceneAmbient(std::span<const SceneLight> lights) {
    gfx::Vec3 sum{0, 0, 0};
    for (const SceneLight &l : lights)
        if (l.kind == SceneLightKind::kAmbient)
            for (size_t i = 0; i < 3; ++i)
                sum[i] += l.color[i];
    return sum;
}

int gatherLights(std::span<const SceneLight> lights, int shadowLight, const gfx::Vec3 &centre, float radius,
                 std::array<EffectLight, kMaxEffectLights> &out, const LightSettings &settings) {
    struct Ranked {
        EffectLight light;
        float rank = 0;
    };
    std::vector<Ranked> list;
    for (size_t i = 0; i < lights.size(); ++i) {
        const SceneLight &l = lights[i];
        const bool flagged = int(i) == shadowLight;
        Ranked r;
        r.light.color = l.color;
        if (l.kind == SceneLightKind::kDirected) {
            for (size_t k = 0; k < 3; ++k)
                r.light.position[k] = centre[k] - l.forward[k] * settings.directedDistance;
            r.light.reach = settings.directedReach;
            r.light.fade = settings.directedFade;
            r.rank = -settings.directedFade;
        } else if (l.kind == SceneLightKind::kPoint) {
            const float range = l.range > 1 ? l.range : l.start * settings.rangeScale;
            const float dx = l.position[0] - centre[0];
            const float dy = l.position[1] - centre[1];
            const float dz = l.position[2] - centre[2];
            const float d2 = dx * dx + dy * dy + dz * dz;
            const float distance = d2 > 0 ? std::sqrt(d2) : 0;
            r.rank = distance - (l.start + range + radius);
            if (!(r.rank < 0))
                continue;
            r.light.position = l.position;
            r.light.reach = l.start;
            r.light.fade = range;
        } else {
            continue;
        }
        if (flagged) {
            r.light.flag = true;
            r.rank = -std::numeric_limits<float>::max();
        }
        // Before the first ranked higher (0x56a430), so a tie keeps the
        // order they came in.
        const auto at =
            std::find_if(list.begin(), list.end(), [&](const Ranked &other) { return r.rank < other.rank; });
        list.insert(at, r);
    }
    const int n = std::min({int(list.size()), settings.maxLights, int(kMaxEffectLights)});
    for (int i = 0; i < n; ++i)
        out[size_t(i)] = list[size_t(i)].light;
    return std::max(n, 0);
}

std::array<float, 4> materialAmbient(const gfx::Vec3 &scene, const std::array<float, 4> &material, float scale) {
    std::array<float, 4> out = material;
    for (size_t i = 0; i < 3; ++i)
        out[i] = std::clamp(scene[i] * scale + material[i], 0.0f, 1.0f);
    return out;
}

} // namespace reluva::stlegacy
