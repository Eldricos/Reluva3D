// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/statistics.h"

#include "engines/zero/battle/vectors.h"

#include <algorithm>

namespace reluva::zero {

namespace {

constexpr double kSpree = 5;    // seconds
constexpr float kWeak = 0.25f;  // of all their health (0x4f896a)
constexpr float kNearly = 0.1f; // the same (0x4f7d96)
constexpr float kPlace = 10;    // metres (0x4f7c22)

} // namespace

Statistics::Statistics(const Battle &battle, const Conquest &conquest) : _battle(battle), _conquest(conquest) {
}

void Statistics::update(float seconds, const std::vector<BattleEvent> &events, const std::vector<ConquestEvent> &news) {
    // A player can come later than the rest.
    _records.resize(_conquest.characters().size());
    _tracked.resize(_records.size());
    for (CharacterRecord &record : _records)
        record.victims.resize(_records.size());
    _time += double(seconds);
    for (const ConquestEvent &event : news) {
        if (event.kind == ConquestEvent::Kind::kOver)
            _over = true;
        if (!_over && event.kind == ConquestEvent::Kind::kDied)
            takeDeath(event);
    }
    if (_over)
        return;
    for (const BattleEvent &event : events) {
        const int by = _conquest.characterOf(event.by);
        if (by < 0)
            continue;
        if (event.kind == BattleEvent::Kind::kImpact && event.fighter >= 0 && event.head)
            ++_records[size_t(by)].headShots;
        const Vehicle *what =
            event.kind == BattleEvent::Kind::kVehicleBroken ? _battle.vehicle(event.vehicle) : nullptr;
        if (what && !what->type().isBuilding())
            ++_records[size_t(by)].vehicles;
    }
    for (int i = 0; i < int(_records.size()); ++i)
        if (const Fighter *fighter = _conquest.fighterOf(i); fighter && fighter->body.alive())
            follow(seconds, i, *fighter);
}

void Statistics::forget(int character) {
    if (size_t(character) >= _records.size())
        return;
    _records[size_t(character)] = {};
    _tracked[size_t(character)] = {};
    for (CharacterRecord &record : _records) {
        record.victims.resize(_records.size());
        record.victims[size_t(character)] = 0;
    }
}

// (0x4f8900, 0x4f8b00, 0x4f8bf0)
void Statistics::takeDeath(const ConquestEvent &event) {
    if (event.by >= 0) {
        CharacterRecord &killer = _records[size_t(event.by)];
        Tracked &tracked = _tracked[size_t(event.by)];
        ++killer.victims[size_t(event.character)];
        if (!_battle.areFriends(_conquest.character(event.by).team, event.team)) {
            killer.weakKills += tracked.health < kWeak;
            killer.bestStreak = std::max(killer.bestStreak, ++killer.streak);
            tracked.kills.push_back(_time);
            while (tracked.kills.front() < _time - kSpree)
                tracked.kills.pop_front();
            killer.bestSpree = std::max(killer.bestSpree, int(tracked.kills.size()));
        }
    }
    _records[size_t(event.character)].streak = 0;
    _records[size_t(event.character)].life = 0;
    _tracked[size_t(event.character)].nearlyDead = false;
}

// (0x4efc00)
void Statistics::follow(float seconds, int number, const Fighter &fighter) {
    CharacterRecord &record = _records[size_t(number)];
    Tracked &tracked = _tracked[size_t(number)];
    tracked.health = fighter.body.health() / fighter.body.type().maxHealth;
    if (tracked.health < kNearly)
        tracked.nearlyDead = true;
    else if (tracked.nearlyDead && tracked.health >= 1) {
        tracked.nearlyDead = false;
        ++record.escapes;
    }
    record.life += seconds;
    record.longestLife = std::max(record.longestLife, record.life);

    const Vehicle *in = _battle.vehicleOf(fighter);
    const gfx::Vec3 place = in ? in->place() : fighter.body.place();
    if (length(minus(place, tracked.place)) > kPlace) {
        tracked.place = place;
        record.stay = 0;
    } else {
        record.stay += seconds;
        record.longestStay = std::max(record.longestStay, record.stay);
    }

    record.classes[fighter.body.type().name] += seconds;
    if (const Seat *seat = _battle.seatOf(fighter)) {
        record.vehicleTimes[in->type().name] += seconds;
        if (seat->held[0] >= 0)
            record.weapons[seat->guns[size_t(seat->held[0])].weapon.type().name] += seconds;
    } else if (const Weapon *weapon = fighter.shown()) {
        record.weapons[weapon->type().name] += seconds;
    }
}

int Statistics::nemesisOf(int character) const {
    int worst = -1;
    for (int i = 0; i < int(_records.size()); ++i) {
        const int times = _records[size_t(i)].victims[size_t(character)];
        if (times > (worst < 0 ? 0 : _records[size_t(worst)].victims[size_t(character)]))
            worst = i;
    }
    return worst;
}

int Statistics::baitOf(int character) const {
    const std::vector<int> &victims = _records[size_t(character)].victims;
    const auto most = std::max_element(victims.begin(), victims.end());
    return most == victims.end() || *most == 0 ? -1 : int(most - victims.begin());
}

std::string Statistics::favorite(const CharacterRecord::Times &times) {
    const auto longest =
        std::max_element(times.begin(), times.end(), [](const auto &a, const auto &b) { return a.second < b.second; });
    return longest == times.end() ? std::string() : longest->first;
}

} // namespace reluva::zero
