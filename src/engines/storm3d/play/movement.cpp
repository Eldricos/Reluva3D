// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/play/movement.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <queue>
#include <numbers>
#include <utility>

namespace reluva::storm3d {

namespace {

// Fitted to a construction ship's two flights in the original (docs:
// movement.md): it brakes as if at 14 units a second, every second; it's there within 8
// of the point and past a point on its way within 35; its way round an
// obstacle turns 1.4 times their radii together from its middle.
constexpr double kBraking = 14;
constexpr float kArrived = 8;
constexpr float kPassed = 35;
constexpr float kRoundOut = 1.4f;
// Under way it turns at three times how far it's off, at most 1.05 radians a
// second, and comes to that rate over 0.15 seconds: fitted within 1.2
// degrees to a construction ship's turns of 31 and 81 degrees, filmed a
// frame at a time in the original (docs: movement.md).
constexpr float kTurnGain = 3;
constexpr float kMostTurn = 1.05f;
constexpr float kTurnLag = 0.15f;

float wrapAngle(float a) {
    const auto pi = std::numbers::pi_v<float>;
    while (a > pi)
        a -= 2 * pi;
    while (a < -pi)
        a += 2 * pi;
    return a;
}

// Turns `ship` towards `off` radians from its heading, under way.
void turnUnderWay(Movement::Ship &ship, float off, float seconds) {
    const float want = std::clamp(kTurnGain * off, -kMostTurn, kMostTurn);
    ship.turning += (want - ship.turning) * std::min(1.0f, seconds / kTurnLag);
    ship.heading = wrapAngle(ship.heading + ship.turning * seconds);
}

} // namespace

Movement::Physics Movement::physicsOf(const Odf &unit, const Odf::Loader &loader) {
    Physics p;
    const std::string file = unit.string("physicsFile");
    Odf physics;
    if (file.empty() || physics.load(file, loader))
        return p;
    p.topSpeed = float(physics.number("warpSpeed", p.topSpeed));
    p.cornerSpeed = float(physics.number("impulseSpeed", p.cornerSpeed));
    p.turnRate = float(physics.number("yawRotationRate", p.turnRate));
    p.warpFrom = float(physics.number("tooCloseForWarp", p.warpFrom));
    p.turnFrom = float(physics.number("tooCloseToTurn", p.turnFrom));
    Odf fast;
    if (!fast.load("fastphys.odf", loader) && fast.number("frontBackInertia") > 0)
        p.response = float(fast.number("impulseSpeed", 20) / fast.number("frontBackInertia"));
    return p;
}

gfx::Vec3 Movement::wanted(const Ship &ship) {
    if (!ship.goal)
        return {};
    const gfx::Vec3 &next = ship.route.empty() ? *ship.goal : ship.route.front();
    gfx::Vec3 d{next[0] - ship.at[0], next[1] - ship.at[1], next[2] - ship.at[2]};
    const float length = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (length < 1e-3f)
        return {};
    for (float &c : d)
        c /= length;
    return d;
}

namespace {

float dot(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// When two moving apart by `gap` and closing at `closing` are nearest, and
// the square of how near.
std::pair<float, float> closest(const gfx::Vec3 &gap, const gfx::Vec3 &closing) {
    const float speed = dot(closing, closing);
    const float t = speed > 1e-6f ? -dot(gap, closing) / speed : 0;
    const gfx::Vec3 then{gap[0] + closing[0] * t, gap[1] + closing[1] * t, gap[2] + closing[2] * t};
    return {t, dot(then, then)};
}

} // namespace

gfx::Vec3 Movement::avoid(Ship &ship, const gfx::Vec3 &middle, float radius, int avoidanceClass, const gfx::Vec3 &want,
                          const std::vector<Neighbour> &others) {
    // The program's own numbers, in its debug dialog's variables rather
    // than a file (0x5e9808 on): RTS_CFG.h's Y_REPULSION and
    // OLD_AVOIDANCE_FORCE_WEIGHT are never read.
    constexpr float kLookAhead = 4;
    constexpr float kScore = 100;
    constexpr float kKeep = 50;
    constexpr float kPad = 1.1f;
    constexpr float kStill = 2;
    constexpr float kBlocked = 0.75f;
    const float length = std::sqrt(dot(want, want));
    if (length < 1e-6f) {
        ship.avoiding = want;
        return want;
    }
    const gfx::Vec3 d{want[0] / length, want[1] / length, want[2] / length};
    const float speed = std::abs(ship.speed);
    const float reach = speed * kLookAhead;
    const gfx::Vec3 velocity{d[0] * speed, d[1] * speed, d[2] * speed};
    std::vector<const Neighbour *> kept;
    for (const Neighbour &n : others) {
        // A smaller class's ship gives way, unless it's nearly still.
        if (n.avoidanceClass < avoidanceClass && n.speed > 1)
            continue;
        const gfx::Vec3 gap{n.middle[0] - middle[0], n.middle[1] - middle[1], n.middle[2] - middle[2]};
        if (std::sqrt(dot(gap, gap)) - radius - n.radius > reach)
            continue;
        const gfx::Vec3 closing{n.velocity[0] - velocity[0], n.velocity[1] - velocity[1], n.velocity[2] - velocity[2]};
        const float t = closest(gap, closing).first;
        if (t > 0 && t <= kLookAhead)
            kept.push_back(&n);
    }
    if (kept.empty()) {
        ship.avoiding = d;
        return d;
    }
    // The ten ways: yawed about the upright, pitched in its own upright
    // plane.
    auto yawed = [&d](float degrees) {
        const float a = degrees * std::numbers::pi_v<float> / 180;
        return gfx::Vec3{d[0] * std::cos(a) + d[2] * std::sin(a), d[1], -d[0] * std::sin(a) + d[2] * std::cos(a)};
    };
    auto pitched = [&d](float degrees) {
        const float a = degrees * std::numbers::pi_v<float> / 180;
        const float flat = std::hypot(d[0], d[2]);
        const float up = std::atan2(d[1], flat) + a;
        const float sx = flat > 1e-6f ? d[0] / flat : 0;
        const float sz = flat > 1e-6f ? d[2] / flat : 1;
        return gfx::Vec3{sx * std::cos(up), std::sin(up), sz * std::cos(up)};
    };
    const std::array<gfx::Vec3, 10> ways = {
        d,           yawed(-15),  yawed(15), yawed(-30),
        yawed(30),   yawed(-60),  yawed(60), gfx::Vec3{std::sin(ship.heading), 0, std::cos(ship.heading)},
        pitched(15), pitched(-15)};
    std::array<float, 10> scores{};
    for (size_t k = 0; k < ways.size(); ++k)
        scores[k] = kScore * dot(ways[k], d);
    for (const Neighbour *n : kept) {
        const gfx::Vec3 gap{n->middle[0] - middle[0], n->middle[1] - middle[1], n->middle[2] - middle[2]};
        const float clear = kPad * (radius + n->radius);
        const float weight = n->speed < 1 ? kStill : 1;
        for (size_t k = 0; k < ways.size(); ++k) {
            const float pace = std::max(speed, 10.0f);
            const gfx::Vec3 closing{n->velocity[0] - ways[k][0] * pace, n->velocity[1] - ways[k][1] * pace,
                                    n->velocity[2] - ways[k][2] * pace};
            const auto [t, miss] = closest(gap, closing);
            if (t >= 0 && miss < clear * clear)
                scores[k] -= kScore * weight * clear * clear / std::max(miss, 1e-3f);
        }
        // No climbing or diving past a station (0x423dc0).
        if (n->station)
            scores[8] = scores[9] = -100000;
    }
    // Some way kept to last frame's choice.
    const float last = std::sqrt(dot(ship.avoiding, ship.avoiding));
    size_t best = 0;
    for (size_t k = 0; k < ways.size(); ++k) {
        if (last > 1e-6f)
            scores[k] += kKeep * std::max(0.0f, dot(ways[k], ship.avoiding) / last);
        if (scores[k] > scores[best])
            best = k;
    }
    const float throttle = scores[best] < 0 ? kBlocked : 1;
    ship.avoiding = {ways[best][0] * throttle, ways[best][1] * throttle, ways[best][2] * throttle};
    return ship.avoiding;
}

float Movement::climb(float height, float rise) {
    // The original drops the steering's upward part above the ceiling and
    // its downward part below the floor, rather than holding the ship.
    if ((height > kCeiling && rise > 0) || (height < kFloor && rise < 0))
        rise = 0;
    return height + rise;
}

std::vector<gfx::Vec3> Movement::routeAround(const gfx::Vec3 &from, const gfx::Vec3 &to,
                                             const std::vector<Obstacle> &obstacles, float radius) {
    // Past the first obstacle in the way, then on from there past the next,
    // each once.
    std::vector<gfx::Vec3> route;
    std::vector<bool> passed(obstacles.size(), false);
    gfx::Vec3 at = from;
    for (size_t turn = 0; turn < obstacles.size(); ++turn) {
        const float dx = to[0] - at[0];
        const float dz = to[2] - at[2];
        const float length = std::hypot(dx, dz);
        if (length < 1e-3f)
            break;
        const float ux = dx / length;
        const float uz = dz / length;
        size_t nearest = obstacles.size();
        float nearestAlong = 0;
        float side = 0;
        for (size_t i = 0; i < obstacles.size(); ++i) {
            const Obstacle &o = obstacles[i];
            const float ox = o.middle[0] - at[0];
            const float oz = o.middle[2] - at[2];
            const float along = ox * ux + oz * uz;
            const float across = ox * uz - oz * ux; // > 0: the obstacle is to the right of the way
            if (passed[i] || along <= 0 || along >= length || std::abs(across) >= o.radius + radius)
                continue;
            if (nearest == obstacles.size() || along < nearestAlong) {
                nearest = i;
                nearestAlong = along;
                side = across;
            }
        }
        if (nearest == obstacles.size())
            break;
        // Out from it square to the way, on the side away from it.
        const Obstacle &o = obstacles[nearest];
        const float out = (o.radius + radius) * kRoundOut;
        const float nx = side >= 0 ? -uz : uz;
        const float nz = side >= 0 ? ux : -ux;
        at = gfx::Vec3{o.middle[0] + nx * out, from[1], o.middle[2] + nz * out};
        route.push_back(at);
        passed[nearest] = true;
    }
    return route;
}

void Movement::step(Ship &ship, const Physics &physics, double seconds, const gfx::Vec3 *steer) {
    if (ship.waiting > 0) {
        ship.waiting = std::max(0.0f, ship.waiting - float(seconds));
        return;
    }
    double want = 0;
    while (ship.goal && !ship.route.empty() &&
           std::hypot(ship.route.front()[0] - ship.at[0], ship.route.front()[2] - ship.at[2]) < kPassed)
        ship.route.erase(ship.route.begin());
    if (ship.goal) {
        const gfx::Vec3 &next = ship.route.empty() ? *ship.goal : ship.route.front();
        const float dx = next[0] - ship.at[0];
        const float dz = next[2] - ship.at[2];
        // It brakes for the end of its way, not for the points on it.
        float left = std::hypot(dx, dz);
        if (!ship.route.empty())
            left = std::max(left, physics.topSpeed * physics.topSpeed / float(2 * kBraking));
        const float off = wrapAngle(std::atan2(dx, dz) - ship.heading);
        // Off a dock it turns in place at yawRotationRate, the docking
        // rotation, before it sets off (inferred: it gives a freighter's
        // rounds the original's 44 seconds).
        constexpr float kSquare = 0.05f;
        if (ship.undocking && std::abs(off) > kSquare) {
            const float most = float(physics.turnRate * seconds);
            ship.heading = wrapAngle(ship.heading + std::clamp(off, -most, most));
            ship.turning = 0;
            ship.speed = 0;
            return;
        }
        ship.undocking = false;
        if (left < kArrived) {
            ship.goal.reset();
        } else if (ship.route.empty() && left < physics.turnFrom) {
            // Within tooCloseToTurn of its end it no longer turns, but
            // brakes for it along its heading; it never backs:
            // maxReverseSpeed is only how hard it brakes (0x42cbdb, 0x456b6b).
            ship.turning = 0;
            const float along = dx * std::sin(ship.heading) + dz * std::cos(ship.heading);
            if (along < kArrived)
                ship.goal.reset();
            else
                want = std::min(double(physics.topSpeed), std::sqrt(2 * kBraking * along));
            if (left < physics.warpFrom)
                want = std::min(want, double(physics.cornerSpeed));
        } else {
            // Steered round others, the way avoid() chose, at its share of
            // the speed.
            float aim = off;
            double share = 1;
            if (steer && std::hypot((*steer)[0], (*steer)[2]) > 1e-6f) {
                aim = wrapAngle(std::atan2((*steer)[0], (*steer)[2]) - ship.heading);
                share = std::min(1.0, std::sqrt(double((*steer)[0]) * (*steer)[0] + double((*steer)[1]) * (*steer)[1] +
                                                double((*steer)[2]) * (*steer)[2]));
            }
            turnUnderWay(ship, aim, float(seconds));
            want = std::min(double(physics.topSpeed), std::sqrt(2 * kBraking * left)) * share;
            // Warp, its top speed, only past tooCloseForWarp of its goal and
            // headed within 45 degrees of its way: the program's
            // headingCloseEnoughForWarp is passed over (0x42caa0).
            constexpr float kWarpCone = std::numbers::pi_v<float> / 4;
            if (std::abs(off) > kWarpCone || (ship.route.empty() && left < physics.warpFrom))
                want = std::min(want, double(physics.cornerSpeed));
        }
    }
    // A cap lasts the way it was set for.
    if (!ship.goal) {
        ship.most = 0;
        ship.turning = 0;
    }
    if (ship.most > 0)
        want = std::min(want, double(ship.most));
    // Stopped, it turns to face what it's fighting.
    if (!ship.goal && ship.facing) {
        const float off =
            wrapAngle(std::atan2((*ship.facing)[0] - ship.at[0], (*ship.facing)[2] - ship.at[2]) - ship.heading);
        const float most = float(physics.turnRate * seconds);
        ship.heading = wrapAngle(ship.heading + std::clamp(off, -most, most));
    }
    ship.speed += float((want - ship.speed) * std::min(1.0, double(physics.response) * seconds));
    ship.at[0] += float(std::sin(ship.heading) * ship.speed * seconds);
    ship.at[2] += float(std::cos(ship.heading) * ship.speed * seconds);
}

Movement::Terrain Movement::Terrain::over(float x0, float z0, float x1, float z1) {
    // The planner's quadtree covers the map and 500 past each edge (0x408d38).
    constexpr float kMargin = 500;
    Terrain t;
    t.x0 = x0 - kMargin;
    t.z0 = z0 - kMargin;
    t.across = std::max(1, int(std::ceil((x1 - x0 + 2 * kMargin) / kCell)));
    t.down = std::max(1, int(std::ceil((z1 - z0 + 2 * kMargin) / kCell)));
    t.cost.assign(size_t(t.across) * size_t(t.down), kDefault);
    // Past the map's own edges, off the map.
    for (int z = 0; z < t.down; ++z)
        for (int x = 0; x < t.across; ++x) {
            const float cx = t.x0 + (float(x) + 0.5f) * kCell;
            const float cz = t.z0 + (float(z) + 0.5f) * kCell;
            if (cx < x0 || cx > x1 || cz < z0 || cz > z1)
                t.cost[size_t(z) * size_t(t.across) + size_t(x)] = kOffMap;
        }
    return t;
}

void Movement::Terrain::mark(const gfx::Vec3 &middle, float half, int price) {
    const int xa = std::max(0, int(std::floor((middle[0] - half - x0) / kCell)));
    const int xb = std::min(across - 1, int(std::floor((middle[0] + half - x0) / kCell)));
    const int za = std::max(0, int(std::floor((middle[2] - half - z0) / kCell)));
    const int zb = std::min(down - 1, int(std::floor((middle[2] + half - z0) / kCell)));
    for (int z = za; z <= zb; ++z)
        for (int x = xa; x <= xb; ++x) {
            int &c = cost[size_t(z) * size_t(across) + size_t(x)];
            if (c == kImpassable)
                continue;
            c = price == kImpassable ? kImpassable : std::max(c, price);
        }
}

int Movement::Terrain::at(float x, float z) const {
    const int cx = int(std::floor((x - x0) / kCell));
    const int cz = int(std::floor((z - z0) / kCell));
    if (cx < 0 || cz < 0 || cx >= across || cz >= down)
        return kOffMap;
    return cost[size_t(cz) * size_t(across) + size_t(cx)];
}

std::optional<std::vector<gfx::Vec3>> Movement::plan(const Terrain &terrain, const gfx::Vec3 &from, const gfx::Vec3 &to,
                                                     const std::vector<Link> &links, std::optional<size_t> *through) {
    if (through)
        through->reset();
    if (terrain.cost.empty())
        return std::vector<gfx::Vec3>{to};
    const float cell = Terrain::kCell;
    auto cellOf = [&](const gfx::Vec3 &p) {
        const int x = std::clamp(int(std::floor((p[0] - terrain.x0) / cell)), 0, terrain.across - 1);
        const int z = std::clamp(int(std::floor((p[2] - terrain.z0) / cell)), 0, terrain.down - 1);
        return z * terrain.across + x;
    };
    // A dear part only costs more: nothing in the search compares a cost
    // with CANNOT_PATH_INTO_COST, which the program only stores (0x408d2d).
    // An impassable part or one off the map is shut: the program's graph
    // links it out to its neighbours, but nothing open into it, so a ship
    // in one works its way out through others and none goes in.
    auto shut = [&](int c) {
        const int v = terrain.cost[size_t(c)];
        return v == Terrain::kImpassable || v >= Terrain::kOffMap;
    };
    auto weight = [&](int c) { return shut(c) ? double(Terrain::kOffMap) : double(terrain.cost[size_t(c)]); };
    auto middleOf = [&](int c) {
        return gfx::Vec3{terrain.x0 + (float(c % terrain.across) + 0.5f) * cell, from[1],
                         terrain.z0 + (float(c / terrain.across) + 0.5f) * cell};
    };
    // The cost of the straight line between two points, by the cells it
    // crosses, a step a quarter cell; infinite back into a shut one once
    // it's out.
    auto lineCost = [&](const gfx::Vec3 &a, const gfx::Vec3 &b) {
        const float length = std::hypot(b[0] - a[0], b[2] - a[2]);
        const int steps = std::max(1, int(std::ceil(length / (cell / 4))));
        bool out = !shut(cellOf(a));
        double sum = 0;
        for (int k = 0; k < steps; ++k) {
            const float t = (float(k) + 0.5f) / float(steps);
            const gfx::Vec3 p{a[0] + (b[0] - a[0]) * t, a[1], a[2] + (b[2] - a[2]) * t};
            const int c = cellOf(p);
            if (shut(c) && out)
                return std::numeric_limits<double>::infinity();
            out = out || !shut(c);
            sum += double(length) / steps * weight(c) / Terrain::kDefault;
        }
        return sum;
    };
    const int start = cellOf(from);
    const int goal = cellOf(to);
    auto flat = [](const gfx::Vec3 &a, const gfx::Vec3 &b) { return double(std::hypot(b[0] - a[0], b[2] - a[2])); };
    // The least a way from a point could cost: straight there, or straight
    // to a link and on straight from its far end.
    auto least = [&](const gfx::Vec3 &p) {
        double most = flat(p, to);
        for (const Link &l : links)
            most = std::min(most, flat(p, l.in) + kLinkCost + flat(l.out, to));
        return most;
    };
    // Clear all the way, and no link shorter: straight there.
    const double straight = flat(from, to);
    if (std::isfinite(lineCost(from, to)) && lineCost(from, to) <= straight + 1e-3 && least(from) >= straight - 1e-3)
        return std::vector<gfx::Vec3>{to};
    std::vector<std::pair<int, int>> linkCells; // in, out
    for (const Link &l : links)
        linkCells.emplace_back(cellOf(l.in), cellOf(l.out));
    // A* over the cells, eight ways and through the links, the least a
    // way could cost its guess.
    const size_t n = terrain.cost.size();
    std::vector<double> best(n, std::numeric_limits<double>::infinity());
    std::vector<int> cameFrom(n, -1);
    std::vector<int> byLink(n, -1); // the link a cell's best way came through, if any
    using Entry = std::pair<double, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    auto guess = [&](int c) { return least(middleOf(c)); };
    best[size_t(start)] = 0;
    open.push({guess(start), start});
    bool reached = false;
    while (!open.empty()) {
        const auto [f, c] = open.top();
        open.pop();
        if (f - guess(c) > best[size_t(c)] + 1e-6)
            continue;
        if (c == goal) {
            reached = true;
            break;
        }
        const int cx = c % terrain.across;
        const int cz = c / terrain.across;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx) {
                if (!dx && !dz)
                    continue;
                const int nx = cx + dx;
                const int nz = cz + dz;
                if (nx < 0 || nz < 0 || nx >= terrain.across || nz >= terrain.down)
                    continue;
                const int next = nz * terrain.across + nx;
                if (shut(next) && !shut(c))
                    continue;
                // Its length times the two cells' mean cost: a link from a
                // plain cell into a 2000 nebula's weighs 50 x 1050 in the
                // program's graph.
                const double step = (dx && dz ? std::numbers::sqrt2 : 1.0) * cell * (weight(c) + weight(next)) / 2.0 /
                                    Terrain::kDefault;
                if (best[size_t(c)] + step < best[size_t(next)]) {
                    best[size_t(next)] = best[size_t(c)] + step;
                    cameFrom[size_t(next)] = c;
                    byLink[size_t(next)] = -1;
                    open.push({best[size_t(next)] + guess(next), next});
                }
            }
        for (size_t l = 0; l < linkCells.size(); ++l) {
            const auto [in, out] = linkCells[l];
            if (in != c || shut(out) || best[size_t(c)] + kLinkCost >= best[size_t(out)])
                continue;
            best[size_t(out)] = best[size_t(c)] + kLinkCost;
            cameFrom[size_t(out)] = c;
            byLink[size_t(out)] = int(l);
            open.push({best[size_t(out)] + guess(out), out});
        }
    }
    // No way there: an impassable destination fails at once (0x40a30c),
    // and a search that runs out of cells (0x4083c0) fails too; the ship
    // is then stopped (0x42c6dc).
    if (!reached)
        return std::nullopt;
    std::vector<int> cells;
    for (int c = goal; c != -1 && c != start; c = cameFrom[size_t(c)])
        cells.push_back(c);
    std::reverse(cells.begin(), cells.end());
    // As far as the first link's mouth, if it takes one: the rest is
    // planned again from the far side.
    std::vector<gfx::Vec3> points;
    int taken = -1;
    for (int c : cells) {
        if (byLink[size_t(c)] >= 0) {
            taken = byLink[size_t(c)];
            break;
        }
        points.push_back(middleOf(c));
    }
    if (taken >= 0) {
        if (through)
            *through = size_t(taken);
        points.push_back(links[size_t(taken)].in);
    } else if (!points.empty()) {
        points.back() = to;
    } else {
        points.push_back(to);
    }
    // Rubber banding: from each point, on to the furthest the straight line
    // reaches for no more than the way there costs.
    std::vector<gfx::Vec3> way;
    gfx::Vec3 at = from;
    size_t i = 0;
    while (i < points.size()) {
        size_t far = i;
        double along = 0;
        gfx::Vec3 prev = at;
        for (size_t j = i; j < points.size(); ++j) {
            along += lineCost(prev, points[j]);
            prev = points[j];
            const double straight = lineCost(at, points[j]);
            if (!std::isfinite(straight))
                break;
            if (straight <= along + 1e-3)
                far = j;
        }
        way.push_back(points[far]);
        at = points[far];
        i = far + 1;
    }
    return way;
}

} // namespace reluva::storm3d
