// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/script_effects.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace reluva::newworlds {

namespace {

constexpr float kBlock = 16384;
// The script objects' tick: the game's, 20 a second, with 16 of them a
// script second (docs/engines/newworlds/systems/game-tick.md#the-game-tick; meteors' periods and
// "standing" count in those), and
// their figures: the top-up every 63 ticks; a meteor's 30 points of damage
// to the one thing it hits; an area storm's 2 % chance a tick of a flash;
// the disease's rolls (out of 0-100): under 10 to catch it, under 4 to
// lose 10 health, under 60 to get 10 back (or be cured).
constexpr double kTick = 1.0 / 20;
constexpr double kTickScript = 1.0 / 16;
constexpr int kTopUpTicks = 63;
constexpr float kMeteorDamage = 30;
constexpr float kFlashChance = 0.02f;
constexpr int kCatch = 10;
constexpr int kWorse = 4;
constexpr int kRecover = 60;
constexpr int kHealthStep = 10;
constexpr int kWholeHealth = 256;
constexpr double kSparkLife = 2.4;
// A meteor (docs/engines/newworlds/systems/mission-scripts.md#meteors): from 40000 up, along (300, 400, -500)
// x its speed (0.5-1.5) a tick; on landing its impact (its debris thrown
// over 16 ticks, each 32 ticks long) lasts 47 ticks.
constexpr float kMeteorTop = 40000;
constexpr float kMeteorDrop = 500;

std::vector<std::string> words(const std::string &text) {
    std::istringstream in(text);
    std::vector<std::string> out;
    for (std::string w; in >> w;)
        out.push_back(w);
    return out;
}

std::pair<float, float> worldAt(int a, int b) {
    return {float(b) / 8 * kBlock, float(a) / 8 * kBlock};
}

} // namespace

ScriptEffects::ScriptEffects(int playerSlot, World &world, AiSides *ai, Economy *economy, const MissionScript *script)
    : _player(playerSlot), _world(world), _ai(ai), _economy(economy), _script(script) {
}

std::array<float, 4> ScriptEffects::zoneRect(const std::string &zone) const {
    if (!_script)
        return {0, 0, 0, 0};
    auto it = _script->zones.find(zone);
    if (it == _script->zones.end())
        return {0, 0, 0, 0};
    const auto [x0, y0] = worldAt(it->second[0], it->second[1]);
    const auto [x1, y1] = worldAt(it->second[2], it->second[3]);
    return {x0, y0, x1, y1};
}

int ScriptEffects::slotNamed(const std::string &side) const {
    if (side == "us" || (_ai && raceName(_ai->raceOf(_player)) == side))
        return _player;
    if (_ai)
        for (int slot : _ai->slotsNamed(side))
            return slot;
    return -1;
}

