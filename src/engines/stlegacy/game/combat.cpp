// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/combat.h"

#include "common/maths.h"
#include "common/text.h"
#include "engines/stlegacy/formats/config.h"
#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/game_files.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace reluva::stlegacy {

CombatSettings readCombatSettings(const GameFiles &files) {
    CombatSettings s;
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
        take("cfg_baseHullHitPoints", s.baseHullHitPoints);
        take("cfg_baseHullHitPointsWeight", s.baseHullHitPointsWeight);
        take("cfg_percentOfHullHPs", s.percentOfHullHPs);
        take("cfg_baseShieldHitPoints", s.baseShieldHitPoints);
        take("cfg_baseShieldHitPointsWeight", s.baseShieldHitPointsWeight);
        take("cfg_baseShieldRechargeRate", s.baseShieldRechargeRate);
        take("cfg_baseShieldRechargeRateWeight", s.baseShieldRechargeRateWeight);
        take("cfg_minShieldFractionWeight", s.minShieldFractionWeight);
        take("cfg_shieldUnderAttackRechargeModifier", s.shieldUnderAttackRechargeModifier);
        take("cfg_shieldsAbsorb", s.shieldsAbsorb);
        take("cfg_shieldBleedBasePercent", s.shieldBleedBasePercent);
        take("cfg_shieldBleedHullDamagePercent", s.shieldBleedHullDamagePercent);
        take("cfg_shieldEnergyDamageBonusModifier", s.shieldEnergyDamageBonusModifier);
        take("cfg_shieldEnergyDamagePenaltyModifier", s.shieldEnergyDamagePenaltyModifier);
        take("g_timeShieldsDown", s.timeShieldsDown);
        take("cfg_shieldsOnlineThreshold", s.shieldsOnlineThreshold);
        take("cfg_shieldRechargeEnergyWeight", s.shieldRechargeEnergyWeight);
        take("cfg_subsystemTargetingHullBleedModifier", s.subsystemTargetingHullBleedModifier);
        take("cfg_systemDisabledThreshold", s.systemDisabledThreshold);
        take("cfg_systemEnableThreshold", s.systemEnableThreshold);
        take("cfg_minSystemPerformance", s.minSystemPerformance);
        take("cfg_photonShieldDamageModifier", s.photonShieldDamageModifier);
        take("cfg_phaserHullDamageModifier", s.phaserHullDamageModifier);
        take("cfg_photonHullDamageModifier", s.photonHullDamageModifier);
        take("cfg_polarizedHullPlatingDamageReduction", s.polarizedHullPlatingDamageReduction);
        take("cfg_DAMAGE_APPLIED_TO_HULL", s.damageAppliedToHull);
        take("cfg_DAMAGE_APPLIED_TO_SYSTEM", s.damageAppliedToSystem);
        take("cfg_RANDOM_SYSTEM_DAMAGE_FREQUENCY", s.randomSystemDamageFrequency);
        take("cfg_SPPlayerDamageModifier", s.spPlayerDamageModifier);
        take("cfg_SPAIDamageModifier", s.spAIDamageModifier);
        take("cfg_retryMissionDifficultyCap", s.retryMissionDifficultyCap);
        take("cfg_retryMissionDifficultyIncrement", s.retryMissionDifficultyIncrement);
        take("cfg_EASY_DAMAGE", s.easyDamage);
        take("cfg_HARD_DAMAGE", s.hardDamage);
        take("cfg_phaserDamageMultiplier", s.phaserDamageMultiplier);
        take("cfg_phaserIntensityDamageModifier", s.phaserIntensityDamageModifier);
        take("g_weaponsDiminish", s.weaponsDiminish);
        take("g_AiEnergyThreshold", s.aiEnergyThreshold);
        take("cfg_minWeaponEnergyToFirePhasers", s.minWeaponEnergyToFirePhasers);
        take("cfg_weaponDamageWeight", s.weaponDamageWeight);
        take("cfg_damageDistanceFull", s.damageDistanceFull);
        take("cfg_damageDistance3quarter", s.damageDistance3quarter);
        take("cfg_damageDistanceHalf", s.damageDistanceHalf);
        take("cfg_damageDistanceQuarter", s.damageDistanceQuarter);
    }
    return s;
}

