// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/play/directors_cut.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <sstream>
#include <string>

namespace reluva::storm3d {

namespace {

// RTS_CFG.h's: a centre keeps last update's place unless it moved this far;
// the anchor's circle and the point it steers for on it.
constexpr float kPersistence = 24;                           // CENTER_OF_COMBAT_PERSISTENCE_CUTOFF
constexpr float kAnchorRadius = 4;                           // ANCHOR_RADIUS
constexpr float kPointAngle = std::numbers::pi_v<float> / 6; // ANCHOR_PURSUIT_POINT_ANGLE
// A stopped target is lapped round a square 2.3 times ANCHOR_RADIUS out.
constexpr float kSquare = 2.3f * kAnchorRadius;

float length(const gfx::Vec3 &v) {
    return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

gfx::Vec3 unit(const gfx::Vec3 &v) {
    const float l = length(v);
    return l > 1e-6f ? gfx::Vec3{v[0] / l, v[1] / l, v[2] / l} : gfx::Vec3{};
}

bool liveCraft(const std::vector<DirectorsCut::Fighter> &ships, int i) {
    return i >= 0 && size_t(i) < ships.size() && ships[size_t(i)].craft;
}

} // namespace

void DirectorsCut::update(std::vector<Fighter> &ships) {
    const int n = int(ships.size());
    // Out of their centres; the anchors and those done with a path keep their parts (0x422760).
    for (Fighter &f : ships) {
        f.centre = -1;
        if (f.part != kPathDone && f.part != kAnchor)
            f.part = kNone;
    }
    const std::vector<Centre> before = _centres;
    _centres.clear();
    // Each chain of who attacks whom walked to its end: a ship not
    // attacking a ship, a loop, or a centre already made, which takes it.
    for (int i = 0; i < n; ++i) {
        if (!ships[size_t(i)].craft || ships[size_t(i)].centre != -1 || !liveCraft(ships, ships[size_t(i)].target))
            continue;
        const int k = int(_centres.size());
        _centres.push_back({});
        int cur = i;
        for (int guard = 0; guard <= n; ++guard) {
            ships[size_t(cur)].centre = k;
            ++_centres[size_t(k)].count;
            const int t = ships[size_t(cur)].target;
            if (!liveCraft(ships, t) || ships[size_t(t)].centre == k) {
                _centres[size_t(k)].anchor = cur;
                break;
            }
            if (ships[size_t(t)].centre == -1) {
                cur = t;
                continue;
            }
            // Into the other centre, from the chain's start up to it.
            const int j = ships[size_t(t)].centre;
            for (int c = i, g = 0; c != t && g <= n; c = ships[size_t(c)].target, ++g) {
                ships[size_t(c)].centre = j;
                ++_centres[size_t(j)].count;
            }
            _centres.pop_back();
            break;
        }
    }
    // Each at its ships' mean, or last update's place if that's within 24 (0x422a40, 0x422960).
    for (size_t k = 0; k < _centres.size(); ++k) {
        gfx::Vec3 sum{};
        for (const Fighter &f : ships)
            if (f.centre == int(k))
                for (size_t a = 0; a < 3; ++a)
                    sum[a] += f.at[a];
        Centre &c = _centres[k];
        for (size_t a = 0; a < 3 && c.count > 0; ++a)
            c.at[a] = sum[a] / float(c.count);
        float nearest = kPersistence;
        for (const Centre &b : before) {
            const float d = length({b.at[0] - c.at[0], b.at[1] - c.at[1], b.at[2] - c.at[2]});
            if (d < nearest) {
                nearest = d;
                c.at = b.at;
            }
        }
    }
    // The anchor: last update's while it's still in the chain, else the
    // ship the walk from the chain's end stops at (0x422cd0).
    for (Centre &c : _centres) {
        if (c.anchor < 0)
            continue;
        int cur = c.anchor;
        int kept = -1;
        int stop = cur;
        for (int guard = 0; guard <= n; ++guard) {
            const Fighter &f = ships[size_t(cur)];
            if (f.part == kAnchor)
                kept = cur;
            stop = cur;
            if (f.part == kPathDone && liveCraft(ships, f.target))
                break;
            if (!liveCraft(ships, f.target) || f.target == c.anchor)
                break;
            cur = f.target;
        }
        c.anchor = kept >= 0 ? kept : stop;
        ships[size_t(c.anchor)].part = kAnchor4;
    }
    // Down each chain from the part it meets: 3, 2, 1, and over (0x422d90).
    for (int i = 0; i < n; ++i) {
        Fighter &f = ships[size_t(i)];
        if (!f.craft)
            continue;
        if (f.centre == -1) {
            f.part = kNone;
            continue;
        }
        std::vector<int> chain;
        int cur = i;
        int reached = -1;
        for (int guard = 0; guard <= n && liveCraft(ships, cur); ++guard) {
            const int p = ships[size_t(cur)].part;
            if (p >= kPursueSlow && p <= kAnchor5) {
                reached = cur;
                break;
            }
            if (std::find(chain.begin(), chain.end(), cur) != chain.end())
                break;
            chain.push_back(cur);
            cur = ships[size_t(cur)].target;
        }
        if (reached < 0)
            continue;
        int p = ships[size_t(reached)].part;
        if (p == kAnchor4)
            ships[size_t(reached)].part = kAnchor5;
        if (p == kAnchor5)
            p = kAnchor4;
        for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
            p = p - 1 == 0 ? kPath : p - 1;
            Fighter &g = ships[size_t(*it)];
            // A ship with no attack paths keeps 3 too: the original's
            // Enterprise and cruisers were 3 in a centre, filmed.
            g.part = p;
        }
    }
    for (Fighter &f : ships)
        if (f.part == kAnchor5 || f.part == kAnchor4)
            f.part = kAnchor;
}

DirectorsCut::Steer DirectorsCut::circle(const gfx::Vec3 &me, const gfx::Vec3 &centre, float radius, float throttle) {
    const float a = std::atan2(centre[2] - me[2], centre[0] - me[0]) + std::numbers::pi_v<float> - kPointAngle;
    const gfx::Vec3 q{centre[0] + radius * std::cos(a), centre[1], centre[2] + radius * std::sin(a)};
    // ANCHOR_PURSUIT_FORCE is 1: the way's length is the throttle's share.
    const gfx::Vec3 way = unit({q[0] - me[0], q[1] - me[1], q[2] - me[2]});
    return {way, std::clamp(length(way), 0.001f, 1.0f) * throttle};
}

DirectorsCut::Steer DirectorsCut::pursue(Pursuit &p, float throttle) {
    const gfx::Vec3 d{p.target[0] - p.me[0], p.target[1] - p.me[1], p.target[2] - p.me[2]};
    const float targetSpeed = length(p.targetVelocity);
    // A target near enough stopped is lapped round a square at its height
    // (0x42c130), the corner of the ship's own quarter, then the next once
    // inside the square going the right way.
    if (targetSpeed < 0.01f) {
        const float s = kSquare;
        const float rx = p.me[0] - p.target[0];
        const float rz = p.me[2] - p.target[2];
        const bool inside = std::abs(rx) < s && std::abs(rz) < s;
        const float vx = p.velocity[0];
        const float vz = p.velocity[2];
        float cx = 0;
        float cz = 0;
        if (rx < 0 && rz > 0) {
            cx = -s, cz = inside && vz < vx ? -s : s;
        } else if (rx < 0) {
            cx = inside && vz > -vx ? s : -s, cz = -s;
        } else if (rz <= 0) {
            cx = s, cz = inside && vz > vx ? s : -s;
        } else {
            cx = inside && -vx > vz ? -s : s, cz = s;
        }
        return circle(p.me, {p.target[0] + cx, p.target[1], p.target[2] + cz}, kAnchorRadius, throttle);
    }
    // Up or down a little, as the heights and the target's climb go.
    float oy = 0;
    if (d[1] > 0) {
        if (d[1] < 10 && p.targetVelocity[1] < 0)
            oy = -0.75f;
        else if (d[1] > 15 && p.me[1] < 90)
            oy = 0.75f;
    } else {
        if (d[1] > -10 && p.targetVelocity[1] > 0)
            oy = 0.75f;
        else if (d[1] < -15 && p.me[1] > 40)
            oy = -0.75f;
    }
    const gfx::Vec3 front{std::sin(p.heading), 0, std::cos(p.heading)};
    const gfx::Vec3 right{front[2], 0, -front[0]};
    const gfx::Vec3 tFront{std::sin(p.targetHeading), 0, std::cos(p.targetHeading)};
    const gfx::Vec3 tRight{tFront[2], 0, -tFront[0]};
    auto dot = [](const gfx::Vec3 &a, const gfx::Vec3 &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    gfx::Vec3 way{};
    if (dot(d, front) > 0) {
        // Ahead: straight at where it is, no lead.
        const gfx::Vec3 u = unit(d);
        way = unit({u[0], oy, u[2]});
        p.climbing = 0;
    } else {
        const float lx = -dot(d, tRight);
        const float lz = -dot(d, tFront);
        if (lz > 0) {
            // Behind me and I'm in front of it: away aside, out of its nose
            // cone of 45 degrees, and up then down by the latch.
            gfx::Vec3 h{};
            if (lz / std::hypot(lx, lz) <= 0.707f) {
                const float side = lx >= 0 ? 0.75f : -0.75f;
                h = {side * right[0], 0, side * right[2]};
            }
            if (p.climbing == 0 && p.me[1] > 90)
                p.climbing = 1;
            else if (p.climbing == 1 && p.me[1] < 50)
                p.climbing = 0;
            way = unit({h[0], p.climbing == 0 ? 1.0f : -1.0f, h[2]});
            for (float &w : way)
                w *= 0.75f;
        } else {
            // Behind me, I'm behind it or level: turned to it.
            p.climbing = 0;
            const float a = dot(d, right);
            bool toRight = false;
            if ((a > 0 && lx < 0) || (a == 0 && lx > 0))
                toRight = true;
            else if (a < 0 && lx > 0)
                toRight = false;
            else
                toRight = d[1] >= 0;
            const float side = toRight ? 0.75f : -0.75f;
            way = unit({side * right[0], oy, side * right[2]});
        }
    }
    return {way, std::clamp(length(way), 0.001f, 1.0f) * throttle};
}

gfx::Vec3 DirectorsCut::pathPoint(const gfx::Vec3 &target, float targetHeading, const gfx::Vec3 &step) {
    const gfx::Vec3 front{std::sin(targetHeading), 0, std::cos(targetHeading)};
    const gfx::Vec3 right{front[2], 0, -front[0]};
    // up = right x front: straight up for a level front.
    return {target[0] + step[0] * right[0] + step[2] * front[0], target[1] + step[1],
            target[2] + step[0] * right[2] + step[2] * front[2]};
}

std::vector<gfx::Vec3> DirectorsCut::parsePath(std::string_view text) {
    std::istringstream in{std::string(text)};
    int count = 0;
    std::vector<gfx::Vec3> steps;
    if (!(in >> count) || count <= 0)
        return steps;
    for (int i = 0; i < count; ++i) {
        gfx::Vec3 v{};
        if (!(in >> v[0] >> v[1] >> v[2]))
            return {};
        steps.push_back(v);
    }
    return steps;
}

} // namespace reluva::storm3d
