// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A nebula's effects on the ships in it (0x43d060, 0x449ac0). See
// docs/engines/storm3d/games/armada/systems/combat.md.

#include "common/text.h"
#include "engines/storm3d/play/mission_view.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace reluva::storm3d {

namespace {

// HIGHEST_QUADTREE_GRID_RESOLUTION: the cells a nebula marks are 50 across.
constexpr float kCell = 50;
// A system a nebula takes out is back a second after the ship's left
// (0x5560f0, 0x4642c0).
constexpr float kBackAfter = 1;

} // namespace

void MissionView::readNebulae(const BznMap &map) {
    _nebulae.clear();
    _nebulaKinds = {};
    const Odf::Loader loader = odfLoader();
    std::array<bool, 6> read{};
    for (size_t i = 0; i < map.objects.size(); ++i) {
        const BznMap::Object &o = map.objects[i];
        Odf def;
        if (def.load(o.odf + ".odf", loader) || !text::equalsIgnoreCase(def.string("classLabel"), "nebula_obj"))
            continue;
        // Its type by its definition's name, mnebula1 to 5; any other is 5
        // (0x449712's table 0x5edc50).
        int kind = 5;
        const std::string name = text::toLower(o.odf);
        if (name.size() == 8 && name.starts_with("mnebula") && name[7] >= '1' && name[7] <= '5')
            kind = name[7] - '0';
        Nebula n;
        n.kind = kind;
        n.at = o.position;
        n.radius = float(def.number("effectRadius"));
        n.object = i;
        _nebulae.push_back(n);
        if (read[size_t(kind)])
            continue;
        read[size_t(kind)] = true;
        NebulaKind &k = _nebulaKinds[size_t(kind)];
        k.weapons = def.number("disableWeapons") != 0;
        k.shields = def.number("disableShields") != 0;
        k.crew = def.number("disableCrew") != 0;
        k.sensors = def.number("disableSensors") != 0;
        k.cloak = def.number("disableCloak") != 0;
        k.hide = def.number("hideContents") != 0;
        k.damage = float(def.number("damageValue"));
        k.variance = float(def.number("damageVariance"));
        k.crewCost = {float(def.number("damageCrewModifier")), float(def.number("damageHullModifier")),
                      float(def.number("damageThreshold"))};
        k.regen = float(def.number("regenValue"));
        k.clear = def.number("clearEffects") != 0;
        k.speedBy = float(def.number("craft_speed_coefficient", 1));
        k.speedMost = float(def.number("craft_speed_limit", -1));
    }
}

bool MissionView::notVeiled(size_t unit, size_t target) const {
    if (target >= _veiled.size() || !_veiled[target])
        return true;
    const int slot = unit < _scene.units().size() ? _scene.units()[unit].slot : -1;
    return slot >= 0 && slot < 32 && target < _veiledSeenBy.size() && (_veiledSeenBy[target] >> slot & 1u);
}