uint32_t ProgramRandom::below(uint32_t n) {
    if (n == 0)
        return 0;
    _state = (_state * 0x8e1u + 0x1fu) % 0x19981595u;
    return _state % n;
}

float ProgramRandom::real(float scale) {
    const uint32_t r = below(100001);
    return float(r) * scale * 1e-5f;
}

float ShipSystem::performance(const CombatSettings &s) const {
    if (disabled)
        return 0.01f; // 0x6ab018
    const float f = current / max;
    return f < s.minSystemPerformance ? s.minSystemPerformance : f;
}

float ShipSystem::damage(float amount, const CombatSettings &s) {
    if (current == 0)
        return amount;
    // The program counts its health in segments of its class's (+8),
    // whose crossings make effects; STL12's crafts have none, which it
    // counts as one (0x490429).
    const bool wasDisabled = disabled;
    if (amount < current) {
        current -= amount;
        if (!wasDisabled && current / max <= s.systemDisabledThreshold)
            disabled = true;
        return 0;
    }
    const float beyond = amount - current;
    current = 0;
    if (!wasDisabled)
        disabled = true;
    return beyond;
}

float ShipSystem::repair(float amount, const CombatSettings &s) {
    const float was = current;
    current = std::min(current + amount, max);
    if (disabled && current / max >= s.systemEnableThreshold)
        disabled = false;
    return amount - (current - was);
}

float ShipSystem::missing() const {
    if (!present || current == 0)
        return 0;
    return std::max(max - current, 0.0f);
}

float hullHitPoints(int32_t level, const CombatSettings &s) {
    return float(level) * 0.0005f * s.baseHullHitPoints * s.baseHullHitPointsWeight + // 0x6b963c
           (1 - s.baseHullHitPointsWeight) * s.baseHullHitPoints;
}

float shieldHitPoints(int32_t level, const CombatSettings &s) {
    return float(level) / 2000 * s.baseShieldHitPoints * s.baseShieldHitPointsWeight + // 0x6b95bc
           (1 - s.baseShieldHitPointsWeight) * s.baseShieldHitPoints;
}

namespace {

std::optional<std::string> quoted(const OdfObject &o, std::string_view key) {
    const std::string *v = o.table.find(key);
    return v ? odfQuoted(*v) : std::nullopt;
}

float real(const OdfObject &o, std::string_view key, float otherwise) {
    const std::string *v = o.table.find(key);
    return v ? odfReal(*v) : otherwise;
}

bool flag(const OdfObject &o, std::string_view key, bool otherwise) {
    const std::string *v = o.table.find(key);
    return v ? odfBool(*v) : otherwise;
}

// A weapon of the craft's: its definition's class a cannon or launcher,
// what it fires by its shot's (ordName) class.
std::optional<WeaponDefinition> readWeapon(const GameFiles &files, const std::string &name) {
    OdfObject o;
    if (files.readOdf(name, o) || o.files.empty())
        return std::nullopt;
    const std::string label = text::toLower(quoted(o, "classLabel").value_or(""));
    if (label != "cannon" && label != "launcher")
        return std::nullopt;
    WeaponDefinition w;
    w.odf = name;
    w.fireArc = real(o, "fireArc", w.fireArc);
    w.range = real(o, "range", w.range);
    w.shotDelay = real(o, "shotDelay", w.shotDelay);
    w.weaponDamage = real(o, "weaponDamage", w.weaponDamage);
    w.hitChance = real(o, "hitChance", w.hitChance);
    w.shotSpeed = real(o, "shotSpeed", w.shotSpeed);
    w.lifeSpan = real(o, "lifeSpan", w.lifeSpan);
    if (const std::string *type = o.table.find("weaponType"))
        w.special = text::toLower(text::trim(*type)) == "special";
    std::string shotClass;
    if (const std::optional<std::string> ord = quoted(o, "ordName")) {
        OdfObject shot;
        if (!files.readOdf(*ord, shot) && !shot.files.empty()) {
            shotClass = text::toLower(quoted(shot, "classLabel").value_or(""));
            w.shotSpeed = real(shot, "shotSpeed", w.shotSpeed);
            w.lifeSpan = real(shot, "lifeSpan", w.lifeSpan);
        }
    }
    if (label == "launcher")
        w.kind = WeaponKind::kPhoton;
    else if (shotClass == "pphaser")
        w.kind = WeaponKind::kPulse;
    else
        w.kind = WeaponKind::kPhaser;
    return w;
}

// A weapon's hardpoints, the names its value lists, each maybe with its
// own arc in degrees after a comma (0x637238 to 0x637285).
std::vector<WeaponDefinition::Hardpoint> readHardpoints(std::string_view value, float fireArc) {
    // Degrees to half their radians, as a double (0x6eaf40).
    constexpr double kHalfDegree = 0.008726646192371845;
    std::vector<WeaponDefinition::Hardpoint> out;
    size_t i = 0;
    while (i < value.size()) {
        while (i < value.size() && (value[i] == ' ' || value[i] == '\t' || value[i] == '"'))
            ++i;
        size_t j = i;
        while (j < value.size() && value[j] != ' ' && value[j] != '\t' && value[j] != '"')
            ++j;
        if (j > i) {
            const std::string_view token = value.substr(i, j - i);
            WeaponDefinition::Hardpoint h;
            const size_t comma = token.find(',');
            h.name = std::string(token.substr(0, comma));
            h.halfArc = comma == std::string_view::npos ? float(double(fireArc) * kHalfDegree)
                                                        : float(double(odfReal(token.substr(comma + 1))) * kHalfDegree);
            out.push_back(h);
        }
        i = j;
    }
    return out;
}

} // namespace

