// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/engagement.h"

#include <algorithm>
#include <bit>

namespace reluva::zero {

namespace {

// FNV-1a, a value at a time.
class Digest {
public:
    void add(uint32_t value) { _hash = (_hash ^ value) * 0x01000193u; }
    void add(int value) { add(uint32_t(value)); }
    void add(float value) { add(std::bit_cast<uint32_t>(value)); }
    void add(const gfx::Vec3 &value) {
        for (const float each : value)
            add(each);
    }
    uint32_t value() const { return _hash; }

private:
    uint32_t _hash = 0x811c9dc5u;
};

} // namespace

Engagement::Engagement(const Catalog &catalog, const Battlefield &field, const MissionSetup &setup, size_t file,
                       const Rules &rules)
    : _field(field), _book(catalog), _battle(_book, field.world(), rules.seed),
      _conquest(_battle, field, setup, file, rules.seed + 1), _statistics(_battle, _conquest),
      _fixtures(_battle, _book, field, _conquest, setup, file),
      _minds(_battle, field, _conquest, rules.skills, rules.seed + 2) {
    _battle.setWater(field.water());
    _battle.setFlyHeights(setup.minFlyHeight, setup.maxFlyHeight, setup.maxPlayerFlyHeight);
    _battle.setFriendlyFire(rules.friendlyFire);
    _conquest.setMostComputers(rules.mostComputers);
}

int Engagement::seat(int character) {
    if (character < 0)
        return -1;
    auto it = std::find_if(_people.begin(), _people.end(), [](const Person &each) { return each.character < 0; });
    if (it == _people.end())
        it = _people.emplace(_people.end());
    *it = {};
    it->character = character;
    it->orders.team = _conquest.character(character).team;
    return int(it - _people.begin());
}

int Engagement::addPerson(int team) {
    return seat(_conquest.addPlayer(team));
}

int Engagement::join(int team) {
    const int character = _conquest.join(team);
    _statistics.forget(character);
    return seat(character);
}

void Engagement::leave(int person) {
    Person &who = _people[size_t(person)];
    if (who.character < 0)
        return;
    _conquest.leave(who.character);
    who = {};
}

Fighter *Engagement::fighterOf(int person) {
    const int fighter = _people[size_t(person)].fighter;
    return fighter < 0 ? nullptr : _battle.fighter(fighter);
}

void Engagement::choose(const Person &person) {
    const Orders &orders = person.orders;
    const Character &who = _conquest.character(person.character);
    if (who.fighter >= 0 || _conquest.winner() != 0)
        return;
    if ((orders.team == 1 || orders.team == 2) && orders.team != who.team)
        _conquest.changeSides(person.character, orders.team);
    if (orders.ready && _conquest.isUnit(who.team, orders.unit)) {
        if (!who.ready || who.unit != orders.unit || who.post != orders.post)
            _conquest.choose(person.character, orders.unit, orders.post);
    } else if (who.ready) {
        _conquest.withdraw(person.character);
    }
}

void Engagement::obey(Person &person) {
    Fighter *fighter = person.fighter < 0 ? nullptr : _battle.fighter(person.fighter);
    if (!fighter)
        return;
    if (person.orders.dying && fighter->body.alive()) {
        constexpr float kSurely = 1e6f;
        std::array<float, kHealthTypes> scales{};
        scales.fill(1);
        _battle.hurt(*fighter, kSurely, scales, 1, fighter->id, {});
    }
    fighter->controls = person.orders.controls;
}

void Engagement::takeChoices() {
    for (const Person &person : _people)
        if (person.character >= 0)
            choose(person);
}

void Engagement::update(float seconds) {
    takeChoices();
    for (Person &person : _people)
        obey(person);
    if (_help)
        _help(_battle, seconds);
    _battle.update(seconds);
    _events = _battle.takeEvents();
    _conquest.update(seconds, _events);
    _fixtures.update(seconds);
    _news = _conquest.takeEvents();
    _statistics.update(seconds, _events, _news);
    _minds.update(seconds, _events, _news);
    for (Person &person : _people) {
        if (person.character < 0)
            continue;
        if (const int now = _conquest.character(person.character).fighter; now >= 0 && now != person.fighter) {
            person.fighter = now;
            person.camera.reset();
        }
        Fighter *fighter = person.fighter < 0 ? nullptr : _battle.fighter(person.fighter);
        if (!fighter)
            continue;
        const bool inside = person.orders.firstPerson && fighter->body.alive();
        if (const Vehicle *in = _battle.vehicleOf(*fighter))
            person.camera.ride(seconds, *in, *_battle.seatOf(*fighter), _field.world(), inside);
        else
            person.camera.update(seconds, *fighter, _field.world(), inside);
        fighter->aimFrom = person.camera.eye();
    }
}

uint32_t Engagement::checksum() const {
    Digest out;
    for (const auto &fighter : _battle.fighters()) {
        out.add(fighter->id);
        out.add(fighter->body.place());
        out.add(fighter->body.yaw());
        out.add(fighter->body.health());
        out.add(fighter->vehicle);
    }
    for (const auto &vehicle : _battle.vehicles()) {
        out.add(vehicle->id());
        out.add(vehicle->place());
        out.add(vehicle->health());
    }
    for (const Shot &shot : _battle.shots())
        out.add(shot.place);
    for (const Team &team : _conquest.teams())
        out.add(team.reinforcements);
    for (const CommandPost &post : _conquest.posts())
        out.add(post.team());
    out.add(int(_conquest.characters().size()));
    return out.value();
}

} // namespace reluva::zero
