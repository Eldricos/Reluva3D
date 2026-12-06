// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The interface's buttons on the map: time stopped, orders cancelled, and
// an enemy's sight shown (docs/engines/stawayteam/systems/maps.md#the-interface).

#include "engines/stawayteam/ui/layout.h"
#include "engines/stawayteam/ui/map_screen.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace reluva::stawayteam {

namespace {

constexpr float kPi = 3.14159265f;
// Time stopped: its words (0x5be1b2), this far under the view's top
// (0x5be1dc).
const char *const kPauseText = "Pause Time Activated";
constexpr int kPauseTextX = 20;

} // namespace

void MapScreen::cancelOrders() {
    // Each chosen officer's CPlayerAI drops its orders, the one under way
    // and those queued, and any process they're going through ends
    // (0x5b80e0, 0x539fe0, 0x5b8150): sent as a command (0x481b20).
    for (Officer &o : _officers)
        if (o.chosen) {
            o.path.clear();
            o.attacking = -1;
            o.task = Officer::Task::kNone;
            o.taskProcess = nullptr;
            o.taskStep = 0;
        }
}

void MapScreen::pressVision() {
    // Off, choosing an enemy, showing its sight, and round (the button's
    // states, 0x51a600, sent as the player's Vision State, 0x5b6bc0).
    // Showing keeps the one watched before, if any (0x5b6bfc).
    _vision = (_vision + 1) % 3;
}

void MapScreen::cycleVision(bool back) {
    // The parts in the view (the grid's search of it, Visible and Active,
    // 0x5b6cfc) with a character's AI, one with an enemy's only of the
    // Enemy category (0x5b6d5c); of them the next after the one watched,
    // round to the first, or back the one before it, round to the last;
    // the first if it's none of them (0x5b6e1b, 0x5b6df3).
    // Shown; with none, the sight's off (0x5b6e94).
    const float halfW = float(shownW()) / 2.0f;
    const float halfH = float(shownH()) / 2.0f;
    const std::array<int, 4> area = areaCells(_cameraX - halfW, _cameraY - halfH, _cameraX + halfW, _cameraY + halfH);
    // Each as whom it watches, and its place in the grid.
    std::vector<std::pair<int, int>> found;
    const auto inArea = [&](int who) {
        const auto it = _gridPlaces.find(who);
        if (it == _gridPlaces.end())
            return false;
        const std::array<int, 4> &c = it->second.cells;
        return c[0] <= area[2] && c[2] >= area[0] && c[1] <= area[3] && c[3] >= area[1];
    };
    for (size_t i = 0; i < _enemies.size(); ++i) {
        const Enemy &e = _enemies[i];
        const MapPart &p = _map.parts[e.part];
        if (e.aiRemoved || !shown(e.part) || !inCategory(p.category.empty() ? "Enemy" : p.category, "Enemy"))
            continue;
        if (inArea(kEnemyInstigator - int(i)))
            found.emplace_back(int(i), kEnemyInstigator - int(i));
    }
    // The security cameras too, of whatever category.
    for (size_t i = 0; i < _cameras.size(); ++i)
        if (shown(_cameras[i].part) && inArea(kPartTarget - int(_cameras[i].part)))
            found.emplace_back(kWatchedCamera - int(i), kPartTarget - int(_cameras[i].part));
    std::stable_sort(found.begin(), found.end(),
                     [&](const auto &a, const auto &b) { return foundAt(a.second, area) < foundAt(b.second, area); });
    if (found.empty()) {
        _visionEnemy = -1;
        _vision = 0;
        return;
    }
    const auto at = std::find_if(found.begin(), found.end(), [&](const auto &f) { return f.first == _visionEnemy; });
    if (at == found.end())
        _visionEnemy = found.front().first;
    else if (back)
        _visionEnemy = at == found.begin() ? found.back().first : (at - 1)->first;
    else
        _visionEnemy = at + 1 == found.end() ? found.front().first : (at + 1)->first;
    _vision = 2;
}

