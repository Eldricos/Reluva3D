// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/ai.h"

#include "engines/stlegacy/formats/config.h"
#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/game_files.h"

#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace reluva::stlegacy {

AttackSettings readAttackSettings(const GameFiles &files) {
    AttackSettings s;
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
        float manoeuvre = float(s.defaultManoeuvre);
        take("cfg_AICONTROLLED_DEFAULT_MANEUVER", manoeuvre);
        s.defaultManoeuvre = int32_t(manoeuvre);
        take("cfgFLYBY_LENGTH_MODIFIER", s.flybyLength);
        take("cfgFLYBY_RECALC_DISTANCE_COEFF", s.flybyRecalc);
        take("cfgFLYBY_RADIUS_MODIFIER", s.flybyRadius);
        take("cfgFLYBY_FOCUS_RADIUS_MODIFIER", s.flybyFocusRadius);
        take("cfgCLOVERLEAF_RADIUS_MODIFIER", s.cloverleafRadius);
        take("cfg_cloverleafYThreshold", s.cloverleafHeight);
        take("cfg_weaponRange", s.weaponRange);
        take("cfg_weaponRangeWeight", s.weaponRangeWeight);
        take("cfg_baseSensorRange", s.sensorRange);
        take("cfg_baseSensorRangeWeight", s.sensorRangeWeight);
        take("CFG_AI_CRAFT_WEAPON_DECISION_TIMER", s.weaponDecisionTimer);
    }
    return s;
}

AttackDefinition readAttackDefinition(const OdfObject &craft) {
    AttackDefinition d;
    const auto take = [&](const char *key, float &out) {
        if (const std::string *v = craft.table.find(key))
            out = odfReal(*v);
    };
    take("chanceFlyBy", d.flyBy);
    take("chanceCircle", d.circle);
    take("chanceCloverleaf", d.cloverleaf);
    take("chanceChase", d.chase);
    if (const std::string *v = craft.table.find("weaponsLevel"))
        d.weaponsLevel = odfInteger(*v);
    if (const std::string *v = craft.table.find("sensorsLevel"))
        d.sensorsLevel = odfInteger(*v);
    return d;
}

namespace {

// A level's share of a base, as the systems weigh it (0x6350e6, 0x48f422): over 2000 (0x6b95bc).
double byLevel(int32_t level, double base, double weight) {
    return double(level) / 2000 * weight * base + (1 - weight) * base;
}

} // namespace

float weaponReach(const WeaponDefinition &w, int32_t weaponsLevel, float performance, const AttackSettings &s) {
    const auto base = float(double(s.weaponRange) * w.range);
    return float(double(float(byLevel(weaponsLevel, base, s.weaponRangeWeight))) * performance);
}

WeaponReaches weaponReaches(const std::vector<WeaponDefinition> &weapons, int32_t weaponsLevel, float performance,
                            const AttackSettings &s) {
    WeaponReaches r;
    bool any = false;
    for (const WeaponDefinition &w : weapons) {
        // The special weapons (weaponType's third, +0x31c 2: 0x63afdd), a tractor beam's, are counted apart.
        if (w.special)
            continue;
        const float reach = weaponReach(w, weaponsLevel, performance, s);
        if (w.kind == WeaponKind::kPhoton && reach > r.photon)
            r.photon = reach;
        if (!any || reach < r.least)
            r.least = reach;
        if (reach > r.most)
            r.most = reach;
        any = true;
    }
    return r;
}

float nextWeaponTimer(ProgramRandom &random, const AttackSettings &s) {
    const double t = s.weaponDecisionTimer;
    return float(double(random.real(1.5f)) * t + t * 0.5);
}

float sensorReach(int32_t sensorsLevel, bool disabled, const AttackSettings &s) {
    if (disabled)
        return 0;
    return float(byLevel(sensorsLevel, s.sensorRange, s.sensorRangeWeight));
}

