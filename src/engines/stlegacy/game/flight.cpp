// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/flight.h"

#include "common/maths.h"
#include "common/text.h"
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

// How a craft's speed is taken to a set speed while it keeps to stop at
// its goal (0x4bead0): as approach(), but with the set speed in place of
// its rate's top, as warping (0x4c0aab). Its value and rate are kept as
// floats between its pieces, as the program keeps them.
void approachSpeed(float &value, float &rate, float goal, float cruise, float accel, float decel, float top, float slow,
                   float near, float dt) {
    double left = dt;
    while (true) {
        float speed = rate;
        double e = double(value) - double(goal);
        float up = accel;
        float down = decel;
        float set = cruise;
        // Worked out as though going up when the set speed is the other way.
        if (cruise < 0) {
            speed = -speed;
            e = -e;
            up = -up;
            down = -down;
            set = -set;
        }
        const float gap = set - speed;
        double t;
        float applied;
        if (std::fabs(double(gap)) < double(slow) && e > -double(near)) {
            // At it: kept there for the rest of the time.
            rate = cruise;
            applied = 0;
            t = left;
        } else if (gap > 0 && std::fabs(double(gap)) > double(slow)) {
            // Under it: brought to it at the acceleration, as given (0x4beb8f).
            applied = accel;
            t = double(gap) / double(accel);
        } else {
            const double v2 = double(speed) * double(speed);
            const double s2 = double(set) * double(set);
            const auto margin = float((v2 - s2) * -0.5 / double(decel) - e); // 0x6c0b90
            const double q = (s2 + v2) * 0.5 - e * double(decel);
            const auto inverse = float(1 / double(accel));
            bool brake = q < 0;
            if (!brake) {
                const auto turn = float((std::sqrt(q) - double(speed)) * double(inverse));
                brake = !(turn > 0) || !(double(margin) > double(near));
                if (!brake) {
                    if (double(top) - double(slow) > double(speed)) {
                        t = (double(top) - double(speed)) * double(inverse);
                        if (!(t < double(turn)))
                            t = turn;
                        applied = up;
                    } else if (double(top) + double(slow) >= double(speed)) {
                        t = double(margin) / double(speed);
                        applied = 0;
                    } else {
                        t = (double(speed) - double(top)) / double(decel);
                        applied = -down;
                    }
                }
            }
            if (brake) {
                t = -(double(gap) / double(decel));
                applied = -down;
            }
        }
        if (!(t > 0))
            return;
        t = std::min(t, left);
        value = float(double(applied) * t * t * 0.5 + t * double(rate) + double(value));
        rate = float(t * double(applied) + double(rate));
        left -= t;
        if (!(left > 0))
            return;
    }
}

// How a craft not making for a goal takes its speed to a set one
// (0x4bea00): at the acceleration up and the deceleration down, each
// piece as long as the acceleration would take, as the program has it.
void reachSpeed(float &value, float &rate, float cruise, float accel, float decel, float slow, float dt) {
    double left = dt;
    while (true) {
        const float gap = cruise - rate;
        if (std::fabs(double(gap)) < double(slow)) {
            value = float(double(cruise) * left + double(value));
            rate = cruise;
            return;
        }
        double t = std::fabs(double(gap)) / double(accel);
        const float applied = gap > 0 ? accel : -decel;
        if (!(t > 0))
            return;
        t = std::min(t, left);
        value = float(double(applied) * t * t * 0.5 + t * double(rate) + double(value));
        rate = float(t * double(applied) + double(rate));
        left -= t;
        if (!(left > 0))
            return;
    }
}