void ScriptEffects::apply(const std::string &verb, const std::string &args) {
    const std::vector<std::string> a = words(args);
    if ((verb == "give" || verb == "take") && a.size() == 2 && _economy) {
        const int amount = std::atoi(a[1].c_str());
        _economy->give(materialNamed(a[0]), verb == "give" ? amount : -amount);
    } else if (verb == "top-up") {
        _toppingUp = !(a.size() == 1 && a[0] == "off");
        _topUp = {};
        for (size_t i = 0; _toppingUp && i + 1 < a.size(); i += 2)
            if (const int m = materialNamed(a[i]); m >= 0)
                _topUp[size_t(m)] = std::atoi(a[i + 1].c_str());
    } else if (verb == "damage" && (a.size() == 2 || a.size() == 3)) {
        // A share of each unit's full strength (all: destroyed), of the
        // side named if there is one. A group is its label, or a type
        // name.
        const int only = a.size() == 3 ? slotNamed(a[2]) : -2;
        for (const Unit &u : _world.units())
            if ((u.label == a[0] || u.name == a[0]) && (only == -2 || u.slot == only))
                if (Unit *v = _world.unit(u.id))
                    v->hp = a[1] == "all" ? 0 : v->hp - v->maxHp * float(std::atoi(a[1].c_str())) / 100;
    } else if (verb == "beam-up" && a.size() == 1) {
        std::vector<int> gone;
        for (const Unit &u : _world.units())
            if (u.label == a[0]) {
                gone.push_back(u.id);
                _sparks.push_back({u.x, u.y, 2});
            }
        for (int id : gone)
            _world.remove(id);
        _beaming.push_back(a[0]);
    } else if (verb == "spawn" && a.size() >= 5) {
        const int slot = slotNamed(a[0]);
        if (slot < 0)
            return;
        const char race = _ai ? _ai->raceOf(slot) : 'F';
        const CombatType *type = typeNamed(a[1], race);
        if (!type)
            return;
        const auto [x, y] = worldAt(std::atoi(a[3].c_str()), std::atoi(a[4].c_str()));
        const int count = std::atoi(a[2].c_str());
        for (int n = 0; n < count; ++n) {
            const float angle = float(n) * 1.3f;
            const float r = n ? 2500.0f : 0.0f;
            const auto [sx, sy] = type->building
                                      ? std::pair{x, y}
                                      : _world.openSpot(x + maths::cos(angle) * r, y + maths::sin(angle) * r);
            spawnObject(_world, slot, race == '?' ? type->race : race, *type, sx, sy, a.size() > 5 ? a[5] : "", {},
                        slot == _player);
            _sparks.push_back({sx, sy, 2});
        }
    } else if (verb == "move" && a.size() >= 3) {
        Route r;
        r.loop = a.back() == "loop";
        for (size_t i = 1; i + 1 < a.size(); i += 2)
            r.points.push_back(worldAt(std::atoi(a[i].c_str()), std::atoi(a[i + 1].c_str())));
        for (const Unit &u : _world.units())
            if (u.label == a[0] && !u.building) {
                _routes[u.id] = r;
                _world.moveTo(u.id, r.points[0].first, r.points[0].second);
            }
    } else if ((verb == "meteors" || verb == "storm") && !a.empty()) {
        _storms.erase(
            std::remove_if(_storms.begin(), _storms.end(),
                           [&](const Storm &s) { return s.zone == a[0] && s.meteors == (verb == "meteors"); }),
            _storms.end());
        if (verb == "meteors" && a.size() > 1 && a[1] == "off")
            return;
        Storm s;
        s.zone = a[0];
        s.meteors = verb == "meteors";
        s.every = s.meteors ? std::max(kTickScript, std::atof(a[1].c_str())) : 0;
        _storms.push_back(s);
    } else if (verb == "infect") {
        _infecting = 1;
    } else if (verb == "cure") {
        _infecting = -1;
    }
}

std::vector<ScriptEvent> ScriptEffects::advance(double seconds) {
    std::vector<ScriptEvent> out;
    for (const std::string &g : _beaming)
        out.push_back({"beamed-up", {g}});
    _beaming.clear();
    for (Spark &s : _sparks)
        s.age += seconds;
    _sparks.erase(
        std::remove_if(_sparks.begin(), _sparks.end(), [](const Spark &s) { return s.age > s.flight + kSparkLife; }),
        _sparks.end());
    _clock += seconds;
    while (_clock >= kTick) {
        _clock -= kTick;
        tick(out);
    }
    return out;
}

