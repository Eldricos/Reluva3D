// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/repairs.h"

#include "engines/newworlds/game/ai_data.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace reluva::newworlds {

namespace {

constexpr double kTick = 0.05;
constexpr double kStep = 16384;    // repair energy a building spends on a step
constexpr double kDraw = 2048;     // the most it takes from the pool a tick
constexpr double kYardFill = 8192; // what a construction yard adds to the pool a tick
constexpr float kBlock = 16384;

} // namespace

Repairs::Repairs(World &world) : _world(world) {
}

void Repairs::advance(double seconds) {
    _clock += seconds;
    while (_clock >= kTick) {
        _clock -= kTick;
        tick();
    }
}

void Repairs::tick() {
    // The world is ours to change (world_ isn't const); units() only hands
    // out a const view, and looking each unit up by id would be O(n) apiece.
    auto &units = const_cast<std::vector<Unit> &>(_world.units());
    _types.resize(units.size());
    // The yards fill their sides' pools.
    for (size_t i = 0; i < units.size(); ++i) {
        const Unit &u = units[i];
        const CombatType *t = _types[i] = combatType(u.type);
        if (u.hp > 0 && u.built >= 1 && u.slot >= 0 && u.slot < 7)
            if (t && t->repair == 4)
                _pool[size_t(u.slot)] = std::min(kPoolCap, _pool[size_t(u.slot)] + kYardFill);
    }
    // The buildings draw on them, class 1 first.
    for (int cls = 1; cls <= 3; ++cls)
        for (size_t i = 0; i < units.size(); ++i) {
            const Unit &u = units[i];
            const CombatType *t = _types[i];
            if (!t || t->repair != cls || u.hp <= 0 || u.built < 1 || u.slot < 0 || u.slot >= 7)
                continue;
            State &s = _states[u.id];
            double &pool = _pool[size_t(u.slot)];
            const double take = std::min({kStep - s.stored, kDraw, pool});
            if (take > 0)
                s.stored += take, pool -= take;
        }
    // Each unit mends on its own (nothing here reads another's), so the
    // world's order serves as well as the ids' order.
    _alive.clear();
    for (size_t i = 0; i < units.size(); ++i) {
        Unit &u = units[i];
        _alive.push_back(u.id);
        const CombatType *t = _types[i];
        if (!t || t->repair == 4 || u.hp <= 0 || u.built < 1 || u.hp >= u.maxHp)
            continue;
        State &s = _states[u.id];
        const float skill = _skill ? _skill(u.id) : 0;
        if (t->repair >= 1 && s.stored > 0) {
            // A building with energy in hand: a step once it holds enough.
            if (s.stored >= kStep && u.maxHp - u.hp >= 1) {
                s.stored -= kStep;
                u.hp = std::min(u.maxHp, u.hp + std::trunc(2 * skill + 1));
            }
            continue;
        }
        if (s.countdown > 0) {
            --s.countdown;
            continue;
        }
        u.hp = std::min(u.maxHp, u.hp + 1);
        s.countdown = std::max(1, int(std::trunc(std::trunc(6400 / u.maxHp) / (2 * skill + 1))));
    }
    // Forget the units that are gone (the world keeps them in id order, so
    // this rarely sorts).
    if (!std::is_sorted(_alive.begin(), _alive.end()))
        std::sort(_alive.begin(), _alive.end());
    for (auto it = _states.begin(); it != _states.end();)
        it = std::binary_search(_alive.begin(), _alive.end(), it->first) ? std::next(it) : _states.erase(it);
}

float shieldedDamage(const Unit &target, float damage, const Fog *fog, float security) {
    const CombatType *t = combatType(target.type);
    if (!t || !t->shielded)
        return damage;
    if (fog && fog->has(int(target.x / kBlock), int(target.y / kBlock), Fog::kShielded, target.slot))
        damage = std::floor(damage / 2);
    return std::trunc(damage / (4 * security + 1));
}

void Repairs::syncState(save::Serializer &s) {
    s(_states)(_pool)(_clock);
}

} // namespace reluva::newworlds