// A warp's stage for this pass (0x4b7cc0), first whether it is still used
// (0x4b7c30): at warp and asked, and short of where it drops out.
void stepWarp(FlightState &f, const FlightDefinition &d, const EngineSettings &s, float dt) {
    Warp &w = f.warp;
    bool used = false;
    if (w.asked && w.stage != Warp::kDropping && f.engines.throttle > 1) {
        if (canWarp(f, s)) {
            const float stop = warpStopDistance2(f, d, s);
            if (w.goal2 < stop || !(stop >= 0))
                stopWarp(f);
            else
                used = true;
        } else {
            stopWarp(f);
        }
    }
    w.used = used;
    if ((w.stage == Warp::kNone && !used) || (w.stage == Warp::kAtWarp && used))
        return;
    w.timer = float(double(w.timer) + double(dt));
    if (w.stage == Warp::kNone || w.stage == Warp::kAtWarp) {
        w.timer = 0;
        w.stage = used ? Warp::kCharging : Warp::kDropping;
        if (used)
            w.startSpeed = float(length(vec(f.velocity)));
    }
    // A craft whose player's +0x24c is 1 goes from the first stage to the
    // third at once (0x4b8230); which players those are isn't traced.
    switch (w.stage) {
    case Warp::kCharging:
        if (w.timer > 1.0f) {
            w.stage = Warp::kAligning;
            w.timer = 0;
        }
        break;
    case Warp::kAligning:
        if (!(w.timer < 0.5f)) // 0x6bf4f0
            w.stage = Warp::kJumping;
        break;
    case Warp::kJumping:
        if (w.timer > 1.6f) // 0x6bf4e8
            w.stage = Warp::kAtWarp;
        break;
    default:
        break;
    }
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

float engineLevelSpeed(const FlightDefinition &d, const Engines &e) {
    if (e.topSpeed >= 0)
        return e.topSpeed;
    return float(byLevel(d, d.minShipSpeed, d.maxShipSpeed));
}

float warpSpeed(const FlightDefinition &d, const EngineSettings &s, const Engines &e) {
    if (e.topSpeed > 0)
        return e.topSpeed;
    const auto level = float(byLevel(d, d.minShipSpeed, d.maxShipSpeed));
    return float(powerFactor(s, e) * performance(s, e) * double(level) * 10 * double(s.warpSpeedModifier)); // 0x6aaa30
}

float warpLimit(const FlightDefinition &d, const EngineSettings &s, const Engines &e) {
    if (s.minWarpSpeed == 0)
        return s.tooCloseToWarp;
    return float(double(warpSpeed(d, s, e)) * (double(s.tooCloseToWarp) / double(s.minWarpSpeed)));
}

float warpStopDistance2(const FlightState &f, const FlightDefinition &d, const EngineSettings &s) {
    // The speed it slows to: its engines' by their level, no more than the AI asks.
    const float level = engineLevelSpeed(d, f.engines);
    float slow = 0;
    if (level > 0 || std::isnan(level))
        slow = level < f.desiredSpeed ? level : f.desiredSpeed;
    const float fast = warpSpeed(d, s, f.engines);
    if (!(fast > slow))
        return -1;
    // The ratio of the two, a little under, from 1.5 to 6 (0x4b7751).
    auto k = float(double(fast) * 0.6 / (double(slow) + 0.1));
    if (!(k > 1.5f || std::isnan(k)))
        k = 1.5f;
    else if (!(k < 6))
        k = 6;
    const double stop = double(slow) / (double(fast) - double(slow)) * double(f.warp.radius) * (double(k) - 1) * 2 +
                        (double(fast) + double(slow)) * 0.5;
    const double scaled = stop * double(s.warpStopDistanceModifier);
    return float(scaled * scaled);
}

bool canWarp(const FlightState &f, const EngineSettings &s) {
    return !f.warp.inhibited && !(performance(s, f.engines) < 0.6f); // 0x6bc750
}

void askWarp(FlightState &f, const std::array<float, 12> &t, const std::array<float, 3> &point,
             const FlightDefinition &d, const EngineSettings &s) {
    Warp &w = f.warp;
    if (!canWarp(f, s)) {
        if (w.stage != Warp::kNone)
            stopWarp(f);
        return;
    }
    if (f.engines.throttle > 1) {
        const float stop = warpStopDistance2(f, d, s);
        if (w.goal2 < stop || !(stop >= 0)) {
            w.asked = false;
            w.used = false;
            stopWarp(f);
        } else {
            w.used = true;
        }
        return;
    }
    const Vec way = normalised(minus(vec(point), row(t, 3)));
    if (!(float(dot(way, row(t, 2))) < 0.999f)) { // 0x6c0af0
        w.used = true;
        startWarp(f, d);
    }
}

void startWarp(FlightState &f, const FlightDefinition &d) {
    if (!d.warpDrive || f.warp.engaged)
        return;
    f.warp.starting = true;
    f.engines.throttle = 10; // 0x4a7a1f
}

void stopWarp(FlightState &f) {
    // Only a warp drive at work is stopped (0x4a7b5e); what it does then
    // to the craft's orders (0x4a7d32 on) isn't followed.
    if (!(f.engines.throttle > 1) || !f.warp.engaged)
        return;
    f.warp.engaged = false;
    f.warp.asked = false;
    f.engines.throttle = 1;
}

void setThrottle(FlightState &f, float v, const EngineSettings &s) {
    float &throttle = f.engines.throttle;
    if (v > throttle && v > 1) {
        // Let warp by its state with the throttle at 10 (0x48482c).
        const float was = throttle;
        throttle = 10;
        if (!canWarp(f, s))
            throttle = was;
    } else if (throttle > 1) {
        if (v < throttle)
            throttle = 1;
    } else if (v <= 0) {
        throttle = 0;
    } else {
        // NaN, neither under 0 nor 1, is kept (0x4848d9).
        throttle = v >= 1 ? 1 : v;
    }
}

FlightDefinition readFlightDefinition(const GameFiles &files, const OdfObject &craft) {
    FlightDefinition d;
    const std::string *levels = craft.table.find("enginesLevel");
    d.enginesLevel = levels ? odfInteger(*levels) : 0;
    if (const std::string *v = craft.table.find("enginesMinLevel"))
        d.enginesMinLevel = odfInteger(*v);
    if (const std::string *v = craft.table.find("enginesMaxLevel"))
        d.enginesMaxLevel = odfInteger(*v);
    for (int n = 1;; ++n) {
        const std::string *v = craft.table.find("weapon" + std::to_string(n));
        if (!v)
            break;
        const std::optional<std::string> system = odfQuoted(*v);
        OdfObject o;
        if (!system || files.readOdf(*system, o) || o.files.empty())
            continue;
        const std::string *label = o.table.find("classLabel");
        const std::optional<std::string> name = label ? odfQuoted(*label) : std::nullopt;
        if (name && text::toLower(*name) == "warp")
            d.warpDrive = true;
    }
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
                out = configNumber(st->value);
        };
        take("cfg_minEngineSystemPerformance", s.minSystemPerformance);
        take("cfg_enginePerformanceSlope", s.performanceSlope);
        take("cfg_minEnginePower", s.minPower);
        take("cfg_WARP_SPEED_MODIFIER", s.warpSpeedModifier);
        take("cfg_ACCEL_MULTIPLIER", s.accelMultiplier);
        take("cfg_angularAccelerationStopReduction", s.stopReduction);
        take("cfg_directControlTurnModifier", s.directControlTurnModifier);
        take("cfgTOO_CLOSE_TO_WARP", s.tooCloseToWarp);
        take("cfg_minWarpSpeed", s.minWarpSpeed);
        take("cfg_WARP_SUPRESSION_TIMER", s.warpSuppressionTimer);
        take("cfg_PLANET_WARP_SUPPRESSION_RADIUS_MULTIPLIER", s.planetWarpSuppression);
        take("cfg_warpStopDistanceModifier", s.warpStopDistanceModifier);
    }
    return s;
}

