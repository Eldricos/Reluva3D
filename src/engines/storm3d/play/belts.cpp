// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The asteroid belts: fields carried along their paths. See
// docs/engines/storm3d/games/armada/systems/movement.md.

#include "common/text.h"
#include "engines/storm3d/play/cineractive.h"
#include "engines/storm3d/play/mission_view.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>
#include <string>

namespace reluva::storm3d {

gfx::Vec3 MissionView::pathPointOf(const std::vector<gfx::Vec3> &path, float time) {
    if (path.empty())
        return {};
    const float whole = std::floor(time);
    if (whole < 0)
        return path.front();
    if (whole >= float(path.size() - 1))
        return path.back();
    return Cineractive::curveAt(path, 0, size_t(whole), std::fmod(time, 1.0f));
}

void MissionView::readBelts(const BznMap &map) {
    // A field's 8th: whether it's on a belt; then its offset from the
    // path, its place along it, its time, its speed and its path's name
    // (0x44d020), the path's own speed winning (0x44d120).
    _belts.clear();
    _asteroidSquares.clear();
    auto real = [&](size_t field) {
        float v = 0;
        if (field < map.fields.size() && map.fields[field].data.size() >= 4)
            std::memcpy(&v, map.fields[field].data.data(), 4);
        return v;
    };
    // A field not on a belt marks its square, ASTEROID_BELT_PATHING_DISTANCE
    // (150) across, impassable (0x44cff7: the planner's IMPASSABLE_TERRAIN);
    // a belt's path marks its squares at ASTEROID_BELT_PATHING_COST, 201
    // (0x433049). Both mark the grid that stations are placed by too.
    constexpr float kHalf = 75;
    constexpr int kBeltCost = 201;
    std::vector<gfx::Vec3> fields;
    for (size_t k = 0; k < map.objects.size(); ++k) {
        const BznMap::Object &o = map.objects[k];
        Odf def;
        if (def.load(o.odf + ".odf", odfLoader()) || !text::equalsIgnoreCase(def.string("classLabel"), "asteroidfield"))
            continue;
        const size_t f = o.firstField;
        const bool onBelt =
            f + 13 < map.fields.size() && !map.fields[f + 7].data.empty() && map.fields[f + 7].data[0] != 0;
        const BznMap::Path *path = nullptr;
        if (onBelt) {
            const std::vector<uint8_t> &name = map.fields[f + 13].data;
            const std::string label(name.begin(), std::find(name.begin(), name.end(), uint8_t(0)));
            for (const BznMap::Path &p : map.paths)
                if (p.kind == 3 && p.name == label && !p.points.empty())
                    path = &p;
        }
        if (!path) {
            fields.push_back(o.position);
            continue;
        }
        // Its place on the path: of the points each 0.01 along it, the
        // nearest within 100000 squared, else the map's.
        Belt b{k, path->name, path->points, {}, real(f + 9), real(f + 9), path->speed};
        if (map.fields[f + 8].data.size() >= 12)
            std::memcpy(b.offset.data(), map.fields[f + 8].data.data(), 12);
        float nearest = 100000;
        for (float t = 0; t < float(path->points.size()); t += 0.01f) {
            const gfx::Vec3 p = pathPointOf(path->points, t);
            const gfx::Vec3 d{o.position[0] - p[0], o.position[1] - p[1], o.position[2] - p[2]};
            const float squared = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
            if (squared < nearest)
                nearest = squared, b.closest = t, b.offset = d;
        }
        b.time = b.closest;
        _belts.push_back(std::move(b));
    }
    // A belt's path, a square each time it's gone more than half of one
    // on (0x432f80).
    for (const BznMap::Path &p : map.paths) {
        if (p.kind != 3 || p.points.empty())
            continue;
        std::optional<gfx::Vec3> last;
        for (float t = 0; t < float(p.points.size()); t += 0.01f) {
            const gfx::Vec3 at = pathPointOf(p.points, t);
            if (last && std::hypot(at[0] - (*last)[0], at[1] - (*last)[1], at[2] - (*last)[2]) <= kHalf)
                continue;
            _asteroidSquares.push_back(at);
            last = at;
        }
    }
    for (const gfx::Vec3 &at : _asteroidSquares)
        _terrain.mark(at, kHalf, kBeltCost);
    for (const gfx::Vec3 &at : fields) {
        _terrain.mark(at, kHalf, Movement::Terrain::kImpassable);
        _asteroidSquares.push_back(at);
    }
}

void MissionView::runBelts(double seconds) {
    for (Belt &b : _belts) {
        if (b.object >= _mapObjects.size())
            continue;
        // Its height stays the map's, whatever its offset's: put back on
        // the map after (0x44ce63), Romulan 3's ten are each at their
        // map heights in the program's save.
        const gfx::Vec3 on = pathPointOf(b.path, b.time);
        const gfx::Vec3 at{on[0] + b.offset[0], _mapObjects[b.object].second[1], on[2] + b.offset[2]};
        _scene.moveObject(b.object, at);
        _mapObjects[b.object].second = at;
        b.time += float(seconds) * b.speed;
        if (const float end = float(b.path.size() - 1); b.time > end)
            b.time -= end;
    }
}

} // namespace reluva::storm3d