CombatDefinition readCombatDefinition(const GameFiles &files, const OdfObject &craft) {
    CombatDefinition d;
    d.hasHull = flag(craft, "hasHull", false);
    d.hasShields = flag(craft, "hasShields", false);
    d.hasEngines = flag(craft, "hasEngines", false);
    d.hasSensors = flag(craft, "hasSensors", false);
    d.hasWeapons = flag(craft, "hasWeapons", false);
    if (const std::string *v = craft.table.find("hullLevel"))
        d.hullLevel = odfInteger(*v);
    if (const std::string *v = craft.table.find("shieldsLevel"))
        d.shieldsLevel = odfInteger(*v);
    d.shieldRechargeRateModifier = real(craft, "shieldRechargeRateModifier", 1);
    d.shieldDisableTime = real(craft, "shieldDisableTime", -1);
    d.hullPlating = flag(craft, "hasHullPlating", false);
    d.randomSystemDamage = flag(craft, "receivesRandomSystemDamage", true);
    d.photonHullDamageReduction = real(craft, "photonHullDamageReduction", 1);
    d.repairRate = real(craft, "repairRate", 0);
    d.starbase = flag(craft, "is_starbase", false);
    if (const std::string *v = craft.table.find("numberOfPhaserBeams"))
        d.phaserBeams = odfInteger(*v);
    d.energyReplenish = real(craft, "weaponsEnergyReplenishRate", d.energyReplenish);
    d.poolDiminish = real(craft, "weaponPoolDiminishRate", d.poolDiminish);
    d.energyPerPulse = real(craft, "energyPerPulsePhaser", d.energyPerPulse);
    for (int n = 1;; ++n) {
        const std::optional<std::string> name = quoted(craft, "weapon" + std::to_string(n));
        if (!craft.table.find("weapon" + std::to_string(n)))
            break;
        if (!name)
            continue;
        if (OdfObject o; !files.readOdf(*name, o) && !o.files.empty() &&
                         text::toLower(quoted(o, "classLabel").value_or("")) == "cloakingdevice")
            d.cloak = true;
        if (std::optional<WeaponDefinition> w = readWeapon(files, *name)) {
            if (const std::string *hp = craft.table.find("weaponHardpoints" + std::to_string(n)))
                w->hardpoints = readHardpoints(*hp, w->fireArc);
            d.weapons.push_back(*w);
        }
    }
    return d;
}

