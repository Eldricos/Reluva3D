// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/play/combat.h"

#include "common/text.h"

#include <algorithm>
#include <map>

namespace reluva::storm3d {

Combat::Vitals Combat::vitalsOf(const Odf &unit) {
    // Its shields' bar fell a quarter a volley of eight 22s, and came back
    // 3.5 a second, its shieldRate: 700 of them, its maxHealth.
    Vitals v;
    v.maxShields = v.shields = float(unit.number("maxHealth"));
    v.shieldRate = float(unit.number("shieldRate"));
    v.maxEnergy = v.energy = float(unit.number("maxSpecialEnergy"));
    v.energyRate = float(unit.number("specialEnergyRate"));
    // It starts with its crewCost aboard, of its maximumCrew: the
    // original's starbase 800 of 1500.
    v.crew = float(unit.number("crewCost"));
    v.maxCrew = float(unit.number("maximumCrew", v.crew));
    v.lifeSupportLoss = float(unit.number("lifeSupportLoss"));
    // craft.odf's 3 (0x461ff3).
    v.shieldDelay = float(unit.number("shieldDelay"));
    v.hullHitPercent = float(unit.number("hullHitPercent"));
    static const char *const kNames[kSystems] = {"shieldGenerator", "engines", "weapons", "lifeSupport", "sensors"};
    for (size_t i = 0; i < kSystems; ++i) {
        const std::string name = kNames[i];
        SystemState &s = v.systems[i];
        s.maxHitPoints = s.hitPoints = float(unit.number(name + "HitPoints"));
        s.hitPercent = float(unit.number(name + "HitPercent"));
        s.repairTime = float(unit.number(name + "RepairTime"));
        s.crewLoss = float(unit.number(name + "CrewLoss"));
    }
    return v;
}

void Combat::readModifiers(const Odf &weapon, Weapon &w) {
    static constexpr const char *kPaces[3] = {"stop", "slow", "warp"};
    static constexpr const char *kTargets[3] = {"Stop", "Slow", "Warp"};
    for (size_t p = 0; p < 3; ++p) {
        w.shooterModifier[p] = float(weapon.number(std::string(kPaces[p]) + "ToHitModifier"));
        w.targetModifier[p] = float(weapon.number(std::string("toHit") + kTargets[p] + "Modifier"));
    }
}

float Combat::hitChanceOf(const Weapon &w, Pace shooter, Pace target) {
    // The slow modifiers are read but never added (0x503480).
    float chance = w.hitChance;
    if (shooter != Pace::kSlow)
        chance += w.shooterModifier[size_t(shooter)];
    if (target != Pace::kSlow)
        chance += w.targetModifier[size_t(target)];
    return chance;
}

bool Combat::aimsAtPlaces(const Odf &unit, const Odf::Loader &loader) {
    for (int i = 1;; ++i) {
        const std::string name = unit.string("weapon" + std::to_string(i));
        if (name.empty())
            return false;
        Odf weapon;
        if (!weapon.load(name + ".odf", loader) && weapon.number("targetLocation") != 0)
            return true;
    }
}

std::vector<Combat::Weapon> Combat::weaponsOf(const Odf &unit, const Odf::Loader &loader) {
    std::vector<Weapon> weapons;
    for (int i = 1;; ++i) {
        const std::string name = unit.string("weapon" + std::to_string(i));
        if (name.empty())
            break;
        Odf weapon;
        if (weapon.load(name + ".odf", loader) || weapon.number("special") > 0)
            continue;
        Odf ordnance;
        if (ordnance.load(weapon.string("ordName") + ".odf", loader))
            continue;
        Weapon w;
        w.range = float(weapon.number("range"));
        w.delay = weapon.number("shotDelay");
        w.damage = float(ordnance.number("damageBase"));
        w.variance = float(ordnance.number("damageVariance"));
        w.speed = float(ordnance.number("shotSpeed"));
        w.sprite = ordnance.string("Sprite");
        w.hitChance = float(weapon.number("hitChance", 1));
        readModifiers(weapon, w);
        w.shieldCrew = float(ordnance.number("shieldCrewModifier"));
        w.hullCrew = float(ordnance.number("hullCrewModifier"));
        w.threshold = float(ordnance.number("damageThreshold"));
        w.glow = float(ordnance.number("shieldDuration", 0.8));
        w.hardpoints = unit.strings("weaponHardpoints" + std::to_string(i));
        if (text::toLower(ordnance.string("classLabel")) == "artillery") {
            w.blast = ordnance.string("objectName");
            if (w.blast.empty())
                w.blast = "xartil";
            w.blastRadius = float(ordnance.number("blastRadius", 100));
        }
        weapons.push_back(w);
    }
    return weapons;
}

std::vector<Combat::Special> Combat::specialsOf(const Odf &unit, const Odf::Loader &loader) {
    std::vector<Special> specials;
    for (int i = 1;; ++i) {
        const std::string name = unit.string("weapon" + std::to_string(i));
        if (name.empty())
            break;
        Odf weapon;
        if (weapon.load(name + ".odf", loader) || weapon.number("special") <= 0)
            continue;
        Odf ordnance;
        const bool shot =
            !weapon.string("ordName").empty() && !ordnance.load(weapon.string("ordName") + ".odf", loader);
        Special s;
        s.weapon = text::toLower(name);
        s.kind = text::toLower(weapon.string("classLabel"));
        s.button = "b_" + s.weapon;
        s.research = researchKeyOf(weapon.string("tooltip"));
        s.range = float(weapon.number("range"));
        s.delay = weapon.number("shotDelay");
        s.needTarget = weapon.number("needTarget", 1) != 0;
        s.radius = float(weapon.number("radius"));
        s.timer = weapon.number("timer", weapon.number("detectTimer"));
        s.modifier = float(weapon.number("regenModifier"));
        // 20 unless its file says (0x4fc1e8, 0x4fc4fc).
        s.maxTargets = int(weapon.number("maxTargets", 20));
        if (shot) {
            s.ordnance = text::toLower(ordnance.string("classLabel"));
            s.energy = float(ordnance.number("specialEnergyCost"));
            s.damage = float(ordnance.number("damageBase"));
            s.variance = float(ordnance.number("damageVariance"));
            s.speed = float(ordnance.number("shotSpeed"));
            s.detect = float(ordnance.number("detectRadius"));
            s.accel = float(ordnance.number("shotAccel"));
            if (s.modifier <= 0)
                s.modifier = float(ordnance.number("specialValue"));
            s.crew = {float(ordnance.number("shieldCrewModifier")), float(ordnance.number("hullCrewModifier")),
                      float(ordnance.number("damageThreshold"))};
            s.life = ordnance.number("lifeSpan");
            s.sprite = ordnance.string("Sprite");
            s.model = ordnance.string("shotGeometry");
            if (text::hasSuffixIgnoreCase(s.model, ".sod"))
                s.model.resize(s.model.size() - 4);
        }
        // The numbers particular kinds read, from the ordnance and then the
        // weapon, as the program's definitions read them.
        static const char *const kKeys[] = {"repulsionForce",
                                            "chainRadius",
                                            "chainDamageModifier",
                                            "maxHits",
                                            "percentage",
                                            "partySize",
                                            "timeDelay",
                                            "effectTimer",
                                            "specialEnergyDrainRate",
                                            "specialEnergyDelay",
                                            "shieldsReturned",
                                            "drainRate",
                                            "attackRange",
                                            "targetRange",
                                            "initialScale",
                                            "maxScale",
                                            "expansionTime",
                                            "retractionTime",
                                            "timeAtMaxSize",
                                            "Radius",
                                            "slowPercent",
                                            "FireModifier",
                                            "RepairModifier",
                                            "SpeedModifier",
                                            "DamageModifier",
                                            "hitCondition",
                                            "energyDrainRate",
                                            "unsafeCloakDistance",
                                            "boardingSize",
                                            "boardingInterval",
                                            "boardingDelay",
                                            "detectClass",
                                            "omegaTurn",
                                            "omegaType"};
        for (const char *key : kKeys) {
            if (shot && ordnance.find(key))
                s.values[key] = float(ordnance.number(key));
            if (weapon.find(key))
                s.values[key] = float(weapon.number(key));
        }
        // Some keep their cost on the weapon itself (the cloaks).
        if (s.energy <= 0)
            s.energy = float(weapon.number("specialEnergyCost"));
        specials.push_back(s);
    }
    return specials;
}

std::string Combat::researchKeyOf(const std::string &tooltip) {
    // "^" marks the hotkey's letter; "(^F^1)" is the key that fires it.
    std::string out;
    int depth = 0;
    for (char c : tooltip) {
        if (c == '(')
            ++depth;
        else if (c == ')')
            depth = std::max(0, depth - 1);
        else if (depth == 0 && c != '^')
            out += c;
    }
    // The spaces left round the key, as one.
    std::string squeezed;
    for (char c : out)
        if (c != ' ' || (!squeezed.empty() && squeezed.back() != ' '))
            squeezed += c;
    while (!squeezed.empty() && squeezed.back() == ' ')
        squeezed.pop_back();
    return text::toLower(squeezed);
}

std::string Combat::raceFileOf(const std::string &race) {
    static const std::map<std::string, std::string> kFiles = {
        {"federation", "fed"}, {"klingon", "kling"}, {"romulan", "rom"}, {"borg", "borg"}};
    auto it = kFiles.find(text::toLower(race));
    return it == kFiles.end() ? std::string() : it->second;
}

void Combat::raceInto(Vitals &vitals, const Odf &unit, const Odf &race) {
    auto value = [&](const char *key, double fallback) { return float(unit.number(key, race.number(key, fallback))); };
    vitals.boarding = value("boardingStrength", 1);
    vitals.repairStrength = value("repairStrength", 1);
    vitals.crewYellow = value("crewYellowStatus", 0);
    vitals.crewRed = value("crewRedStatus", 0);
    vitals.repairYellow = value("repairYellow", 1);
    vitals.repairRed = value("repairRed", 1);
    vitals.crewRetreat = value("crewRetreatRatio", 0);
}

Combat::Boarding Combat::board(float party, float boarding, float crew, float defending) {
    const float attack = party * boarding;
    const float defence = crew * defending;
    if (attack > defence)
        return {true, boarding > 0 ? (attack - defence) / boarding : 0};
    return {false, defending > 0 ? (defence - attack) / defending : 0};
}

bool Combat::Vitals::damaged() const {
    for (const SystemState &s : systems)
        if (s.out())
            return true;
    return false;
}

void Combat::hit(Vitals &vitals, float damage, const CrewCost &crew, float roll) {
    if (vitals.destroyed || damage <= 0)
        return;
    // Each loss a percent of the crew aboard, and a whole one more, at most;
    // under one left, none, and the unit derelict (0x463410).
    auto lose = [&vitals](float percent, float by) {
        vitals.crew -= vitals.crew * percent * by / 100 + std::min(by, 1.0f);
        if (vitals.crew < 1)
            vitals.crew = 0;
    };
    // All of it on the shields (RTS_CFG.h's SHIELD_DAMAGE_PROTECTION, 1),
    // past them only what they hadn't; while they're up, what passes the
    // ordnance's threshold "to cause crew casualties prior to shield
    // exhaustion" costs crew by its shieldCrewModifier (0x461d46).
    if (vitals.shields > 0 && crew.threshold > 0 && damage > crew.threshold)
        lose(crew.shields, damage - crew.threshold);
    const float past = std::max(0.0f, damage - vitals.shields);
    if (vitals.shields > 0 && damage >= vitals.shields)
        vitals.shieldWait = vitals.shieldDelay;
    vitals.shields = std::max(0.0f, vitals.shields - damage);
    // Where it lands: a whole roll from 0 to 99 run down the systems' hit
    // percents in the program's order, then the hull's; past them all,
    // critical (0x461930).
    // A system brought to nothing hands its share to those left, evenly,
    // or, with none left, to critical; repaired, it takes it back (0x463c10,
    // 0x463cc0).
    static constexpr System kRollOrder[kSystems] = {kEngines, kLifeSupport, kWeapons, kShieldGenerator, kSensors};
    // Its share stays given away while it's repaired, till it's whole
    // (0x461eb7 zeroes it).
    auto given = [](const SystemState &s) { return s.out() || s.down; };
    float freed = 0;
    int left = 0;
    for (const SystemState &s : vitals.systems)
        if (given(s))
            freed += s.hitPercent;
        else if (s.maxHitPoints > 0)
            ++left;
    float at = std::floor(std::clamp(roll, 0.0f, 0.999f) * 100);
    int landed = -1;
    for (int k = 0; k < kSystems && landed < 0; ++k) {
        const SystemState &s = vitals.systems[kRollOrder[k]];
        at -= given(s) ? 0 : s.hitPercent + (s.maxHitPoints > 0 ? freed / float(std::max(1, left)) : 0);
        if (at < 0)
            landed = kRollOrder[k];
    }
    if (landed < 0) {
        at -= vitals.hullHitPercent;
        if (at < 0) {
            // On the hull alone: crew only, by the ordnance's hullCrewModifier.
            if (past > 0)
                lose(crew.hull, past);
            return;
        }
    }
    // Whole points, what's under one kept for the next hit (0x461e29).
    const float carried = past + vitals.carry;
    const float points = std::trunc(carried);
    vitals.carry = carried - points;
    if (points <= 0)
        return;
    if (landed < 0) {
        vitals.destroyed = true;
        return;
    }
    // A system brought to nothing, or hit while out, costs its crewLoss.
    SystemState &s = vitals.systems[size_t(landed)];
    s.hitPoints -= points;
    if (s.hitPoints <= 0) {
        s.hitPoints = 0;
        s.down = true;
        lose(s.crewLoss, 1);
    }
}

void Combat::regenerate(Vitals &vitals, double seconds) {
    if (!vitals.alive())
        return;
    // A derelict has neither shields nor energy: the original's save of
    // Vendetta had its crewless wrecks on none, so a party can board them
    // (0x463803 wants shields under a hundredth).
    if (vitals.derelict()) {
        vitals.shields = 0;
        vitals.energy = 0;
        return;
    }
    // Without its shield generator, its shields don't come back.
    // Knocked out for a time, back after it; a disruptor's shields given
    // back with the generator unless it's out meanwhile.
    for (SystemState &s : vitals.systems)
        s.offline = std::max(0.0f, s.offline - float(seconds));
    if (vitals.heldShields >= 0 && vitals.systems[kShieldGenerator].offline <= 0) {
        if (!vitals.systems[kShieldGenerator].out())
            vitals.shields = std::max(vitals.shields, vitals.heldShields);
        vitals.heldShields = -1;
    }
    vitals.shieldWait = std::max(0.0f, vitals.shieldWait - float(seconds));
    if (vitals.systems[kShieldGenerator].working() && vitals.shieldWait <= 0)
        vitals.shields = std::min(vitals.maxShields, vitals.shields + float(vitals.shieldRate * seconds));
    vitals.energy = std::min(vitals.maxEnergy, vitals.energy + float(vitals.energyRate * seconds));
    // Life support out: lifeSupportLoss percent of the crew a second, and
    // one more, the step taken at a second at most; under one left, none,
    // and the unit derelict (0x4627c0, 0x463410).
    if (!vitals.systems[kLifeSupport].working() && vitals.crew > 0) {
        vitals.crew -= vitals.crew * vitals.lifeSupportLoss / 100 * float(seconds) + std::min(float(seconds), 1.0f);
        if (vitals.crew < 1)
            vitals.crew = 0;
    }
    repairSystems(vitals, seconds);
}

void Combat::repairSystems(Vitals &vitals, double seconds, float faster) {
    // A point each RepairTime over its hit points, times repairStrength
    // (Federation's 1.5 makes it slower), times repairYellow or repairRed
    // at or below those shares of its crew (0x4645e0, 0x464950); the
    // saves' ModifiedRepairTime. None without crew *(inferred)*.
    const float share = vitals.maxCrew > 0 ? vitals.crew / vitals.maxCrew : 1;
    const float slower = share <= vitals.crewRed      ? vitals.repairRed
                         : share <= vitals.crewYellow ? vitals.repairYellow
                                                      : 1;
    const bool crewed = vitals.crew > 0 || vitals.maxCrew <= 0;
    // A system out comes back on only once it's whole (0x463cc0).
    for (SystemState &s : vitals.systems) {
        // Nor while knocked out, or turned off by a script (0x464950).
        if (crewed && s.maxHitPoints > 0 && s.repairTime > 0 && s.offline <= 0) {
            const float perPoint = s.repairTime / s.maxHitPoints * vitals.repairStrength * slower;
            s.hitPoints = std::min(s.maxHitPoints, s.hitPoints + faster * float(seconds) / std::max(1e-3f, perPoint));
        }
        if (s.hitPoints >= s.maxHitPoints)
            s.down = false;
    }
}

void Combat::destroySystem(Vitals &vitals, System system) {
    // Sent as a hit of 100000 on the system (0x4389a0): its points gone,
    // its crewLoss percent of the crew and one more with them.
    SystemState &s = vitals.systems[system];
    if (s.maxHitPoints <= 0)
        return;
    s.hitPoints = 0;
    s.down = true;
    vitals.crew -= vitals.crew * s.crewLoss / 100 + 1;
    if (vitals.crew < 1)
        vitals.crew = 0;
}

void Combat::disable(Vitals &vitals, System system, float seconds, bool dropShields) {
    SystemState &s = vitals.systems[system];
    s.offline = std::max(s.offline, seconds);
    if (dropShields && system == kShieldGenerator) {
        if (vitals.heldShields < 0)
            vitals.heldShields = vitals.shields;
        vitals.shields = 0;
    }
}

float Combat::damageOf(const Weapon &weapon, float roll) {
    return weapon.damage + weapon.variance * (2 * std::clamp(roll, 0.0f, 1.0f) - 1);
}

} // namespace reluva::storm3d
