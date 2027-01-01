// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/play/movement.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace reluva::storm3d {

namespace {

// Fitted to a construction ship's two flights in the original (docs:
// movement.md): it brakes as if at 14 units a second, every second; it's there within 8
// of the point; its way round an obstacle turns 1.4 times their radii
// together from its middle.
constexpr double kBraking = 14;
constexpr float kArrived = 8;
constexpr float kRoundOut = 1.4f;
// Under way it turns at three times how far it's off, at most 1.05 radians a
// second, and comes to that rate over 0.15 seconds: fitted within 1.2
// degrees to a construction ship's turns of 31 and 81 degrees, filmed a
// frame at a time in the original (docs: movement.md).
float wrapAngle(float a) {
    const auto pi = std::numbers::pi_v<float>;
    while (a > pi)
        a -= 2 * pi;
    while (a < -pi)
        a += 2 * pi;
    return a;
}

// Turns `ship` towards `off` radians from its heading, under way, by
// banking: its command, the radians it's off less what it's already
// turning, held to ±1, drives its bank as a spring, its turn the bank's
// share of maxRoll at `top` (0x455e90, 0x456ac2, 0x45706f). The spring's
// 25 and its damping's 10 are as the program held them, their source not
// found. With the Game settings' box 0x594 unticked (0x5ef760) the
// program takes its sideways slide in place of its turn; Reluva's ships
// don't slide.
void turnUnderWay(Movement::Ship &ship, const Movement::Physics::Bank &bank, float off, float seconds) {
    constexpr float kSpring = 25;
    constexpr float kDamping = 10;
    // The share of its command's bank it reaches at its speed, from
    // `still` stopped to a half at `half` (0x456a50).
    const float lift = 1 / (1 - bank.still);
    const float per = (2 - lift) / bank.half;
    auto reach = [&](float speed) { return 1 - 1 / (std::abs(speed) * per + lift); };
    const float gain = kSpring * bank.most / reach(bank.corner);
    const float command = std::clamp(bank.angle * off - bank.rate * ship.turning, -1.0f, 1.0f);
    ship.banking += (gain * reach(ship.speed) * command - kDamping * ship.banking - kSpring * ship.bank) * seconds;
    ship.bank += ship.banking * seconds;
    ship.turning = bank.top / bank.most * ship.bank;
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
    p.lead = float(physics.number("pathLeadDistance", p.lead));
    p.borg = physics.number("borgPhysics", 0) != 0;
    auto bankOf = [](const Odf &file, Physics::Bank b) {
        const auto pi = std::numbers::pi;
        b.corner = float(file.number("impulseSpeed", b.corner));
        b.most = float(file.number("maxRoll", b.most * 180 / pi) * pi / 180);
        if (const double radius = file.number("turnRadius", 0); radius > 0)
            b.top = float(b.corner / radius);
        b.still = float(file.number("velocCoeffStill", b.still));
        b.half = float(file.number("velocWhenCoeffHalf", b.half / b.corner) * b.corner);
        b.angle = float(file.number("sy_yawAngleCoeff", b.angle));
        b.rate = float(file.number("sy_yawVelocCoeff", b.rate));
        return b;
    };
    Odf fast;
    if (!fast.load("fastphys.odf", loader)) {
        if (fast.number("frontBackInertia") > 0)
            p.response = float(fast.number("impulseSpeed", 20) / fast.number("frontBackInertia"));
        p.spring = float(fast.number("braccelControlStiffness", p.spring));
        p.drive = float(fast.number("impulseSpeed", p.drive));
        p.reverse = float(fast.number("maxReverseSpeed", p.reverse));
        p.bank = bankOf(fast, p.bank);
    }
    p.ownBank = bankOf(physics, p.bank);
    return p;
}

gfx::Vec3 Movement::wanted(const Ship &ship, const gfx::Vec3 &lift) {
    if (!ship.goal)
        return {};
    // From the middle, as the program steers (0x42d1b0, its +0x12c): a Borg
    // battleship, its middle 0.504 over its place, sinks towards the plane
    // its way's points are on, and its place under it, as the program's
    // did in A Line in the Sand.
    const gfx::Vec3 &next = ship.route.empty() ? *ship.goal : ship.route.front();
    gfx::Vec3 d{next[0] - ship.at[0] - lift[0], next[1] - ship.at[1] - lift[1], next[2] - ship.at[2] - lift[2]};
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
    ship.rounding = false;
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
    ship.rounding = true;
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

void Movement::step(Ship &ship, const Physics &physics, double seconds, const gfx::Vec3 *steer, const gfx::Vec3 &lift) {
    // Its owner slides it out of its dock.
    if (ship.undocking) {
        ship.speed = 0;
        ship.turning = ship.bank = ship.banking = 0;
        return;
    }
    if (ship.waiting > 0) {
        ship.waiting = std::max(0.0f, ship.waiting - float(seconds));
        return;
    }
    double want = 0;
    // It steers for a point on its way, moved on along it 10 at a time,
    // round its corners too, while within pathLeadDistance of it
    // (0x42c835 to 0x42c9be): the way's first point is that point. So a
    // big ship doesn't circle a corner it can't turn tightly enough to
    // touch, and none cuts across what its way goes round.
    constexpr float kStepOn = 10;
    // Within 400 of its end, from its middle through the air, it leaves its
    // way and flies straight at it (0x4277b1, 0x5e997c, set at 0x4246ef).
    constexpr float kStraight = 400;
    if (ship.goal && !ship.route.empty()) {
        const gfx::Vec3 &end = *ship.goal;
        if (std::hypot(end[0] - ship.at[0] - lift[0], end[1] - ship.at[1] - lift[1], end[2] - ship.at[2] - lift[2]) <=
            kStraight)
            ship.route.clear();
    }
    while (ship.goal && !ship.route.empty() &&
           std::hypot(ship.route.front()[0] - ship.at[0], ship.route.front()[2] - ship.at[2]) < physics.lead) {
        float step = kStepOn;
        while (step > 0 && !ship.route.empty()) {
            gfx::Vec3 &point = ship.route.front();
            const gfx::Vec3 &next = ship.route.size() > 1 ? ship.route[1] : *ship.goal;
            const float d = std::hypot(next[0] - point[0], next[2] - point[2]);
            if (d > step) {
                point[0] += (next[0] - point[0]) / d * step;
                point[2] += (next[2] - point[2]) / d * step;
                break;
            }
            step -= d;
            ship.route.erase(ship.route.begin());
        }
    }
    if (ship.goal) {
        const gfx::Vec3 &next = ship.route.empty() ? *ship.goal : ship.route.front();
        // From its sphere's middle, through the air, as the program
        // measures what's left (0x42cb94): so a Cardassian destroyer out of
        // its yard in Call to Power, its middle 5 ahead, ran on round its
        // point into the next cell.
        const float dx = next[0] - ship.at[0] - lift[0];
        const float dy = next[1] - ship.at[1] - lift[1];
        const float dz = next[2] - ship.at[2] - lift[2];
        // It brakes for the end of its way, not for the points on it.
        float left = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (!ship.route.empty())
            left = std::max(left, physics.topSpeed * physics.topSpeed / float(2 * kBraking));
        const float off = wrapAngle(std::atan2(dx, dz) - ship.heading);
        if (left < kArrived) {
            ship.goal.reset();
        } else if (ship.route.empty() && left < physics.turnFrom) {
            // Within tooCloseToTurn of its end it no longer turns, but is
            // pushed by a spring on its middle, critically damped, its push
            // turned to the throttle that gives it and held to the most it
            // may be (0x42ccb4). A ship by borgPhysics is pushed whichever way
            // it faces (0x42cea6); here in the plane only, its height its
            // climb's. Any other along its heading alone (0x42d157, 0x462090),
            // and it never backs (0x456b6b).
            ship.turning = ship.bank = ship.banking = 0;
            const float damping = 2 * std::sqrt(physics.spring);
            const float push = physics.response * physics.drive;
            // The push a throttle gives, the drag its speed takes off
            // (0x456e3e), and the throttle for a push wanted.
            auto throttle = [&](float a, float v) { return (a + physics.response * v) / push; };
            const float s = std::sin(ship.heading);
            const float c = std::cos(ship.heading);
            if (physics.borg) {
                if (!ship.sliding)
                    ship.slide = {s * ship.speed, 0, c * ship.speed};
                ship.sliding = true;
                gfx::Vec3 &v = ship.slide;
                float tx = throttle(physics.spring * dx - damping * v[0], v[0]);
                float tz = throttle(physics.spring * dz - damping * v[2], v[2]);
                const float most = tx * v[0] + tz * v[2] <= 0 ? physics.reverse : 1;
                if (const float t = std::hypot(tx, tz); t > most)
                    tx *= most / t, tz *= most / t;
                v[0] += float((push * tx - physics.response * v[0]) * seconds);
                v[2] += float((push * tz - physics.response * v[2]) * seconds);
                ship.at[0] += float(v[0] * seconds);
                ship.at[2] += float(v[2] * seconds);
                ship.speed = s * v[0] + c * v[2];
                return;
            }
            const float along = dx * s + dz * c;
            if (along < kArrived) {
                ship.goal.reset();
            } else {
                const float t = std::clamp(throttle(physics.spring * along - damping * ship.speed, ship.speed),
                                           -physics.reverse, 1.0f);
                ship.speed = std::max(0.0f, float(ship.speed + (push * t - physics.response * ship.speed) * seconds));
                if (ship.most > 0)
                    ship.speed = std::min(ship.speed, ship.most);
                ship.at[0] += float(s * ship.speed * seconds);
                ship.at[2] += float(c * ship.speed * seconds);
                return;
            }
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
            turnUnderWay(ship, physics.own ? physics.ownBank : physics.bank, aim, float(seconds));
            // Round others, at the share of its top speed the way chosen
            // gives: that way's length is the program's speed, which drops
            // the braking for its end that the way to it carries (0x42dd10).
            // In Call to Power a destroyer out of its yard, going round
            // two at its point, came to 79 within 47 of it.
            const double most = ship.rounding ? double(physics.topSpeed)
                                              : std::min(double(physics.topSpeed), std::sqrt(2 * kBraking * left));
            want = most * share;
            // Warp, its top speed, only past tooCloseForWarp of its goal and
            // headed within 45 degrees of the way it steers, round others
            // too (0x42d1b0's way, 0x42df80): the program's
            // headingCloseEnoughForWarp is passed over (0x42caa0).
            constexpr float kWarpCone = std::numbers::pi_v<float> / 4;
            if (std::abs(aim) > kWarpCone || (ship.route.empty() && left < physics.warpFrom))
                want = std::min(want, double(physics.cornerSpeed));
        }
    }
    ship.sliding = false;
    // A cap lasts the way it was set for.
    if (!ship.goal) {
        ship.most = 0;
        ship.turning = ship.bank = ship.banking = 0;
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
    // A strip 550 deep along each outer edge, marked impassable with every
    // cell it touches (0x408f83), so 600 of cells: none but the last 100
    // of the map is open to a way.
    constexpr int kStrip = 12;
    for (int z = 0; z < t.down; ++z)
        for (int x = 0; x < t.across; ++x)
            if (x < kStrip || z < kStrip || x >= t.across - kStrip || z >= t.down - kStrip)
                t.cost[size_t(z) * size_t(t.across) + size_t(x)] = kImpassable;
    return t;
}

void Movement::Terrain::mark(const gfx::Vec3 &middle, float halfX, float halfZ, int price) {
    tree.reset();
    const int xa = std::max(0, int(std::floor((middle[0] - halfX - x0) / kCell)));
    const int xb = std::min(across - 1, int(std::floor((middle[0] + halfX - x0) / kCell)));
    const int za = std::max(0, int(std::floor((middle[2] - halfZ - z0) / kCell)));
    const int zb = std::min(down - 1, int(std::floor((middle[2] + halfZ - z0) / kCell)));
    for (int z = za; z <= zb; ++z)
        for (int x = xa; x <= xb; ++x) {
            int &c = cost[size_t(z) * size_t(across) + size_t(x)];
            // Not a cheaper price over another's: 0x4097c0 always asks
            // that it be kept (0x40c72f).
            if (c != kImpassable && (price == kImpassable || price > c || c == kDefault))
                c = price;
        }
}

int Movement::Terrain::at(float x, float z) const {
    const int cx = int(std::floor((x - x0) / kCell));
    const int cz = int(std::floor((z - z0) / kCell));
    if (cx < 0 || cz < 0 || cx >= across || cz >= down)
        return kImpassable;
    return cost[size_t(cz) * size_t(across) + size_t(cx)];
}

// The planner's quadtree (0x408d38): the cells in a pyramid, each square
// of it halving down to the cells, the squares off the grid's far sides
// left out; a leaf the largest square whose cells all cost the same; and
// a link each way between leaves that share a side, but none from an open
// leaf into an impassable one.
struct Movement::Terrain::Tree {
    // A square of the planner's quadtree with no finer split: in the
    // terrain's own frame, from its corner.
    struct Leaf {
        float x0 = 0;
        float z0 = 0;
        float x1 = 0;
        float z1 = 0;
        int cost = 0;
        float midX() const { return (x0 + x1) / 2; }
        float midZ() const { return (z0 + z1) / 2; }
    };

    // A graph the planner searches: points, and the links out of each.
    struct Graph {
        std::vector<std::pair<float, float>> points;
        std::vector<std::vector<std::pair<int, float>>> links;
    };

    std::vector<Leaf> leaves;
    std::vector<int> leafOf; // by cell
    Graph graph;             // the leaves' middles and links
};

namespace {

using Leaf = Movement::Terrain::Tree::Leaf;
using Graph = Movement::Terrain::Tree::Graph;

// What the impassable cost and a link between two impassable leaves
// come to in the planner (0x6170e8 +4, +8).
constexpr int kShut = Movement::Terrain::kImpassable;
constexpr float kShutLink = 1e6f;

// The length of the line from (ax, az) to (bx, bz) inside a leaf.
double lengthIn(const Leaf &l, double ax, double az, double bx, double bz) {
    double t0 = 0;
    double t1 = 1;
    const std::array<std::array<double, 4>, 2> axes{{{l.x0, l.x1, ax, bx - ax}, {l.z0, l.z1, az, bz - az}}};
    for (const auto &[lo, hi, a, d] : axes) {
        if (d == 0)
            continue;
        const double ta = (lo - a) / d;
        const double tb = (hi - a) / d;
        t0 = std::max(t0, std::min(ta, tb));
        t1 = std::min(t1, std::max(ta, tb));
    }
    return std::max(0.0, t1 - t0) * std::hypot(bx - ax, bz - az);
}

// The planner's A* (0x4083c0) as the program runs it: an open node is
// never bettered by a cheaper link into it, only a closed one is, and put
// back to be gone through again (0x408520); its heap compares the nodes'
// f as it stands, not as it was when they went in. Returns the nodes from
// `start` to `goal`, or none when it runs out.
std::optional<std::vector<int>> search(const Graph &g, int start, int goal, double scale) {
    struct Node {
        float f = 0;
        float g = 0;
        bool closed = false;
        int parent = -1;
    };
    std::vector<Node> nodes(g.points.size());
    std::vector<int> heap;
    auto above = [&](int a, int b) { return nodes[size_t(a)].f > nodes[size_t(b)].f; };
    auto push = [&](int n) {
        heap.push_back(n);
        size_t hole = heap.size() - 1;
        while (hole > 0) {
            const size_t up = (hole - 1) / 2;
            if (!above(heap[up], n))
                break;
            heap[hole] = heap[up];
            hole = up;
        }
        heap[hole] = n;
    };
    // The STL's pop_heap: the hole taken down by the lesser child to the
    // bottom, then the last entry put up from there.
    auto pop = [&] {
        const int top = heap.front();
        const int last = heap.back();
        heap.pop_back();
        const size_t count = heap.size();
        if (count == 0)
            return top;
        size_t hole = 0;
        size_t child = 2;
        while (child < count) {
            if (above(heap[child], heap[child - 1]))
                --child;
            heap[hole] = heap[child];
            hole = child;
            child = 2 * child + 2;
        }
        if (child == count) {
            heap[hole] = heap[count - 1];
            hole = count - 1;
        }
        while (hole > 0) {
            const size_t up = (hole - 1) / 2;
            if (!above(heap[up], last))
                break;
            heap[hole] = heap[up];
            hole = up;
        }
        heap[hole] = last;
        return top;
    };
    const auto [gx, gz] = g.points[size_t(goal)];
    auto guess = [&](int n) {
        const auto [x, z] = g.points[size_t(n)];
        const double dx = float(x - gx);
        const double dz = float(z - gz);
        return float(std::sqrt(dx * dx + dz * dz) * scale);
    };
    auto relax = [&](int n, int from, float weight) {
        Node &node = nodes[size_t(n)];
        const double base = nodes[size_t(from)].g;
        if (node.closed) {
            const double h = double(node.f) - double(node.g);
            const double f = base + h + double(weight);
            if (!(double(node.f) > f))
                return;
            node.g = float(f - h);
            node.f = float(f);
        } else {
            if (node.f != 0)
                return;
            node.g = float(base + double(weight));
            node.f = float(double(node.g) + double(guess(n)));
        }
        node.parent = from;
        push(n);
    };
    auto expand = [&](int n) {
        for (const auto &[to, weight] : g.links[size_t(n)])
            relax(to, n, weight);
    };
    // The start is closed and gone through, but left in the heap
    // (0x408800).
    relax(start, start, 0);
    nodes[size_t(start)].closed = true;
    expand(start);
    for (int at = start; at != goal;) {
        if (heap.empty())
            return std::nullopt;
        at = pop();
        nodes[size_t(at)].closed = true;
        expand(at);
    }
    std::vector<int> way{goal};
    while (way.back() != start)
        way.push_back(nodes[size_t(way.back())].parent);
    std::reverse(way.begin(), way.end());
    return way;
}

// The opening from leaf `a` into leaf `b` (0x40a8e0): which side of `b`
// it's on, by the way between their middles, and its two ends, as the
// band links them; `same` when they're one leaf.
struct Portal {
    enum Side { kLowZ, kHighZ, kLowX, kHighX, kSame } side = kSame;
    std::pair<float, float> first{};
    std::pair<float, float> second{};
};

Portal portal(const Leaf &a, const Leaf &b, bool same) {
    if (same)
        return {};
    const float dx = b.midX() - a.midX();
    const float dz = b.midZ() - a.midZ();
    if (std::abs(dz) < std::abs(dx)) {
        const float x = dx > 0 ? b.x0 : b.x1;
        return {dx > 0 ? Portal::kLowX : Portal::kHighX, {x, std::min(a.z1, b.z1)}, {x, std::max(a.z0, b.z0)}};
    }
    const float z = dz < 0 ? b.z1 : b.z0;
    return {dz < 0 ? Portal::kHighZ : Portal::kLowZ, {std::min(a.x1, b.x1), z}, {std::max(a.x0, b.x0), z}};
}

} // namespace

namespace {

std::shared_ptr<const Movement::Terrain::Tree> grow(const Movement::Terrain &t) {
    using Terrain = Movement::Terrain;
    auto tree = std::make_shared<Terrain::Tree>();
    // The pyramid's sizes, finest first, each half the one before, rounded
    // up, to the single square.
    std::vector<std::pair<int, int>> sizes{{t.across, t.down}};
    while (sizes.back().first > 1 || sizes.back().second > 1)
        sizes.emplace_back((sizes.back().first + 1) / 2, (sizes.back().second + 1) / 2);
    // Each square's cost where all its cells share it, else mixed.
    constexpr int kMixed = std::numeric_limits<int>::min();
    std::vector<std::vector<int>> uniform(sizes.size());
    uniform[0] = t.cost;
    for (size_t k = 1; k < sizes.size(); ++k) {
        const auto [w, h] = sizes[k];
        const auto [cw, ch] = sizes[k - 1];
        uniform[k].assign(size_t(w) * size_t(h), kMixed);
        for (int z = 0; z < h; ++z)
            for (int x = 0; x < w; ++x) {
                int same = kMixed;
                bool mixed = false;
                for (int dz = 0; dz < 2 && !mixed; ++dz)
                    for (int dx = 0; dx < 2 && !mixed; ++dx) {
                        const int sx = 2 * x + dx;
                        const int sz = 2 * z + dz;
                        if (sx >= cw || sz >= ch)
                            continue;
                        const int c = uniform[k - 1][size_t(sz) * size_t(cw) + size_t(sx)];
                        mixed = c == kMixed || (same != kMixed && c != same);
                        same = c;
                    }
                if (!mixed)
                    uniform[k][size_t(z) * size_t(w) + size_t(x)] = same;
            }
    }
    tree->leafOf.assign(t.cost.size(), -1);
    // Down from the top, a leaf at each square all one cost.
    std::vector<std::array<int, 3>> todo{{int(sizes.size()) - 1, 0, 0}};
    while (!todo.empty()) {
        const auto [k, x, z] = todo.back();
        todo.pop_back();
        const auto [w, h] = sizes[size_t(k)];
        const int c = uniform[size_t(k)][size_t(z) * size_t(w) + size_t(x)];
        if (c == kMixed) {
            const auto [cw, ch] = sizes[size_t(k) - 1];
            for (int dz = 1; dz >= 0; --dz)
                for (int dx = 1; dx >= 0; --dx)
                    if (2 * x + dx < cw && 2 * z + dz < ch)
                        todo.push_back({k - 1, 2 * x + dx, 2 * z + dz});
            continue;
        }
        const int span = 1 << k;
        const float side = Terrain::kCell * float(span);
        const int index = int(tree->leaves.size());
        tree->leaves.push_back({float(x) * side, float(z) * side, float(x + 1) * side, float(z + 1) * side, c});
        for (int cz = z * span; cz < std::min(t.down, (z + 1) * span); ++cz)
            for (int cx = x * span; cx < std::min(t.across, (x + 1) * span); ++cx)
                tree->leafOf[size_t(cz) * size_t(t.across) + size_t(cx)] = index;
    }
    // Links out of each leaf, side by side, low x, high x, low z, high z,
    // each side's neighbours along it from its low end.
    Graph &g = tree->graph;
    for (const Leaf &l : tree->leaves)
        g.points.emplace_back(l.midX(), l.midZ());
    g.links.resize(tree->leaves.size());
    auto cellAt = [&](int cx, int cz) {
        return cx < 0 || cz < 0 || cx >= t.across || cz >= t.down
                   ? -1
                   : tree->leafOf[size_t(cz) * size_t(t.across) + size_t(cx)];
    };
    for (size_t i = 0; i < tree->leaves.size(); ++i) {
        const Leaf &a = tree->leaves[i];
        const int cx0 = int(a.x0 / Terrain::kCell);
        const int cx1 = int(a.x1 / Terrain::kCell);
        const int cz0 = int(a.z0 / Terrain::kCell);
        const int cz1 = int(a.z1 / Terrain::kCell);
        std::vector<int> near;
        auto add = [&](int n) {
            if (n >= 0 && (near.empty() || near.back() != n))
                near.push_back(n);
        };
        for (int cz = cz0; cz < cz1; ++cz)
            add(cellAt(cx0 - 1, cz));
        for (int cz = cz0; cz < cz1; ++cz)
            add(cellAt(cx1, cz));
        for (int cx = cx0; cx < cx1; ++cx)
            add(cellAt(cx, cz0 - 1));
        for (int cx = cx0; cx < cx1; ++cx)
            add(cellAt(cx, cz1));
        for (int n : near) {
            const Leaf &b = tree->leaves[size_t(n)];
            if (a.cost != kShut && b.cost == kShut)
                continue;
            // The line between their middles, the length of it in each
            // times that leaf's cost; impassable's -1 makes a way out of
            // one cheaper.
            float weight = kShutLink;
            if (a.cost != kShut || b.cost != kShut) {
                const double ax = a.midX();
                const double az = a.midZ();
                const double bx = b.midX();
                const double bz = b.midZ();
                weight = float(lengthIn(a, ax, az, bx, bz) * a.cost + lengthIn(b, ax, az, bx, bz) * b.cost);
            }
            g.links[i].emplace_back(n, weight);
        }
    }
    return tree;
}

} // namespace

std::optional<std::vector<gfx::Vec3>> Movement::plan(const Terrain &terrain, const gfx::Vec3 &from, const gfx::Vec3 &to,
                                                     const std::vector<Link> &links, std::optional<size_t> *through) {
    if (through)
        through->reset();
    if (terrain.cost.empty())
        return std::vector<gfx::Vec3>{to};
    if (!terrain.tree)
        terrain.tree = grow(terrain);
    const Terrain::Tree &tree = *terrain.tree;
    // Points in the planner's frame, kept on the grid (0x40a334).
    const float width = Terrain::kCell * float(terrain.across);
    const float depth = Terrain::kCell * float(terrain.down);
    auto local = [&](const gfx::Vec3 &p) {
        return std::pair{std::clamp(p[0] - terrain.x0, 0.0f, width), std::clamp(p[2] - terrain.z0, 0.0f, depth)};
    };
    auto leafAt = [&](std::pair<float, float> p) {
        const int x = std::min(terrain.across - 1, int(p.first / Terrain::kCell));
        const int z = std::min(terrain.down - 1, int(p.second / Terrain::kCell));
        return tree.leafOf[size_t(z) * size_t(terrain.across) + size_t(x)];
    };
    const std::pair<float, float> start = local(from);
    const std::pair<float, float> goal = local(to);
    const int startLeaf = leafAt(start);
    const int goalLeaf = leafAt(goal);
    // No way into what can't be entered (0x40a30c); the ship is then
    // stopped (0x42c6dc).
    if (tree.leaves[size_t(goalLeaf)].cost == Terrain::kImpassable)
        return std::nullopt;
    // In one leaf: straight there (0x40a458).
    if (startLeaf == goalLeaf)
        return std::vector<gfx::Vec3>{to};
    // The links a wormhole gives, as one more from the leaf at its mouth.
    Graph linked;
    std::vector<std::pair<int, int>> linkLeaves; // in, out
    for (const Link &l : links) {
        if (linked.points.empty())
            linked = tree.graph;
        const int in = leafAt(local(l.in));
        const int out = leafAt(local(l.out));
        linkLeaves.emplace_back(in, out);
        if (tree.leaves[size_t(out)].cost != Terrain::kImpassable)
            linked.links[size_t(in)].emplace_back(out, kLinkCost * Terrain::kDefault);
    }
    const Graph &g = links.empty() ? tree.graph : linked;
    // Each search's guess is the straight distance to the goal times its
    // own scale (+0x20): the leaves' DEFAULT_TERRAIN_VALUE, or 1 once a
    // wormhole pair is linked (0x4094e6); the band's always
    // DEFAULT_TERRAIN_VALUE.
    const std::optional<std::vector<int>> found =
        search(g, startLeaf, goalLeaf, terrain.paired ? 1.0 : double(Terrain::kDefault));
    if (!found)
        return std::nullopt;
    const std::vector<int> &leaves = *found;
    // Its corners at the height ships fly at: Assimilation's Klingon
    // freighter, full at 8.3 by its moon, had its way's five at 38.5
    // *(confirmed)*.
    auto world = [&](std::pair<float, float> p) {
        return gfx::Vec3{p.first + terrain.x0, kPlane, p.second + terrain.z0};
    };
    // Through a wormhole, no banding (0x40a4e0): the leaves' middles, as
    // far as its mouth; the rest is planned again from the far side.
    for (size_t i = 1; i < leaves.size(); ++i)
        for (size_t l = 0; l < linkLeaves.size(); ++l) {
            if (linkLeaves[l] != std::pair{leaves[i - 1], leaves[i]})
                continue;
            std::vector<gfx::Vec3> way;
            for (size_t k = 1; k + 1 < i; ++k)
                way.push_back(world(g.points[size_t(leaves[k])]));
            way.push_back(links[l].in);
            if (through)
                *through = l;
            return way;
        }
    // Two leaves: straight there (0x40ab40 bands three or more).
    if (leaves.size() < 3)
        return std::vector<gfx::Vec3>{to};
    // The rubber band (0x40ab40): from the start, both ends of each
    // opening between the leaves the way passes, linked to both of the
    // next, then to the goal, a link its length times the cost of the leaf
    // it crosses; and the cheapest way along those.
    Graph band;
    band.points.push_back(start);
    band.links.emplace_back();
    std::vector<int> ends{0};
    auto linkTo = [&](int n, int leaf) {
        const auto [x, z] = band.points[size_t(n)];
        for (int e : ends) {
            const auto [ex, ez] = band.points[size_t(e)];
            const double dx = float(ex - x);
            const double dz = float(ez - z);
            const float length = float(std::sqrt(dx * dx + dz * dz));
            band.links[size_t(e)].emplace_back(n, length * float(tree.leaves[size_t(leaf)].cost));
        }
    };
    for (size_t i = 1; i < leaves.size(); ++i) {
        const Portal p = portal(tree.leaves[size_t(leaves[i - 1])], tree.leaves[size_t(leaves[i])], false);
        const int first = int(band.points.size());
        band.points.push_back(p.first);
        band.points.push_back(p.second);
        band.links.resize(band.points.size());
        linkTo(first, leaves[i - 1]);
        linkTo(first + 1, leaves[i - 1]);
        ends = {first, first + 1};
    }
    const int end = int(band.points.size());
    band.points.push_back(goal);
    band.links.emplace_back();
    linkTo(end, leaves.back());
    const std::optional<std::vector<int>> banded = search(band, 0, end, Terrain::kDefault);
    if (!banded)
        return std::vector<gfx::Vec3>{to};
    std::vector<std::pair<float, float>> chain;
    for (int n : *banded)
        chain.push_back(band.points[size_t(n)]);
    // The funnel (0x40b780): along the band from a corner, on while each
    // next point stays within the openings passed since, narrowed by each;
    // where one doesn't, a new corner at the last that did. The goal's
    // leaf comes once more, so its last step is checked against no
    // opening.
    std::vector<int> cells(leaves.begin(), leaves.end());
    cells.push_back(leaves.back());
    using Point = std::pair<float, float>;
    auto cross = [](const Point &a, const Point &p, const Point &q) {
        return double(p.first - a.first) * double(q.second - a.second) -
               double(q.first - a.first) * double(p.second - a.second);
    };
    std::vector<Point> corners{chain.front()};
    Point apex = chain.front();
    size_t apexAt = 0;
    int prev = cells[0];
    Point left{};
    Point right{};
    Point lastGood{};
    size_t lastGoodAt = 0;
    size_t i = 1;
    while (i < chain.size()) {
        bool ok = true;
        while (i < chain.size()) {
            const Point &next = chain[i];
            const int cell = cells[i];
            const Portal p = portal(tree.leaves[size_t(prev)], tree.leaves[size_t(cell)], prev == cell);
            Point a = p.first;
            Point b = p.second;
            // Its ends ordered by which side of the corner they're on (0x40b3b0).
            if (p.side != Portal::kSame && cross(apex, a, b) >= 0)
                std::swap(a, b);
            if (i == apexAt + 1) {
                left = a;
                right = b;
            } else {
                if (p.side != Portal::kSame) {
                    // The corner has to be short of the opening.
                    const bool before = (p.side == Portal::kLowZ && apex.second < a.second) ||
                                        (p.side == Portal::kHighZ && apex.second > a.second) ||
                                        (p.side == Portal::kLowX && apex.first < a.first) ||
                                        (p.side == Portal::kHighX && apex.first > a.first);
                    if (!before) {
                        ok = false;
                        break;
                    }
                    // Narrowed by it (0x40b540).
                    if (cross(apex, left, a) < 0) {
                        if (cross(apex, right, a) > 0) {
                            left = a;
                        } else {
                            ok = false;
                            break;
                        }
                    }
                    if (cross(apex, right, b) > 0) {
                        if (cross(apex, left, b) < 0) {
                            right = b;
                        } else {
                            ok = false;
                            break;
                        }
                    }
                }
                if (cross(apex, left, next) > 0 || cross(apex, right, next) < 0) {
                    ok = false;
                    break;
                }
            }
            lastGood = next;
            lastGoodAt = i;
            prev = cell;
            ++i;
        }
        if (ok) {
            corners.push_back(chain.back());
            break;
        }
        corners.push_back(lastGood);
        apex = lastGood;
        apexAt = lastGoodAt;
        prev = cells[apexAt];
        i = apexAt + 1;
    }
    // The way from the start to the goal themselves (0x40a6e7), the
    // corners between.
    std::vector<gfx::Vec3> way;
    for (size_t k = 1; k + 1 < corners.size(); ++k)
        way.push_back(world(corners[k]));
    way.push_back(to);
    return way;
}

} // namespace reluva::storm3d