CraftCombat makeCombat(const CombatDefinition &d, const CombatSettings &s) {
    CraftCombat c;
    const auto at = [](ShipSystem &sys, bool present, float max) {
        sys.present = present;
        sys.max = present ? max : 0;
        sys.current = sys.max;
    };
    const float hull = hullHitPoints(d.hullLevel, s);
    at(c.hull, d.hasHull, hull);
    // The others' health is the hull's share (0x488b50), or the base
    // hull's with none.
    const float other = (d.hasHull ? hull : s.baseHullHitPoints) * s.percentOfHullHPs;
    at(c.shields.system, d.hasShields, other);
    at(c.engines, d.hasEngines, other);
    at(c.sensors, d.hasSensors, other);
    at(c.weapons, d.hasWeapons, other);
    if (d.hasShields) {
        c.shields.level = d.shieldsLevel;
        c.shields.maxHitPoints = shieldHitPoints(d.shieldsLevel, s);
        c.shields.hitPoints = c.shields.maxHitPoints;
        c.shields.rechargeModifier = d.shieldRechargeRateModifier;
        c.shields.disableTime = d.shieldDisableTime >= 0 ? d.shieldDisableTime : s.timeShieldsDown;
    }
    c.cooldown.assign(d.weapons.size(), 0);
    c.fired.assign(d.weapons.size(), 0);
    return c;
}

namespace {

// The shields' damage (0x48fa20): what of `amount` gets through.
float shieldDamage(CraftCombat &c, const Hit &hit, float amount, const CombatSettings &s, ProgramRandom &random) {
    Shields &sh = c.shields;
    if (sh.down || sh.system.disabled)
        return amount;
    float absorbed = 0;
    if (hit.kind != 2) {
        // The power to the shields at a third or more turns damage away; less lets more through (0x6b92c0).
        if (c.energy < 1.0f / 3)
            amount *= 0.1f / c.energy * s.shieldEnergyDamagePenaltyModifier + 1;
        else
            amount -= c.energy * 1.25f * s.shieldEnergyDamageBonusModifier * amount; // 0x6b0aa0
        if (amount > sh.maxHitPoints) {
            absorbed = sh.maxHitPoints;
        } else {
            // A bleed (0x48f940): likelier the further down they are.
            const float down = 1 - sh.hitPoints / sh.maxHitPoints;
            const float chance = down * down + s.shieldBleedBasePercent;
            const float draw = random.real(1);
            const float share = draw <= chance ? s.shieldBleedHullDamagePercent : 1;
            absorbed = sh.system.performance(s) * share * amount;
        }
    } else if (hit.system == 0) {
        absorbed = sh.system.performance(s) * s.subsystemTargetingHullBleedModifier * amount;
    }
    if (sh.hitPoints < absorbed)
        absorbed *= 0.5f;
    sh.hitPoints -= s.shieldsAbsorb * absorbed;
    return amount - absorbed;
}

ShipSystem *systemNumbered(CraftCombat &c, int32_t n) {
    switch (n) {
    case 0:
        return c.hull.present ? &c.hull : nullptr;
    case 1:
        return c.shields.system.present ? &c.shields.system : nullptr;
    case 2:
        return c.engines.present ? &c.engines : nullptr;
    case 3:
        return c.sensors.present ? &c.sensors : nullptr;
    case 4:
        return c.weapons.present ? &c.weapons : nullptr;
    default:
        return nullptr;
    }
}

} // namespace