Manoeuvre chooseManoeuvre(bool player, bool target, const AttackDefinition &d, const AttackSettings &s,
                          const AiRandom &random) {
    if (!target)
        return Manoeuvre::kNone;
    if (player || s.defaultManoeuvre == 1)
        return Manoeuvre::kFlyBy;
    const double r = random(AiDraw::kManoeuvre).real(1);
    double over = d.cloverleaf;
    if (r < over)
        return Manoeuvre::kCloverleaf;
    over += d.circle;
    if (r < over)
        return Manoeuvre::kCircle;
    over += d.chase;
    if (r < over)
        return Manoeuvre::kChase;
    return Manoeuvre::kFlyBy;
}

float flyByRadius(float targetSphere, float ownSphere, bool targetCraft, bool player, float reach,
                  const AttackSettings &s) {
    float most;
    if (targetCraft)
        most = targetSphere + reach;
    else
        most = (player ? s.flybyFocusRadius : s.flybyRadius) * reach;
    const double r = (double(targetSphere) + ownSphere) * 1.5;
    return r < double(most) ? float(r) : most;
}

std::array<float, 3> flyByAim(const std::array<float, 3> &target) {
    std::array<float, 3> p = target;
    if (p[1] > 150)
        p[1] -= 200;
    else if (p[1] < -150)
        p[1] += 200;
    return p;
}

namespace {

double squared(const std::array<float, 3> &a, const std::array<float, 3> &b) {
    const double dx = double(a[0]) - b[0];
    const double dy = double(a[1]) - b[1];
    const double dz = double(a[2]) - b[2];
    return dx * dx + dy * dy + dz * dz;
}

} // namespace

std::array<float, 3> flyByGoal(FlyBy &f, const std::array<float, 3> &node, const std::array<float, 3> &aim,
                               float radius, const WeaponReaches &reach, float targetSphere, bool targetCraft,
                               const std::array<float, 3> &targetNode, const AttackSettings &s,
                               const AiRandom &random) {
    if (!f.active) {
        f.start = node;
        f.side = random(AiDraw::kSide).below(2) != 0;
        f.active = true;
        const auto dx = float(aim[0] - f.start[0]);
        const auto dy = float(aim[1] - f.start[1]);
        const auto dz = float(aim[2] - f.start[2]);
        const double length = std::sqrt(double(dy) * dy + double(dx) * dx + double(dz) * dz);
        // Square to the way there, level: one side or the other; its height's share kept.
        std::array<float, 3> v;
        if (f.side)
            v = {float(-double(dz) * radius), float(double(dy) * radius), float(double(dx) * radius)};
        else
            v = {float(double(dz) * radius), float(double(dy) * radius), float(-double(dx) * radius)};
        const double inverse = 1 / length;
        for (float &c : v)
            c = float(double(c) * inverse);
        for (size_t i = 0; i < 3; ++i)
            f.aside[i] = float(double(v[i]) + aim[i]);
        std::array<float, 3> e = {float(f.aside[0] - f.start[0]), float(f.aside[1] - f.start[1]),
                                  float(f.aside[2] - f.start[2])};
        const auto along = float(std::sqrt(double(e[2]) * e[2] + double(e[1]) * e[1] + double(e[0]) * e[0]));
        // A craft with torpedoes goes beyond by the target's sphere; one
        // with none, which 0x4435de's flag would leave at 0 for an object
        // that isn't a craft, by the flyby length of its weapons' most.
        double beyond;
        if (reach.photon > 0) {
            const double flag = targetCraft ? 1 : 0;
            beyond = double(s.flybyLength) * reach.photon + flag == 0 ? 0 : targetSphere;
        } else {
            beyond = double(s.flybyLength) * reach.most;
        }
        beyond /= along;
        for (float &c : e)
            c = float(double(c) * beyond);
        f.goal = {float(double(e[0]) + f.aside[0]), aim[1], float(double(e[2]) + f.aside[2])};
        f.point = aim;
    }
    const std::array<float, 3> goal = f.goal;
    const auto again = [&] {
        f.start = node;
        f.side = !f.side;
        f.active = false;
    };
    if (squared(goal, node) < 400)
        again();
    const auto most = float(double(s.flybyRecalc) * reach.flyBy() * s.flybyLength);
    const double far2 = squared(goal, targetNode);
    const double far = far2 > 0 ? std::sqrt(far2) : 0;
    if (far > double(most))
        again();
    return goal;
}