void MapScreen::drawVision(Surface &view, int left, int top) const {
    // The program's CEntityAnimatedViewArea (0x5b6b00): on the enemy
    // watched, facing as it does (0x49d880), its Max Distance and Vision
    // Cone from its AI (0x435360), none in Inactive, Stun or Dead, whose
    // states answer no (0x401030). The cone's cut into segments, Angle
    // Per Segment (40) of them to a turn, one more than fit (0x49d088), each
    // a triangle from the enemy with blue added as a Trans Blue polygon's
    // (0x49d9d0, mode 2: 0x5429e4), each point's height on the view scaled
    // by the map's Y to X ratio (0x616fbc). Each ray stops at the
    // first edge it meets of the outlines of what's Visible, Active and
    // Collideable and Half or Full Height (the cone's search, 0x49d5a9;
    // their edges swept into its segments, 0x49cef0).
    // A camera's from its own Max Distance and Vision Arc, in radians as it
    // is (0x55a470), in any state.
    if (_vision != 2 || _visionEnemy == -1)
        return;
    struct Watcher {
        float x;
        float y;
        float angle;
        size_t part;
    } e{};
    float reach = 0.0f;
    float cone = 0.0f;
    if (const int camera = visionCamera(); camera >= 0) {
        if (size_t(camera) >= _cameras.size() || !shown(_cameras[size_t(camera)].part))
            return;
        const Camera &c = _cameras[size_t(camera)];
        const MapPart &p = _map.parts[c.part];
        e = {p.x, p.y, p.angle, c.part};
        reach = cameraReach(c);
        cone = cameraArc(c);
    } else {
        const Enemy &enemy = _enemies[size_t(_visionEnemy)];
        if (!enemy.alive() || !shown(enemy.part) || enemy.state == "Inactive" || enemy.state == "Stun")
            return;
        e = {enemy.x, enemy.y, enemy.angle, enemy.part};
        const TextObject *sight = sightOf(enemy);
        reach = sight ? float(sight->number("Max Distance").value_or(kSightDefault)) : kSightDefault;
        cone = (sight ? float(sight->number("Vision Cone").value_or(125.0)) : 125.0f) * kPi / 180.0f;
    }
    constexpr float kSegmentsPerTurn = 40.0f;
    constexpr float kYToX = 0.712766f;
    if (reach <= 0.0f || cone <= 0.0f)
        return;
    const int segments = int(cone * kSegmentsPerTurn / (2.0f * kPi)) + 1;
    // A ray from the enemy at `angle` (as Facing Angle: 0 left), as far as
    // it sees, on the view.
    const auto end = [&](float angle) {
        const float dx = -std::cos(angle) * reach;
        const float dy = std::sin(angle) * reach;
        float seen = 1.0f;
        // Where the ray meets an outline's edges, as a part of the ray.
        const auto cut = [&](const std::vector<std::pair<float, float>> &points, float px, float py) {
            const size_t n = points.size();
            for (size_t k = 0; k < n; ++k) {
                const float ax = points[k].first + px;
                const float ay = points[k].second + py;
                const float ex = points[(k + 1) % n].first + px - ax;
                const float ey = points[(k + 1) % n].second + py - ay;
                const float den = dx * ey - dy * ex;
                if (den == 0.0f)
                    continue;
                const float t = ((ax - e.x) * ey - (ay - e.y) * ex) / den;
                const float u = ((ax - e.x) * dy - (ay - e.y) * dx) / den;
                if (t >= 0.0f && t < seen && u >= 0.0f && u <= 1.0f)
                    seen = t;
            }
        };
        for (const Wall &w : _walls) {
            const PartState &state = _partStates[w.part];
            if ((!w.full && !w.half) || w.part == e.part || !state.visible || !state.active || state.deleted ||
                !state.collideable)
                continue;
            cut(w.points, 0.0f, 0.0f);
        }
        // The characters too, by their models' outlines where they stand,
        // the watcher left out (0x49d5ca): the search takes any part with
        // the flags, whatever it is. One lying stunned has its Collideable
        // put aside (0x5e0e9a).
        for (size_t i = 0; i < _enemies.size(); ++i) {
            const Enemy &other = _enemies[i];
            const MapPart &p = _map.parts[other.part];
            const PartState &state = _partStates[other.part];
            if (other.part == e.part || !shown(other.part) || !state.collideable || (!p.fullHeight && !p.halfHeight))
                continue;
            const std::vector<std::pair<float, float>> &outline = modelInfo(p.model).footprint;
            if (outline.size() >= 3)
                cut(outline, other.x, other.y);
        }
        // The officers as collideable and full height (inferred: their
        // parts' flags aren't traced).
        for (const Officer &o : _officers) {
            const std::vector<std::pair<float, float>> &outline = modelInfo(_team[o.member].bodyModel).footprint;
            if (o.present && o.stunned <= 0.0f && outline.size() >= 3)
                cut(outline, o.x, o.y);
        }
        return std::pair<float, float>{e.x + dx * seen - float(left), e.y + dy * seen * kYToX - float(top)};
    };
    // The fan as one outline, so where two triangles meet is tinted once
    // (inferred: the program fills each triangle, which may tint an edge
    // twice).
    std::vector<std::pair<float, float>> fan{{e.x - float(left), e.y - float(top)}};
    for (int i = 0; i <= segments; ++i)
        fan.push_back(end(e.angle - cone / 2.0f + cone * float(i) / float(segments)));
    addToPolygon(view, fan, 2);
}

void MapScreen::drawPause(Surface &screen, uint64_t now) {
    // The Pause Indicator's strip at Pause Pos, and "Pause Time Activated"
    // 20 right of it at TimeOffset Pos's height, both going brighter and
    // darker (0x5be085, 0x5be1c1).
    int x = 0;
    int y = 0;
    int offX = 0;
    int offY = 0;
    const TextObject *custom = _rules.object("Custom Rules");
    readPoint(custom, "Pause Pos", x, y);
    readPoint(custom, "TimeOffset Pos", offX, offY);
    const float brightness = pauseBrightness(now);
    blitBy(screen, _pauseIndicator.at(now), x, y, brightness);
    if (_pauseFont.loaded())
        _pauseFont.draw(screen, x + kPauseTextX, y + offY, kPauseText, 255, brightness);
}

} // namespace reluva::stawayteam