HitResult takeHit(CraftCombat &c, const CombatDefinition &d, const Hit &hit, int32_t targetTeam, int32_t attackerTeam,
                  bool spared, const CombatSettings &s, const HitRules &rules, ProgramRandom &random) {
    HitResult r;
    if (!(hit.amount > 0))
        return r;
    r.taken = true;
    float amount = hit.amount;
    const auto retried = [&] {
        return std::min(float(rules.retries) * s.retryMissionDifficultyIncrement, s.retryMissionDifficultyCap);
    };
    if (attackerTeam == rules.playerTeam || targetTeam == rules.playerTeam) {
        if (targetTeam == rules.playerTeam) {
            amount = s.spPlayerDamageModifier * amount * (1 - retried());
            if (rules.difficulty == 1)
                amount *= s.easyDamage;
            else if (rules.difficulty == 2)
                amount *= s.hardDamage;
        } else {
            amount = s.spAIDamageModifier * amount * (1 + retried());
        }
    }
    // Craft's own damage (0x4a4ee0): the shields first, a photon's share
    // of it put back after.
    Hit taken = hit;
    taken.amount = amount;
    bool photonShare = false;
    if (c.shields.system.present) {
        if (hit.weapon == 2) {
            taken.amount = s.photonShieldDamageModifier * taken.amount;
            photonShare = true;
        }
        const float before = c.shields.hitPoints;
        amount = shieldDamage(c, taken, taken.amount, s, random);
        r.shieldsTook = before - c.shields.hitPoints;
    }
    if (d.hullPlating && hit.kind != 2 && c.energy > 1.0f / 3)
        amount -= (c.energy - 1.0f / 3) * 2.14286f * s.polarizedHullPlatingDamageReduction * amount; // 0x6bcaac
    if (!(amount > 0))
        return r;
    if (hit.weapon == 1) {
        amount *= s.phaserHullDamageModifier;
    } else if (hit.weapon == 2) {
        if (photonShare)
            amount /= s.photonShieldDamageModifier;
        amount = amount * s.photonHullDamageModifier * d.photonHullDamageReduction;
    }
    // The hull's (0x4a5740), which draws nothing for one spared: a random system may take a share first.
    if (!c.hull.present || spared)
        return r;
    float toHull = s.damageAppliedToHull * amount;
    int32_t system = -1;
    float toSystem = 0;
    if (hit.kind == 2) {
        if (hit.system != 0) {
            system = hit.system;
            toSystem = amount;
            toHull = 0;
        } else {
            toHull = amount;
        }
    } else if (d.randomSystemDamage) {
        const float draw = random.real(1);
        if (draw <= s.randomSystemDamageFrequency) {
            toSystem = random.real(s.damageAppliedToSystem) * amount;
            // One of the four with a system there, drawn again until one is (0x4a56b0).
            static constexpr int32_t kPicks[] = {1, 4, 2, 3};
            for (int tries = 0; tries < 64; ++tries) {
                const int32_t n = kPicks[random.below(4)];
                if (systemNumbered(c, n)) {
                    system = n;
                    break;
                }
            }
        }
    }
    if (system >= 0) {
        r.systemHit = system;
        if (ShipSystem *sys = systemNumbered(c, system))
            toHull += sys->damage(toSystem, s);
    }
    if (toHull > 0) {
        const float before = c.hull.current;
        c.hull.damage(toHull, s);
        r.hullTook = before - c.hull.current;
        r.killed = c.hull.current == 0;
    }
    return r;
}

void rechargeShields(CraftCombat &c, float dt, float now, const CombatSettings &s) {
    Shields &sh = c.shields;
    if (!sh.system.present || sh.system.disabled)
        return;
    // The rate (0x48f860).
    float attacked = 1;
    if (!sh.down && now - c.lastAttacked < 1)
        attacked = s.shieldUnderAttackRechargeModifier;
    const float base = float(sh.level) / 2000 * s.baseShieldRechargeRate * s.baseShieldRechargeRateWeight +
                       (1 - s.baseShieldRechargeRateWeight) * s.baseShieldRechargeRate;
    const float fraction = sh.down ? 0 : sh.hitPoints / sh.maxHitPoints;
    const float weight = std::max(fraction, s.minShieldFractionWeight);
    sh.rate = sh.system.performance(s) * (s.shieldRechargeEnergyWeight * c.energy) * (1 - weight) * base * attacked *
              sh.rechargeModifier;
    const float add = sh.rate * dt;
    if (sh.hitPoints < 0 && !sh.down) {
        sh.hitPoints = -sh.disableTime;
        sh.down = true;
        return;
    }
    sh.hitPoints += add;
    if (sh.down) {
        if (sh.hitPoints / sh.maxHitPoints >= s.shieldsOnlineThreshold)
            sh.down = false;
    } else if (sh.hitPoints > sh.maxHitPoints) {
        sh.hitPoints = sh.maxHitPoints;
    }
}

void repairSystems(CraftCombat &c, const CombatDefinition &d, float dt, const CombatSettings &s) {
    if (!c.autoRepair)
        return;
    ShipSystem *systems[] = {&c.hull, &c.shields.system, &c.engines, &c.sensors, &c.weapons};
    float lacking = 0;
    for (ShipSystem *sys : systems)
        lacking += sys->missing();
    const float budget = dt * d.repairRate;
    const float amount = budget < lacking ? budget : lacking;
    if (amount == 0)
        return;
    for (ShipSystem *sys : systems)
        if (const float m = sys->missing(); m > 0)
            sys->repair(m / lacking * amount, s);
}