void ScriptEffects::tick(std::vector<ScriptEvent> &out) {
    auto random01 = [&] {
        _random = _random * 1664525u + 1013904223u;
        return float(_random >> 8) / float(1u << 24);
    };
    // Top-up.
    if (_toppingUp && _economy && (_topUpClock += 1) >= kTopUpTicks) {
        _topUpClock = 0;
        const Stock st = _economy->stock();
        for (int m = 0; m < kMaterials; ++m)
            if (st[size_t(m)] < _topUp[size_t(m)])
                _economy->give(m, _topUp[size_t(m)] - st[size_t(m)]);
    }
    // Storms: a meteor (damage round where it falls) or a flash at a
    // random point of the zone.
    for (Storm &s : _storms) {
        if (s.meteors ? (s.clock += kTickScript) < s.every - 1e-9 : random01() >= kFlashChance)
            continue;
        s.clock = 0;
        const auto r = zoneRect(s.zone);
        const float x = r[0] + (r[2] - r[0]) * random01();
        const float y = r[1] + (r[3] - r[1]) * random01();
        Spark sp{x, y, s.meteors ? 0 : 1};
        sp.serial = _nextSpark++;
        if (s.meteors) {
            // Its flight down from 40000 at its speed.
            sp.speed = random01() + 0.5f;
            sp.ground = _world.terrain().heightAt ? _world.terrain().heightAt(x, y) : 0;
            sp.flight = std::max(0.0, double(kMeteorTop - sp.ground) / (kMeteorDrop * sp.speed)) * kTick;
        }
        _sparks.push_back(sp);
    }
    // Meteors landing: the one thing each falls on takes its damage.
    for (Spark &sp : _sparks) {
        if (sp.kind != 0 || sp.hit >= 0 || sp.age < sp.flight)
            continue;
        const Unit *hit = nullptr;
        float best = 1e30f;
        for (const Unit &u : _world.units()) {
            const float d = maths::hypot(u.x - sp.x, u.y - sp.y);
            if (u.hp > 0 && d < _world.radiusOf(u) && d < best) // (its size: its model's bounds radius)
                best = d, hit = &u;
        }
        sp.hit = hit ? hit->id : 0;
        if (hit) {
            _world.unit(hit->id)->hp -= kMeteorDamage;
            _struck.push_back(hit->id);
        }
    }
    // Routes: on to the next point when one is reached.
    for (auto it = _routes.begin(); it != _routes.end();) {
        Unit *u = _world.unit(it->first);
        if (!u) {
            it = _routes.erase(it);
            continue;
        }
        Route &r = it->second;
        if (!u->moving() && !u->firing) {
            const auto [px, py] = r.points[r.next];
            if (maths::hypot(u->x - px, u->y - py) < kBlock) {
                if (++r.next >= r.points.size()) {
                    if (!r.loop) {
                        it = _routes.erase(it);
                        continue;
                    }
                    r.next = 0;
                }
            }
            _world.moveTo(u->id, r.points[r.next].first, r.points[r.next].second);
        }
        ++it;
    }
    if (_infecting != 0)
        disease(out, int(random01() * 101));
    // Once a script second: zones, and what has stood how long.
    if ((_second += kTickScript) >= 1) {
        _second -= 1;
        zones(out);
        std::set<std::string> now;
        if (_economy)
            for (const ColonyStructure &c : _economy->structures())
                if (c.progress >= 1)
                    now.insert(c.type);
        for (const Unit &u : _world.units())
            if (u.slot == _player && u.building && !buildingType(u.name)) {
                now.insert(u.name);
                if (!u.label.empty())
                    now.insert(u.label);
            }
        for (auto it = _standing.begin(); it != _standing.end();)
            it = now.count(it->first) ? std::next(it) : _standing.erase(it);
        for (const std::string &w : now) {
            const int s = int(_standing[w] += 1);
            out.push_back({"standing", {w, std::to_string(s)}});
        }
    }
}