void MissionView::runNebulae(double seconds) {
    const std::vector<MapScene::Unit> &units = _scene.units();
    const BznMap &map = _scene.map();
    const size_t n = units.size();
    _veiled.assign(n, false);
    _veils.assign(n, 0);
    _veiledSeenBy.assign(n, 0);
    _speedBy.assign(n, 1);
    _speedMost.assign(n, -1);
    _nebulaKindsIn.resize(n, 0);
    for (Nebula &neb : _nebulae)
        if (neb.object < _mapObjects.size())
            neb.at = _mapObjects[neb.object].second;
    // A unit is in a nebula when the middle of its cell, on the plane y = 0,
    // is within the nebula's effectRadius of it (0x43ccc0).
    auto inKind = [&](const gfx::Vec3 &at, int kind) {
        const float cx = map.area[0] + (std::floor((at[0] - map.area[0]) / kCell) + 0.5f) * kCell;
        const float cz = map.area[4] + (std::floor((at[2] - map.area[4]) / kCell) + 0.5f) * kCell;
        return std::any_of(_nebulae.begin(), _nebulae.end(), [&](const Nebula &neb) {
            return neb.kind == kind && std::hypot(cx - neb.at[0], neb.at[1], cz - neb.at[2]) <= neb.radius;
        });
    };
    // Each hiding nebula counts one on every cell it takes (0x43ce65).
    auto veilsOver = [&](const gfx::Vec3 &at) {
        const float cx = map.area[0] + (std::floor((at[0] - map.area[0]) / kCell) + 0.5f) * kCell;
        const float cz = map.area[4] + (std::floor((at[2] - map.area[4]) / kCell) + 0.5f) * kCell;
        return int(std::count_if(_nebulae.begin(), _nebulae.end(), [&](const Nebula &neb) {
            return _nebulaKinds[size_t(neb.kind)].hide &&
                   std::hypot(cx - neb.at[0], neb.at[1], cz - neb.at[2]) <= neb.radius;
        }));
    };
    // A critical its damage lands destroys it, as a weapon's does.
    std::vector<size_t> killed;
    for (size_t i = 0; i < n && i < _vitals.size() && i < _dead.size(); ++i) {
        uint8_t in = 0;
        if (!_dead[i] && !_nebulae.empty())
            for (int kind = 1; kind <= 5; ++kind)
                if (inKind(units[i].at, kind))
                    in |= uint8_t(1u << kind);
        Combat::Vitals &v = _vitals[i];
        // Its shields as they were coming in, given back as it leaves; their
        // generator off a second more (0x4626be).
        bool shieldsOff = false;
        for (int kind = 1; kind <= 5; ++kind)
            if ((in & (1u << kind)) && _nebulaKinds[size_t(kind)].shields && !_nebulaKinds[size_t(kind)].clear)
                shieldsOff = true;
        if (!shieldsOff && v.heldShields >= 0 && (_nebulaKindsIn[i] & ~in)) {
            v.shields = std::max(v.shields, v.heldShields);
            v.heldShields = -1;
        }
        _nebulaKindsIn[i] = in;
        for (int kind = 1; kind <= 5; ++kind) {
            if (!(in & (1u << kind)))
                continue;
            const NebulaKind &k = _nebulaKinds[size_t(kind)];
            // clearEffects takes off every effect, those just put on too
            // (0x449c9a).
            if (k.clear) {
                if (i < _effects.size())
                    _effects[i] = Effects{};
            } else {
                if (k.weapons)
                    Combat::disable(v, Combat::kWeapons, kBackAfter);
                if (k.shields)
                    Combat::disable(v, Combat::kShieldGenerator, kBackAfter, true);
                if (k.crew)
                    Combat::disable(v, Combat::kLifeSupport, kBackAfter);
                if (k.sensors)
                    Combat::disable(v, Combat::kSensors, kBackAfter);
            }
            // Cloaked, its cloak's knocked out; it may cloak again, to be
            // knocked out again (0x46dfd0).
            if (k.cloak && i < _cloaked.size() && _cloaked[i]) {
                _cloaked[i] = false;
                _scene.setCloaked(i, false);
                _running.erase(std::pair{i, std::string("cloakingdevice")});
                _running.erase(std::pair{i, std::string("phasecloakdevice")});
            }
            if (k.hide) {
                _veiled[i] = true;
                _veils[i] = veilsOver(units[i].at);
            }
            // Its damage a second, give or take its variance, as a hit
            // (0x449d60).
            if (k.damage != 0 && seconds > 0) {
                _roll = _roll * 1664525u + 1013904223u;
                const float spread = float(_roll >> 8) / float(1u << 23) - 1;
                _roll = _roll * 1664525u + 1013904223u;
                const float where = float(_roll >> 8) / float(1u << 24);
                Combat::hit(v, harm(i, (k.damage + spread * k.variance) * float(seconds)), k.crewCost, where);
                if (!v.alive())
                    killed.push_back(i);
            }
            if (k.regen != 0 && v.alive() && !v.derelict())
                v.shields = std::min(v.maxShields, v.shields + k.regen * float(seconds));
            // The least of its nebulae's coefficients and limits (0x465560).
            _speedBy[i] = std::min(_speedBy[i], k.speedBy);
            if (k.speedMost >= 0)
                _speedMost[i] = _speedMost[i] < 0 ? k.speedMost : std::min(_speedMost[i], k.speedMost);
        }
    }
    for (size_t i : killed)
        if (!_dead[i])
            destroy(i, -1);
    // A hidden unit is seen by a side with one within its sensors' reach on
    // a cell as many hiding nebulae take: a unit's sight marks the cells
    // about it whose count is its own cell's (0x444660), and none where
    // there's no nebula marks a cell where there is.
    for (size_t t = 0; t < n; ++t) {
        if (!_veiled[t])
            continue;
        for (size_t m = 0; m < n && m < _dead.size(); ++m)
            if (!_dead[m] && units[m].slot >= 0 && units[m].slot < 32 && _veils[m] == _veils[t] &&
                std::hypot(units[m].at[0] - units[t].at[0], units[m].at[2] - units[t].at[2]) <= scanOf(m))
                _veiledSeenBy[t] |= 1u << units[m].slot;
    }
    for (size_t i = 0; i < n && i < _cloaked.size(); ++i)
        if (units[i].slot != _slot && !allied(_slot, units[i].slot))
            _scene.setCloaked(i, _cloaked[i] ||
                                     (_veiled[i] && !(_slot >= 0 && _slot < 32 && (_veiledSeenBy[i] >> _slot & 1u))));
}

} // namespace reluva::storm3d