float beamDamage(const WeaponDefinition &w, float held, float distanceSquared, float reach, const CombatSettings &s) {
    float damage = w.weaponDamage * s.phaserDamageMultiplier;
    damage = (held * s.phaserIntensityDamageModifier + 1) * damage;
    // Each bound is passed over at its own value (0x5e0cad, 0x5e0ce9),
    // so one met exactly falls to the quarter's.
    const float over = distanceSquared / (reach * reach);
    if (over < 0.25f)
        return s.damageDistanceFull * damage;
    if (over > 0.25f && over < 0.5f)
        return s.damageDistance3quarter * damage;
    if (over > 0.5f && over < 0.75f)
        return s.damageDistanceHalf * damage;
    return s.damageDistanceQuarter * damage;
}

bool stepWeaponsEnergy(CraftCombat &c, const CombatDefinition &d, float dt, const CombatSettings &s) {
    if (c.weapons.disabled) {
        c.weaponsEnergy = 0;
        return false;
    }
    if (c.beamsFiring) {
        c.weaponsEnergy -= s.weaponsDiminish * d.poolDiminish * dt;
        if (!(c.weaponsEnergy > 0)) {
            c.beamsFiring = false;
            c.pulsesFiring = false;
            c.weaponsEnergy = 0;
            return false;
        }
        return true;
    }
    if (c.weaponsEnergy < 1) {
        // Its performance (vfunc +0x10), its share of the craft's power
        // ([+0x1bc]+0x10, a third as STL12's crafts keep it) and the rate.
        const float performance = c.weapons.present ? c.weapons.performance(s) : 1;
        c.weaponsEnergy += performance * c.energy * d.energyReplenish * dt;
        if (c.weaponsEnergy > 1)
            c.weaponsEnergy = 1;
    }
    return true;
}

bool beamsMayFire(float energy, bool ai, const CombatSettings &s) {
    return (!ai || energy > s.aiEnergyThreshold) && energy > s.minWeaponEnergyToFirePhasers;
}

double hardpointAngle(const std::array<float, 3> &axis, const std::array<float, 3> &way) {
    const auto none = [](const std::array<float, 3> &v) { return v[0] == 0 && v[1] == 0 && v[2] == 0; };
    if (none(way) || none(axis))
        return 0;
    const auto dot = float(double(way[0]) * axis[0] + double(way[2]) * axis[2] + double(way[1]) * axis[1]);
    const double wayLength = double(way[0]) * way[0] + double(way[1]) * way[1] + double(way[2]) * way[2];
    const double axisLength = double(axis[0]) * axis[0] + double(axis[1]) * axis[1] + double(axis[2]) * axis[2];
    const auto size = float(std::sqrt(double(dot) * dot / (axisLength * wayLength)));
    const float cosine = (dot < 0 ? -1.0f : 1.0f) * size;
    if (cosine <= -1)
        return 3.1415927410125732; // a float's pi (0x6ad428)
    if (cosine < 1)
        return maths::acos(double(cosine));
    return 0;
}

bool pulsesMayFire(float energy, const CombatDefinition &d) {
    return energy > d.energyPerPulse && d.phaserBeams > 0;
}

bool withinReach(float reach, float ownRadius, float targetRadius, float distanceSquared) {
    const float r = reach + ownRadius + targetRadius;
    return distanceSquared < r * r;
}

bool passesWithin(const std::array<float, 3> &from, const std::array<float, 3> &to, const std::array<float, 3> &centre,
                  float radius) {
    double way2 = 0;
    double along = 0;
    for (size_t i = 0; i < 3; ++i) {
        const double w = double(to[i]) - from[i];
        way2 += w * w;
        along += w * (double(centre[i]) - from[i]);
    }
    const double share = way2 > 0 ? std::clamp(along / way2, 0.0, 1.0) : 0.0;
    double d2 = 0;
    for (size_t i = 0; i < 3; ++i) {
        const double d = double(from[i]) + (double(to[i]) - from[i]) * share - centre[i];
        d2 += d * d;
    }
    return d2 <= double(radius) * radius;
}

double weaponSeconds(float dt, float weaponsPower, const CombatSettings &s) {
    if (!(dt > 0))
        return dt;
    return (double(s.weaponRateBoost) * double(weaponsPower) + 1) * double(dt);
}

float pulseWait(float left, double seconds) {
    return float(double(left > 0 ? left : 0) - seconds);
}

float pulseDelay(const WeaponDefinition &w, ProgramRandom &random) {
    return float((double(random.real(0.05f)) + 1) * double(w.shotDelay));
}

} // namespace reluva::stlegacy