// The area monitors: who is in each zone (a side's units by race, ours by
// kind and as "ours", a group when all of it is there, and "any"), and
// the changes: inside when they come, outside when they've all gone (and,
// the first time, for those present elsewhere).
void ScriptEffects::zones(std::vector<ScriptEvent> &out) {
    if (!_script || _script->zones.empty())
        return;
    std::map<std::string, std::pair<int, int>> groups; // label: inside, all
    std::set<std::string> everywhere;
    for (const Unit &u : _world.units()) {
        if (u.building)
            continue;
        if (!u.label.empty())
            ++groups[u.label].second;
        everywhere.insert(u.slot == _player ? "ours" : raceName(u.side));
        if (u.slot == _player)
            everywhere.insert(u.name);
    }
    for (const auto &[zone, at] : _script->zones) {
        const auto r = zoneRect(zone);
        std::set<std::string> now;
        std::map<std::string, int> groupInside;
        for (const Unit &u : _world.units()) {
            if (u.building || u.x < r[0] || u.x > r[2] || u.y < r[1] || u.y > r[3])
                continue;
            now.insert("any");
            now.insert(u.slot == _player ? "ours" : raceName(u.side));
            if (u.slot == _player)
                now.insert(u.name);
            if (!u.label.empty())
                ++groupInside[u.label];
        }
        for (const auto &[label, n] : groupInside)
            if (n == groups[label].second)
                now.insert(label);
        std::set<std::string> &before = _inside[zone];
        for (const std::string &w : now)
            if (!before.count(w))
                out.push_back({"inside", {w, zone}});
        for (const std::string &w : before)
            if (!now.count(w))
                out.push_back({"outside", {w, zone}});
        if (!_zonesSeen) {
            for (const std::string &w : everywhere)
                if (!now.count(w))
                    out.push_back({"outside", {w, zone}});
            for (const auto &[label, n] : groups)
                if (!groupInside.count(label))
                    out.push_back({"outside", {label, zone}});
        }
        before = std::move(now);
    }
    _zonesSeen = true;
}

// The disease, a tick (docs/engines/newworlds/systems/mission-scripts.md#script-effects): the colony's plain crew
// (in its buildings and pools) visited one at a time, in turn. While it
// spreads, one who's well catches it on a roll under 10 (their health as
// it was kept), one who has it loses 10 on a roll under 4, and dies at
// none; once the cure has begun, one who has it gets 10 back on a roll
// under 60, up to what they had, then is cured. The percentage is of the
// crew when it began; the cure's end is when nobody has it.
void ScriptEffects::disease(std::vector<ScriptEvent> &out, int roll) {
    const int held = _economy ? _economy->crew() + _economy->pool() : 0;
    // The roster as the colony stands: newcomers well, the lost gone.
    while (int(_people.size()) < held)
        _people.push_back({});
    while (int(_people.size()) > held && !_people.empty())
        _people.pop_back();
    if (_people.empty())
        return;
    if (_crewAtStart == 0)
        _crewAtStart = std::max(1, held);
    const int before = _infected * 100 / _crewAtStart;
    Person &p = _people[_visit++ % _people.size()];
    if (_infecting > 0) {
        if (!p.ill && roll < kCatch) {
            p.ill = true, p.saved = p.health;
            ++_infected;
        } else if (p.ill && roll < kWorse && (p.health -= kHealthStep) < 1) {
            // Dead (and still counted among the infected, as the game's).
            _people.erase(_people.begin() + std::ptrdiff_t((_visit - 1) % _people.size()));
            _economy->loseOne();
        }
    } else if (p.ill && roll < kRecover) {
        if (p.health < p.saved)
            p.health = std::min(p.saved, p.health + kHealthStep);
        else
            p.ill = false, --_infected;
    }
    _infection = double(_infected * 100 / _crewAtStart);
    if (int(_infection) != before)
        out.push_back({"infection", {std::to_string(int(_infection))}});
    // (Someone who died of it stays counted, so then it never ends: the
    // game's own quirk.)
    if (_infecting < 0 && _infected <= 0) {
        _infecting = 0;
        out.push_back({"cured", {}});
    }
}

int64_t ScriptEffects::healthSum() const {
    int64_t n = 0;
    for (const Person &p : _people)
        n += p.health;
    // Those not yet visited count whole.
    const int held = _economy ? _economy->crew() + _economy->pool() : 0;
    if (held > int(_people.size()))
        n += int64_t(held - int(_people.size())) * kWholeHealth;
    return n;
}

void ScriptEffects::syncState(save::Serializer &s) {
    s(_topUp)(_toppingUp)(_storms)(_routes)(_sparks)(_nextSpark)(_beaming)(_inside)(_zonesSeen)(_standing)(_infection);
    s(_infected)(_crewAtStart)(_people)(_visit)(_infecting)(_clock)(_second)(_topUpClock)(_random);
}

} // namespace reluva::newworlds