float lookAhead(const FlightState &f, float radius) {
    return std::max(2 * float(length(vec(f.velocity))), radius * 6);
}

std::array<float, 3> unitOf(const std::array<float, 3> &v) {
    if (!(std::fabs(v[0]) >= 1e-6f) && !(std::fabs(v[1]) >= 1e-6f) && !(std::fabs(v[2]) >= 1e-6f)) // 0x6ab9a4
        return {0, 0, 0};
    // Its squares added as the program adds them, y's and z's first.
    const double length = std::sqrt(double(v[1]) * v[1] + double(v[2]) * v[2] + double(v[0]) * v[0]);
    const double over = 1 / length;
    return {float(over * v[0]), float(over * v[1]), float(over * v[2])};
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
    f.keepSpeed = 0;
    f.goalDistance = float(length(minus(vec(goal), vec(at))));
}

void flyDirect(std::array<float, 12> &t, FlightState &f, const DirectControl &c, const FlightDefinition &d,
               const EngineSettings &s, float dt) {
    const Vec way = plus(plus(row(t, 2), scaled(row(t, 0), c.turn)), scaled(row(t, 1), c.pitch));
    f.steer = floats(scaled(way, 1000));
    f.endDirection = f.steer;
    f.steering = c.turn != 0 || c.pitch != 0;
    f.mode = 0;
    f.desiredSpeed = 10000;
    f.keepSpeed = float(double(c.throttle) * double(engineTopSpeed(d, s, f.engines, 10000)));
    fly(t, f, d, s, dt);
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
    if (!f.steering) {
        // Steering for nothing, it stops turning at its turn's alpha as
        // it stands (0x4c0445), and pitches and rolls back to level at a
        // rate of each angle the other way, at their alphas by its
        // performance (0x4c05c2); the angles its node's axes give
        // (0x4b7430, 0x59e5b0). The program's other way, for a craft
        // flown by keys with its control's +0x118 set (0x4c0494), isn't
        // followed.
        const float down = -float(forward[1]);
        float pitch = down > 0 ? float(kPi / 2) : float(-kPi / 2);
        float roll = 0;
        // Its nose straight up or down, no roll (0x6da400).
        if (std::fabs(down) < 0.9999f) {
            pitch = float(maths::asin(down));
            roll = float(maths::atan2(float(right[1]), float(up[1])));
        }
        const auto pitchAlpha = float(d.pitchAlpha * strength);
        const auto bankAlpha = float(d.bankAlpha * strength);
        reachSpeed(turned[1], f.omega[1], 0, d.turnAlpha, d.turnAlpha, 1e-4f, dt);
        reachSpeed(turned[0], f.omega[0], -pitch, pitchAlpha, pitchAlpha, 1e-4f, dt);
        reachSpeed(turned[2], f.omega[2], -roll, bankAlpha, bankAlpha, 1e-4f, dt);
    } else if (!(e.throttle > 1) && length(vec(f.steer)) > 1e-6) {
        // At warp it neither turns nor steers (0x4bfeb9); on the point it
        // steers for, there's no way to turn to (not followed in the program).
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

    // Its warp's stage (0x4c0642), then its speed (0x4c065c on): out of
    // warp, the speed it is set to keep (+0xfc).
    stepWarp(f, d, s, dt);
    // The speed it keeps is held to what the AI asks, either way (0x4c0670).
    if (!(-f.desiredSpeed < f.keepSpeed))
        f.keepSpeed = -f.desiredSpeed;
    else if (!(f.keepSpeed < f.desiredSpeed))
        f.keepSpeed = f.desiredSpeed;
    Warp &w = f.warp;
    Approach a;
    a.acceleration = float(engineAcceleration(d, s, e, d.minForwardAccel, d.maxForwardAccel));
    a.deceleration = float(engineAcceleration(d, s, e, d.minBackwardAccel, d.maxBackwardAccel));
    float cruise = 0;
    double top;
    switch (w.stage) {
    case Warp::kNone:
        top = engineTopSpeed(d, s, e, f.desiredSpeed);
        cruise = f.keepSpeed;
        break;
    case Warp::kJumping:
    case Warp::kAtWarp:
        cruise = warpSpeed(d, s, e);
        top = cruise;
        a.acceleration = a.deceleration = 30000; // 0x46ea6000
        break;
    case Warp::kDropping:
        // Out at once at the speed it charged at, or its top if more, no
        // longer making for its goal; the stretch undone, the warp is over.
        cruise = std::max(w.startSpeed, engineTopSpeed(d, s, e, f.desiredSpeed));
        top = cruise;
        a.acceleration = a.deceleration = 1000000; // 0x4c078d
        f.mode = 0;
        w.stage = Warp::kNone;
        stopWarp(f);
        w.used = false;
        w.asked = false;
        break;
    default:
        // Charging, it asks no more than the AI, but turns no more: its
        // turning's limit below takes it to stop.
        top = f.desiredSpeed;
        break;
    }
    // Over the engines' most it is brought down at once (0x4c08e6).
    if (fullTopSpeed(d, s, e, 10000) < speed && !(e.throttle > 1))
        a.acceleration = a.deceleration = 1000000;
    // Asked to go no faster than this, it no longer makes for its goal (0x4c08f6).
    if (f.mode == 1 && top < 0.01) {
        f.mode = 0;
        cruise = 0;
    }
    float moved = 0;
    auto newSpeed = float(speed);
    if (f.mode == 1) {
        if (std::fabs(f.goalDistance) < d.forwardControlDistance)
            f.goalDistance = float(f.goalDistance * (std::fabs(f.goalDistance) * 0.9 / d.forwardControlDistance + 0.1));
        if (f.goalDistance < 0)
            f.goalDistance = 0;
    }
    if (f.mode == 1 && cruise != 0) {
        approachSpeed(moved, newSpeed, f.goalDistance, cruise, a.acceleration, a.deceleration, float(top), 0.001f,
                      0.001f, dt);
    } else if (f.mode == 1) {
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
        reachSpeed(moved, newSpeed, cruise, a.acceleration, a.deceleration, 0.001f, dt);
    }

    // Moved along its forward as it was, and its axes turned (0x4c0e17 on).
    const Vec place = plus(at, scaled(forward, moved));
    f.velocity = floats(scaled(forward, newSpeed));
    const std::array<Vec, 3> r = rotation(turned[0], turned[1], turned[2]);
    std::array<Vec, 3> m;
    for (size_t i = 0; i < 3; ++i)
        m[i] = plus(plus(scaled(right, r[i][0]), scaled(up, r[i][1])), scaled(forward, r[i][2]));
    // Kept square (0x59eae0): up as it came, right from it and forward,
    // forward from them, each kept as floats as it is made.
    const auto crossed = [](const std::array<float, 3> &a, const std::array<float, 3> &b) {
        return floats(cross(vec(a), vec(b)));
    };
    const std::array<float, 3> u = unitOf(floats(m[1]));
    const std::array<float, 3> rr = unitOf(crossed(u, floats(m[2])));
    const std::array<float, 3> ff = crossed(rr, u);
    for (size_t k = 0; k < 3; ++k) {
        t[k] = rr[k];
        t[3 + k] = u[k];
        t[6 + k] = ff[k];
        t[9 + k] = float(place[k]);
    }
}

} // namespace reluva::stlegacy
