// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/flight.h"

#include "common/maths.h"
#include "engines/stlegacy/formats/config.h"
#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/game_files.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace reluva::stlegacy {

namespace {

using Vec = std::array<double, 3>;

constexpr double kPi = 3.14159274101257324; // as the program has it, a float (0x6ad428)
constexpr double kDegrees = kPi / 180;

double dot(const Vec &a, const Vec &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

Vec cross(const Vec &a, const Vec &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

Vec scaled(const Vec &a, double k) {
    return {a[0] * k, a[1] * k, a[2] * k};
}

Vec plus(const Vec &a, const Vec &b) {
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

Vec minus(const Vec &a, const Vec &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

double length(const Vec &a) {
    return std::sqrt(dot(a, a));
}

// 0x4083c0: a vector with every part under 1e-6 is given (0x7629b4) back
// as it is, which is (0, 0, 0) as the program starts it.
Vec normalised(const Vec &a) {
    if (std::fabs(float(a[0])) < 1e-6f && std::fabs(float(a[1])) < 1e-6f && std::fabs(float(a[2])) < 1e-6f)
        return {0, 0, 0};
    return scaled(a, 1 / length(a));
}

Vec row(const std::array<float, 12> &t, size_t r) {
    return {t[3 * r], t[3 * r + 1], t[3 * r + 2]};
}

Vec vec(const std::array<float, 3> &a) {
    return {a[0], a[1], a[2]};
}

std::array<float, 3> floats(const Vec &a) {
    return {float(a[0]), float(a[1]), float(a[2])};
}

// 0x437cf0: at or under `lo` it is `lo`; at or over `hi` it is `hi`.
double clamp(double x, double lo, double hi) {
    if (!(x > lo))
        return lo;
    if (!(x < hi))
        return hi;
    return x;
}

// A rate over a curvature, which with none is as far as can be its way.
double over(double rate, double curvature) {
    if (curvature != 0)
        return rate / curvature;
    return rate > 0 ? std::numeric_limits<double>::infinity() : -std::numeric_limits<double>::infinity();
}

// Where the engines' level is between the levels their figures are
// reckoned between (0x484900): from the lowest's 0 to the highest's 1.
double levelShare(const FlightDefinition &d) {
    const double level = d.enginesLevel;
    const double lo = d.enginesMinLevel;
    const double hi = d.enginesMaxLevel;
    if (!(level > lo))
        return 0;
    if (!(level < hi))
        return 1;
    return (level - lo) / (hi - lo);
}

double byLevel(const FlightDefinition &d, double lowest, double highest) {
    return lowest + (highest - lowest) * levelShare(d);
}

// The engines' power factor (0x484760): their share of the craft's power,
// a quarter more, taken from cfg_minEnginePower towards 1.
double powerFactor(const EngineSettings &s, const Engines &e) {
    return double(e.power) * 1.25 * (1 - double(s.minPower)) + double(s.minPower);
}

// Their performance for their health (0x484710), no more than 1.
double performance(const EngineSettings &s, const Engines &e) {
    return std::min(1.0, double(e.health) * double(s.performanceSlope) + double(s.minSystemPerformance));
}

// A rate of turn between its lowest and highest (0x484d40, 0x484bd0),
// the less when stopped and not driven.
double turnRate(const FlightDefinition &d, const EngineSettings &s, const Engines &e, double lowest, double highest,
                const Vec &velocity) {
    double r = byLevel(d, lowest, highest) * powerFactor(s, e) * performance(s, e);
    if (length(velocity) == 0 && e.throttle == 0)
        r *= double(s.stopReduction);
    return r;
}

// An acceleration between its lowest and highest (0x484b10, 0x484bc0):
// the power factor counts twice.
double engineAcceleration(const FlightDefinition &d, const EngineSettings &s, const Engines &e, double lowest,
                          double highest) {
    if (e.acceleration > 0)
        return e.acceleration;
    const double p = powerFactor(s, e);
    return p * p * performance(s, e) * double(s.accelMultiplier) * byLevel(d, lowest, highest);
}

// The top speed at full power and health (0x484a40).
double fullTopSpeed(const FlightDefinition &d, const EngineSettings &s, const Engines &e, double asked) {
    if (e.topSpeed >= 0)
        return e.topSpeed;
    double v = byLevel(d, d.minShipSpeed, d.maxShipSpeed) *
               std::min(1.0, double(s.performanceSlope) + double(s.minSystemPerformance));
    if (e.throttle > 1)
        v *= double(s.warpSpeedModifier);
    return std::min(asked, v);
}

// The speed's share of the top (0x4bed90), 0 to 1.
double speedShare(const FlightDefinition &d, const EngineSettings &s, const FlightState &f) {
    const double top = engineTopSpeed(d, s, f.engines, 10000);
    if (top == 0)
        return 0;
    return clamp(length(vec(f.velocity)) / top, 0, 1);
}

// The angle from `from` to `towards` about `axis` (0x4bf570), all three of
// unit length: as `towards` leans out of the plane about the axis, the less.
double angleAbout(const Vec &axis, const Vec &from, const Vec &towards) {
    const double along = dot(towards, axis);
    const double weight = 1 - along * along * along * along;
    const bool behind = dot(from, towards) < 0;
    const Vec flat = minus(towards, scaled(axis, along));
    const double s = dot(cross(from, flat), axis) / length(flat);
    double angle;
    if (std::fabs(s) < 1)
        angle = maths::asin(s);
    else
        angle = s < 0 ? -kPi / 2 : kPi / 2;
    if (behind)
        angle = angle >= 0 ? kPi - angle : -kPi - angle;
    return angle * weight;
}

// The axes a craft would have facing `way` (0x4bf710): up as near the
// game's as can be; straight up or down, its own up's.
std::array<Vec, 3> facing(const Vec &way, const std::array<float, 12> &t) {
    const Vec f = normalised(way);
    Vec up = {0, 1, 0};
    if (std::fabs(float(f[1])) - 0.99999f > 0) {
        const Vec own = row(t, 1);
        up = std::fabs(dot(f, own)) <= 0.99999 ? normalised(cross(own, f)) : own;
    }
    const Vec r = normalised(cross(up, f));
    return {r, cross(f, r), f};
}

// The rotation a craft's three angles turn it by (0x59e130): about its
// right axis by `pitch`, its up by `turn` and its forward by `bank`.
std::array<Vec, 3> rotation(double pitch, double turn, double bank) {
    const double sa = maths::sin(float(pitch));
    const double ca = maths::cos(float(pitch));
    const double sb = maths::sin(float(turn));
    const double cb = maths::cos(float(turn));
    const double sc = maths::sin(float(bank));
    const double cc = maths::cos(float(bank));
    return {Vec{sa * sb * sc + cb * cc, ca * sc, cb * sa * sc - sb * cc},
            Vec{cc * sa * sb - cb * sc, ca * cc, cb * cc * sa + sb * sc}, Vec{ca * sb, -sa, ca * cb}};
}

struct Curve {
    bool found = false;
    std::array<double, 3> targets = {0, 0, 0}; // angles to turn about right, up, forward
    std::array<double, 2> curvature = {0, 0};  // about right and up
};

// What turning to follow a curve to the point steered for asks
// (0x4bf920): the curve from the craft along its forward to the point,
// arriving the way it wants to be going (a Hermite curve, 0x4beef0), and
// how much it bends where the craft is (0x4bee30).
Curve curveFor(const FlightState &f, const std::array<float, 12> &t, const std::array<Vec, 3> &look, double speed,
               std::array<double, 3> &limits) {
    Curve c;
    if (f.mode != 1 || !f.steering)
        return c;
    const Vec e = vec(f.steer);
    const double reach = length(e);
    const Vec right = row(t, 0);
    const Vec up = row(t, 1);
    const Vec forward = row(t, 2);
    const double ahead = dot(forward, e);
    Vec start;
    if (ahead > 0) {
        start = forward;
    } else {
        // Behind: forward bent towards the side the point is on, the more as it is further behind.
        const double share = 1 - clamp(ahead / reach * -2.0, 0, 1);
        const Vec side = dot(look[0], forward) < 0 ? scaled(look[0], -1) : look[0];
        start = normalised(plus(scaled(forward, share), scaled(side, 1 - share)));
    }
    const Vec t0 = scaled(start, reach);
    const Vec t1 = scaled(normalised(vec(f.endDirection)), 1.2999999523162842 * reach); // 0x73af58
    const Vec b = minus(minus(scaled(e, 3), scaled(t0, 2)), t1);
    const double l0 = length(t0);
    const Vec bend = scaled(cross(t0, b), 2 / (l0 * l0 * l0));
    c.curvature = {dot(bend, right), dot(bend, up)};
    c.targets[0] = c.curvature[0] * reach * 0.275; // 0x6c0bc8
    c.targets[1] = c.curvature[1] * reach * 0.275;
    // Turned no faster than following the curve at the speed, or half the way there if more, needs.
    const double r = std::max(speed, reach * 0.5);
    limits[0] = std::min(limits[0], std::fabs(r * c.curvature[0] * 1.1)); // 0x6c0bc0
    limits[1] = std::min(limits[1], std::fabs(c.curvature[1] * r * 1.1));
    c.found = true;
    return c;
}

const std::string *firstOf(const OdfObject &o, std::string_view a, std::string_view b = {}) {
    const std::string *v = o.table.find(a);
    if (!v && !b.empty())
        v = o.table.find(b);
    return v;
}

float realOf(const OdfObject &o, std::string_view a, std::string_view b = {}) {
    const std::string *v = firstOf(o, a, b);
    return v ? odfReal(*v) : 0;
}

} // namespace

float approach(float &value, float &rate, const Approach &a, float dt) {
    double x = value;
    double v = rate;
    double left = dt;
    double applied = 0;
    while (true) {
        double e = x - a.goal;
        double speed = v;
        double up = a.acceleration;
        double down = a.deceleration;
        // Worked out as though going up: with the rate the other way, or
        // still and the goal below, everything is turned over.
        if (speed < 0 || (speed == 0 && e > 0)) {
            speed = -speed;
            e = -e;
            up = -up;
            down = -down;
        }
        if (speed < a.slow && std::fabs(e) < a.near) {
            rate = 0;
            value = float(x);
            return 0;
        }
        // Past where slowing down from now would stop it at the goal, by this much (0x6c0b90).
        const double margin = -0.5 * speed * speed / a.deceleration - e;
        const double q = 0.5 * speed * speed - a.deceleration * e;
        double t = 0;
        bool decelerate = !(q >= 0);
        if (!decelerate) {
            const double turn = (std::sqrt(q) - speed) * (1 / a.deceleration);
            decelerate = !(turn > 0) || !(margin > a.near);
            if (!decelerate) {
                if (a.top - a.slow > speed) {
                    t = std::min((a.top - speed) / a.acceleration, turn);
                    applied = up;
                } else if (a.top + a.slow >= speed) {
                    t = speed != 0 ? margin / speed : left;
                    applied = 0;
                } else {
                    t = (speed - a.top) * (1 / a.deceleration);
                    applied = -down;
                }
            }
        }
        if (decelerate) {
            t = (a.slow * 0.5 + speed) / a.deceleration;
            applied = -down;
        }
        if (!(t > 0))
            break;
        t = std::min(t, left);
        x += applied * t * t * 0.5 + t * v;
        v += t * applied;
        left -= t;
        if (!(left > 0))
            break;
    }
    value = float(x);
    rate = float(v);
    return float(applied);
}

float engineTopSpeed(const FlightDefinition &d, const EngineSettings &s, const Engines &e, float asked) {
    if (e.topSpeed >= 0)
        return e.topSpeed;
    double v = byLevel(d, d.minShipSpeed, d.maxShipSpeed) * powerFactor(s, e) * performance(s, e) * e.throttle;
    if (e.throttle > 1)
        v *= double(s.warpSpeedModifier);
    return float(std::min(double(asked), v));
}

FlightDefinition readFlightDefinition(const GameFiles &files, const OdfObject &craft) {
    FlightDefinition d;
    const std::string *levels = craft.table.find("enginesLevel");
    d.enginesLevel = levels ? odfInteger(*levels) : 0;
    if (const std::string *v = craft.table.find("enginesMinLevel"))
        d.enginesMinLevel = odfInteger(*v);
    if (const std::string *v = craft.table.find("enginesMaxLevel"))
        d.enginesMaxLevel = odfInteger(*v);
    const std::string *physics = craft.table.find("PhysicsFile");
    const std::optional<std::string> name = physics ? odfQuoted(*physics) : std::nullopt;
    OdfObject p;
    if (!name || files.readOdf(*name, p) || p.files.empty())
        return d;
    d.found = true;
    d.maxShipSpeed = realOf(p, "maxShipSpeed");
    d.minShipSpeed = realOf(p, "minShipSpeed");
    d.maxForwardAccel = realOf(p, "maxForwardAccel", "forwardAccel");
    d.minForwardAccel = realOf(p, "minForwardAccel");
    d.maxBackwardAccel = realOf(p, "maxBackwardAccel");
    d.minBackwardAccel = realOf(p, "minBackwardAccel");
    d.maxTurnOmega = realOf(p, "maxTurnOmega", "turnOmega");
    d.minTurnOmega = realOf(p, "minTurnOmega");
    d.maxPitchOmega = realOf(p, "maxPitchOmega", "pitchOmega");
    d.minPitchOmega = realOf(p, "minPitchOmega");
    d.maxBankOmega = realOf(p, "maxBankOmega", "bankOmega");
    d.minBankOmega = realOf(p, "minBankOmega");
    // Each share's slope is worked out as it is read (0x4c414a, 0x4c419f, 0x4c41f5).
    const auto slope = [&](std::string_view atRest, std::string_view top, float &rest, float &out) {
        rest = realOf(p, atRest);
        out = float((1 - double(rest)) / std::sqrt(double(realOf(p, top) + 1e-6f)));
    };
    slope("pitchOmegaFractionAtRest", "pitchOmegaMaxSpeedFraction", d.pitchAtRest, d.pitchSlope);
    slope("turnOmegaFractionAtRest", "turnOmegaMaxSpeedFraction", d.turnAtRest, d.turnSlope);
    slope("bankOmegaFractionAtRest", "bankOmegaMaxSpeedFraction", d.bankAtRest, d.bankSlope);
    d.pitchAlpha = realOf(p, "pitchAlpha");
    d.turnAlpha = realOf(p, "turnAlpha");
    d.bankAlpha = realOf(p, "bankAlpha");
    d.maxBankAngle = float(realOf(p, "maxBankAngle") * kDegrees);
    if (d.maxBankAngle > 0) {
        d.minSpeedFractionForBank = realOf(p, "minSpeedFractionForBank");
        d.maxSpeedFractionForBank = realOf(p, "maxSpeedFractionForBank");
    }
    d.forwardControlDistance = realOf(p, "forwardControlDistance");
    return d;
}

EngineSettings readEngineSettings(const GameFiles &files) {
    EngineSettings s;
    for (const char *name : {"config.cfg", "myconfig.cfg"}) {
        const std::optional<std::string> path = files.findByName(name);
        std::vector<uint8_t> data;
        if (!path || files.read(*path, data))
            continue;
        const ConfigFile config =
            parseConfig(std::string_view(reinterpret_cast<const char *>(data.data()), data.size()));
        const auto take = [&](const char *key, float &out) {
            if (const ConfigStatement *st = config.find(key); st && st->number)
                out = odfReal(st->value);
        };
        take("cfg_minEngineSystemPerformance", s.minSystemPerformance);
        take("cfg_enginePerformanceSlope", s.performanceSlope);
        take("cfg_minEnginePower", s.minPower);
        take("cfg_WARP_SPEED_MODIFIER", s.warpSpeedModifier);
        take("cfg_ACCEL_MULTIPLIER", s.accelMultiplier);
        take("cfg_angularAccelerationStopReduction", s.stopReduction);
        take("cfg_directControlTurnModifier", s.directControlTurnModifier);
    }
    return s;
}

float lookAhead(const FlightState &f, float radius) {
    return std::max(2 * float(length(vec(f.velocity))), radius * 6);
}

std::array<float, 3> pointAhead(const PathLeg &leg, const std::array<float, 3> &at, float ahead) {
    const Vec from = vec(leg.from);
    const Vec way = minus(vec(leg.to), from);
    const double len = length(way);
    if (len == 0)
        return leg.to;
    const Vec u = scaled(way, 1 / len);
    const double along = clamp(dot(minus(vec(at), from), u), 0, len);
    return floats(plus(from, scaled(u, std::min(len, along + double(ahead)))));
}

void steerFor(FlightState &f, const std::array<float, 3> &at, const std::array<float, 3> &point,
              const std::array<float, 3> &goal) {
    f.steer = floats(minus(vec(point), vec(at)));
    f.endDirection = f.steer;
    f.steering = true;
    f.mode = 1;
    f.goalDistance = float(length(minus(vec(goal), vec(at))));
}

void fly(std::array<float, 12> &t, FlightState &f, const FlightDefinition &d, const EngineSettings &s, float dt) {
    const Vec right = row(t, 0);
    const Vec up = row(t, 1);
    const Vec forward = row(t, 2);
    const Vec at = row(t, 3);
    const Vec velocity = vec(f.velocity);
    const Engines &e = f.engines;
    const double strength = performance(s, e);
    // The rates' shares grow with the root of the speed's share of the top (0x4bfece).
    const double root = std::sqrt(speedShare(d, s, f));
    const double bankShare = clamp(d.bankAtRest + root * d.bankSlope, 0, 1);
    const double turnShare = clamp(d.turnAtRest + root * d.turnSlope, 0, 1);
    const double pitchShare = clamp(d.pitchAtRest + root * d.pitchSlope, 0, 1);
    std::array<double, 3> limits = {turnRate(d, s, e, d.minPitchOmega, d.maxPitchOmega, velocity) * pitchShare,
                                    turnRate(d, s, e, d.minTurnOmega, d.maxTurnOmega, velocity) * turnShare,
                                    turnRate(d, s, e, d.minBankOmega, d.maxBankOmega, velocity) * bankShare};
    const std::array<double, 3> alphas = {d.pitchAlpha * strength, d.turnAlpha * strength, d.bankAlpha * strength};
    const double speed = float(dot(forward, velocity)); // its velocity along its forward (0x45d350)
    std::array<float, 3> turned = {0, 0, 0};
    Curve curve;
    // At warp it neither turns nor steers (0x4bfeb9); on the point it
    // steers for, there's no way to turn to (not followed in the program).
    if (f.steering && !(e.throttle > 1) && length(vec(f.steer)) > 1e-6) {
        const std::array<Vec, 3> look = facing(vec(f.steer), t);
        curve = curveFor(f, t, look, speed, limits);
        if (!curve.found) {
            curve.targets[0] = angleAbout(right, forward, look[2]);
            curve.targets[1] = angleAbout(up, forward, look[2]);
            if (!(std::fabs(curve.targets[1]) <= kPi / 2))
                curve.targets[0] = 0;
        }
        // Near enough ahead, it rolls to be upright about the way to the point (0x4c0159).
        if (std::fabs(curve.targets[1]) < kPi / 4 && std::fabs(curve.targets[0]) < kPi / 4)
            curve.targets[2] = angleAbout(forward, up, look[1]);
        if (d.maxBankAngle > 0 && speed > 0 && f.mode == 1) {
            // The speed's share for banking is over the control's +0x14,
            // which gives 0 (0x490e40): any speed is all of it.
            const double share = 1;
            const double pitch = std::fabs(
                maths::atan(float(forward[1] / std::sqrt(forward[0] * forward[0] + forward[2] * forward[2]))));
            const Vec way = vec(f.steer);
            const double climb = std::fabs(maths::atan(float(way[1] / std::sqrt(way[0] * way[0] + way[2] * way[2]))));
            const double steep = std::max(pitch, climb);
            if (share > d.minSpeedFractionForBank && steep < kPi / 4) {
                const double most =
                    clamp((share - d.minSpeedFractionForBank) / (d.maxSpeedFractionForBank - d.minSpeedFractionForBank),
                          0, 1) *
                    d.maxBankAngle;
                // Banked into the turn, the more the sharper it is, less what it is banked now.
                const double r = -curve.targets[1] / d.maxBankAngle;
                const double into = clamp(std::fabs(r) * d.maxBankAngle * r, -most, most);
                const double bank = maths::atan2(float(right[1]), float(up[1]));
                const double level = steep * (4 / kPi); // 0x6c0bdc
                curve.targets[2] = (into - bank) * (1 - level) + level * curve.targets[2];
            }
        }
        for (size_t i = 0; i < 3; ++i) {
            Approach a;
            a.goal = float(curve.targets[i]);
            a.acceleration = a.deceleration = float(alphas[i]);
            a.top = float(limits[i]);
            a.slow = a.near = 1e-4f; // 0x38d1b717
            approach(turned[i], f.omega[i], a, dt);
        }
    }

    // Its speed (0x4c0635 on).
    const double accel = engineAcceleration(d, s, e, d.minForwardAccel, d.maxForwardAccel);
    const double decel = engineAcceleration(d, s, e, d.minBackwardAccel, d.maxBackwardAccel);
    double top = engineTopSpeed(d, s, e, f.desiredSpeed);
    Approach a;
    a.acceleration = float(accel);
    a.deceleration = float(decel);
    // Over the engines' most it is brought down at once (0x4c08e6).
    if (fullTopSpeed(d, s, e, 10000) < speed && !(e.throttle > 1))
        a.acceleration = a.deceleration = 1000000;
    if (f.mode == 1 && top >= 89128.96)
        f.mode = 0;
    float moved = 0;
    float newSpeed = float(speed);
    if (f.mode == 1) {
        if (std::fabs(f.goalDistance) < d.forwardControlDistance)
            f.goalDistance = float(f.goalDistance * (std::fabs(f.goalDistance) * 0.9 / d.forwardControlDistance + 0.1));
        if (f.goalDistance < 0)
            f.goalDistance = 0;
        // No faster than its turning lets it follow the curve (0x4c09aa).
        if (f.steering) {
            const double byTurn = std::fabs(f.omega[1]) > 0 ? over(f.omega[1], curve.curvature[1]) : top;
            const double byPitch = std::fabs(f.omega[0]) > 0 ? over(f.omega[0], curve.curvature[0]) : top;
            top = std::min({top, byTurn, byPitch});
            if (top < 0)
                top = 0;
        }
        a.goal = f.goalDistance;
        a.top = float(top);
        a.slow = a.near = 0.001f; // 0x3a83126f
        approach(moved, newSpeed, a, dt);
    } else {
        moved = float(speed * dt);
    }

    // Moved along its forward as it was, and its axes turned (0x4c0e17 on).
    const Vec place = plus(at, scaled(forward, moved));
    f.velocity = floats(scaled(forward, newSpeed));
    const std::array<Vec, 3> r = rotation(turned[0], turned[1], turned[2]);
    std::array<Vec, 3> m;
    for (size_t i = 0; i < 3; ++i)
        m[i] = plus(plus(scaled(right, r[i][0]), scaled(up, r[i][1])), scaled(forward, r[i][2]));
    // Kept square (0x59eae0): up as it came, right from it and forward, forward from them.
    const Vec u = normalised(m[1]);
    const Vec rr = normalised(cross(u, m[2]));
    const Vec ff = cross(rr, u);
    for (size_t k = 0; k < 3; ++k) {
        t[k] = float(rr[k]);
        t[3 + k] = float(u[k]);
        t[6 + k] = float(ff[k]);
        t[9 + k] = float(place[k]);
    }
}

} // namespace reluva::stlegacy