Cloverleaf cloverleafSize(float targetSphere, float mostReach, float sensors, const AttackSettings &s) {
    const auto sphere = float(double(targetSphere) * 1.42);
    const double wide = double(s.cloverleafRadius) * sphere;
    Cloverleaf c;
    c.radius = wide < double(mostReach) ? float(wide) : mostReach;
    if (2 * double(c.radius) + sphere > double(sensors))
        c.radius = float((double(sensors) - sphere) * 0.5);
    if (c.radius < 50)
        c.radius = 50;
    c.offset = float((double(c.radius) + sphere) * 0.7042253521126761); // 1 / 1.42 (0x6b08c0)
    return c;
}

namespace {

bool inside(const std::array<float, 3> &p, const std::array<float, 3> &low, const std::array<float, 3> &high) {
    for (size_t i = 0; i < 3; ++i)
        if (p[i] < low[i] || p[i] > high[i])
            return false;
    return true;
}

} // namespace

Orbit cloverleafOrbit(const Cloverleaf &c, const std::array<float, 3> &aim, const std::array<float, 3> &at,
                      const std::array<float, 3> &velocity, const std::array<float, 3> &low,
                      const std::array<float, 3> &high, const AttackSettings &s, const AiRandom &random) {
    const float a = c.radius;
    const float b = c.offset;
    const auto px = double(aim[0]);
    const auto pz = double(aim[2]);
    // The corners beyond the loops (0x4430b0), on the craft's side in x, then in z.
    const auto across = float(2 * double(a) + b);
    const std::array<float, 3> cornerX = {float(at[0] >= aim[0] ? px + across : px - across), aim[1], aim[2]};
    const std::array<float, 3> cornerZ = {aim[0], aim[1], float(at[2] > aim[2] ? pz + across : pz - across)};
    Orbit orbit;
    if (!inside(cornerX, low, high) || !inside(cornerZ, low, high)) {
        orbit.centre = aim;
        orbit.radius = b;
        return orbit;
    }
    float height = at[1];
    if (std::fabs(double(aim[1]) - at[1]) > double(s.cloverleafHeight)) {
        const auto top = float(double(aim[1]) + 100);
        height = float(double(top) - double(random(AiDraw::kHeight).below(200)));
    }
    const double cx = at[0];
    const double cz = at[2];
    const double vx = velocity[0];
    const double vz = velocity[2];
    bool east;  // the loop's middle at +b in x
    bool north; // and in z
    if (cx < px) {
        if (cz > pz) {
            east = false;
            north = cz >= pz + b || cx <= px - b || vz >= vx;
        } else {
            north = false;
            east = !(cz <= pz - b || px - b >= cx) && -vx < vz;
        }
    } else if (cz > pz) {
        north = true;
        east = cz >= pz + b || px + b <= cx || -vx <= vz;
    } else {
        east = true;
        north = !(cz <= pz - b || cx >= px + b || vz <= vx);
    }
    orbit.centre = {float(east ? px + b : px - b), height, float(north ? pz + b : pz - b)};
    orbit.radius = a;
    orbit.back = true;
    return orbit;
}

std::array<float, 3> withinExtent(const std::array<float, 3> &p, const std::array<float, 3> &low,
                                  const std::array<float, 3> &high, float edge) {
    std::array<float, 3> q = p;
    for (size_t i = 0; i < 3; ++i) {
        const double least = double(low[i]) + edge;
        const auto most = float(double(high[i]) - edge);
        if (!(least < double(q[i])))
            q[i] = float(least);
        else if (!(q[i] < most))
            q[i] = most;
    }
    return q;
}

} // namespace reluva::stlegacy
