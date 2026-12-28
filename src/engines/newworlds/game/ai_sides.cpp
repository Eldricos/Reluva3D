// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/ai_sides.h"

#include "common/maths.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/game/placement.h"
#include "engines/newworlds/game/start_data.h"

#include <algorithm>
#include <tuple>
#include <cmath>
#include <set>

namespace reluva::newworlds {

namespace {

// The natives' buildings that make units as a yard does: the Taubat hangar
// (115), K2's rebels' hangar (143), side 4's 151 and the Metar portal (201).
bool isFactory(int type) {
    return type == 115 || type == 143 || type == 151 || type == 201;
}

// How long a native factory is busy with one unit (docs/engines/newworlds/systems/ai.md#ai-colonies):
// its build value in ticks at full speed, a tick to finish, then the roll
// out through its dock as a yard's (Economy::rollOutTicks, at the unit's
// dock speed), before it takes the next request. A Metar portal gives one
// every 8-15 s, a Taubat hangar one every 8.7 s. (Without the dock read,
// its legs' lengths as the notes give them.)
double factorySeconds(int factory, int unit, const Economy::DockPoints &dock) {
    const CombatType *t = combatType(unit);
    const bool metar = t && t->race == 'M';
    const bool native = metar || (t && t->race == 'T') || (unit >= 139 && unit <= 141);
    const int build = metar ? 16 : native ? 64 : 640;
    const float speed = dockSpeed(unit);
    const auto [lock, depart] = factory == 201   ? std::pair{7838.0f, 5373.0f}
                                : factory == 151 ? std::pair{3224.0f, 4634.0f}
                                                 : std::pair{2530.0f, 3200.0f};
    const int out = dock.known ? Economy::rollOutTicks(dock, speed) : Economy::rollOutTicks(lock, depart, speed);
    return (build + 1 + out) / kTicksPerSecond;
}

} // namespace

namespace {

constexpr float kBlock = 16384;
// How far apart units gathering on one spot stand (Reluva's).
constexpr float kSpacing = 2500;
// How long a building with no colony to build it takes to go up: Reluva's
// own. The game has no such case (every build order goes to its side's
// colony and bees, 0x5e12f0 -> 0x5f0a60, and no native side's slot has
// one), and none of the missions' orders reach it.
constexpr double kOtherBuildSeconds = 40;

std::pair<float, float> worldAt(int a, int b) {
    return {float(b) / 8 * kBlock, float(a) / 8 * kBlock};
}

} // namespace

bool isBee(const CombatType &t) {
    return std::string_view(t.name).find("bee") != std::string_view::npos;
}

bool isMainHub(int type) {
    return type == 23 || type == 28 || type == 43 || type == 102 || type == 109 || type == 110;
}

bool joinsRallyGroup(const CombatType &t) {
    return !t.building && !isBee(t) && std::string_view(t.name) != "unarmed-apc";
}

StartClaims::StartClaims(std::string_view mission, int slot, int player) {
    for (const NpcOrder *o : npcOrders(mission)) {
        if (o->slot != slot || (slot == player && !o->human) || o->spawn[0] >= 0 || o->ways == 0)
            continue;
        // (Armed at the start, as AiSides::start arms them: a patrol, sweep
        // or guard, whatever its delay; its request waits from then.)
        const bool armed = !*o->name || o->task == 9 || o->task <= 3 || o->mode == 3;
        if (!armed || !(o->task == 1 || o->task == 2 || o->task == 4))
            continue;
        const auto [x, y] = worldAt(o->way[0][0], o->way[0][1]);
        _claims.push_back({o->type, o->count, 0, x, y});
    }
}

std::optional<std::pair<float, float>> StartClaims::take(int type) {
    for (Claim &c : _claims)
        if (c.type == type && c.left > 0) {
            --c.left;
            // (As AiSides::gather spreads a group round its first waypoint.)
            const int n = ++c.taken;
            const float angle = float(n) * 2.4f;
            const float off = n > 1 ? 1800 * std::sqrt(float(n)) : 0.0f;
            return std::pair{c.x + maths::cos(angle) * off, c.y + maths::sin(angle) * off};
        }
    return std::nullopt;
}

namespace {
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): the game's setting, as the game keeps it (ai_sides.h)
bool g_cadet = false;
} // namespace

void setCadetMode(bool on) {
    g_cadet = on;
}
bool cadetMode() {
    return g_cadet;
}

int spawnObject(World &world, int slot, char race, const CombatType &type, float x, float y, const std::string &label,
                const std::string &model, bool player) {
    UnitKind kind{type.name, model.empty() ? type.model : model, type.building ? 0 : kPaceSpeed * type.pace};
    const int id = world.addUnit(race, kind, x, y, 3.1416f / 2);
    Unit &u = *world.unit(id);
    u.slot = slot;
    u.type = type.id;
    u.name = type.name;
    u.label = label;
    u.building = type.building;
    const float tough = !player ? 1.0f : g_cadet ? 2.0f : race == 'F' ? 1.2f : race == 'R' ? 1.3f : 1.0f;
    u.hp = u.maxHp = std::floor(float(std::max(1, type.hp)) * tough); // (the game truncates)
    u.weapon = type.weapon;
    u.ai = !player;
    u.flies = std::string_view(type.name) == "bird-of-prey";
    u.cloaks = type.cloaks;
    // (One placed as the level loads knocks down the decor in its block:
    // classes 0x20001e or bit 16, 0x5c8917; World::setKnockDown gates it.)
    if (type.mask & 0x21001e)
        world.knockDown(x, y);
    return id;
}

const CombatType *typeNamed(std::string_view name, char race, bool buildingsOnly) {
    // The types with each name, by id (built once).
    static const std::map<std::string_view, std::vector<const CombatType *>, std::less<>> kByName = [] {
        std::map<std::string_view, std::vector<const CombatType *>, std::less<>> out;
        for (int id = 1; id < 330; ++id)
            if (const CombatType *t = combatType(id))
                out[t->name].push_back(t);
        return out;
    }();
    const auto it = kByName.find(name);
    if (it == kByName.end())
        return nullptr;
    const CombatType *first = nullptr;
    for (const CombatType *t : it->second)
        if (t->building || !buildingsOnly) {
            if (t->race == race)
                return t;
            if (!first)
                first = t;
        }
    return first;
}

const VehicleType *orderOnlyVehicle(int type) {
    // Stock: dilithium, polycomp, thermoconc, trans al, nitrium, duranium.
    static const std::vector<VehicleType> kDevices = {
        {224, 'F', "ANOMALY DEVICE", Stock{5, 4, 0, 0, 0, 20}, {}, 128},
        {225, 'R', "ANOMALY DEVICE", Stock{5, 4, 0, 0, 0, 20}, {}, 128},
        {226, 'K', "ANOMALY DEVICE", Stock{5, 4, 0, 0, 0, 20}, {}, 128},
        {227, 'R', "ALIEN DEVICE", Stock{}, {}, 16},
    };
    for (const VehicleType &v : kDevices)
        if (v.type == type)
            return &v;
    return nullptr;
}

std::vector<std::string> scriptNames(const Unit &u, int playerSlot) {
    std::vector<std::string> out;
    const bool colony = u.side == 'F' || u.side == 'K' || u.side == 'R' || u.side == 'V';
    if (u.slot == playerSlot || !colony) {
        out.push_back(u.name);
    } else {
        const std::string race = raceName(u.side);
        out.push_back(race + "-" + u.name);
        if (u.name == "colony-hub")
            out.push_back(race + "-hub");
    }
    if (!u.label.empty() && u.label != out[0])
        out.push_back(u.label);
    return out;
}

AiSides::AiSides(std::string_view mission, int playerSlot, World &world)
    : _mission(mission), _player(playerSlot), _world(world) {
    for (const SideInfo *s : slotsOf(mission))
        _races[s->slot] = s->race;
}

void AiSides::setOreCycle(int *shared) {
    for (auto &[slot, c] : _colonies)
        if (c.economy)
            c.economy->setOreCycle(shared);
}

char AiSides::raceOf(int slot) const {
    auto it = _races.find(slot);
    return it == _races.end() ? '?' : it->second;
}

std::vector<int> AiSides::slotsNamed(const std::string &side) const {
    std::vector<int> out;
    for (const auto &[slot, race] : _races)
        if (side == raceName(race))
            out.push_back(slot);
    if (out.empty())
        for (const auto &[slot, race] : _races)
            for (const SidePlacement *p : sidePlacements(_mission, slot))
                if (const CombatType *t = combatType(p->type); t && side == raceName(t->race)) {
                    out.push_back(slot);
                    break;
                }
    return out;
}

std::pair<float, float> AiSides::openSpot(float x, float y) const {
    return _world.openSpot(x, y);
}

void AiSides::start() {
    for (const SideInfo *s : slotsOf(_mission))
        for (int to = 0; to < 7; ++to)
            _world.setStance(s->slot, to, s->stance[size_t(to)]);
    // The other colonies' economies, with the mission's stock (else the
    // game's default) and their officers.
    for (const auto &[slot, race] : _races)
        if (slot != _player && slot <= 2 && (race == 'F' || race == 'K' || race == 'R')) {
            Stock stock{200, 1000, 1000, 1000, 5000, 5000};
            startStock(_mission, race, stock);
            Colony &c = _colonies[slot];
            c.economy = std::make_unique<Economy>(race, stock, 50, _ground);
            c.economy->setGround([w = &_world](float x, float y) { return w->groundAt(x, y); });
            c.economy->setFree(true);
            c.economy->setOfficers(int(officers(_mission, slot).size()));
            if (_room)
                c.economy->setRoom(_room);
        }
    colonyDocks();
    for (const auto &[slot, race] : _races) {
        if (slot == _player)
            continue;
        auto colony = _colonies.find(slot);
        // Where the side's fighting vehicles line up (docs/engines/newworlds/systems/starts.md#starting-colonies
        // colonies): its hub's block, once the hub is placed; before that
        // (or with none) the map's middle.
        const float midX = float(_world.terrain().width) * kTile / 2;
        const float midY = float(_world.terrain().height) * kTile / 2;
        float hubX = midX;
        float hubY = midY;
        bool hasHub = false; // (its parking groups go round it)
        for (const SidePlacement *p : sidePlacements(_mission, slot))
            if (const CombatType *t = combatType(p->type); t && t->building && isMainHub(t->id) && !hasHub)
                hasHub = true, std::tie(hubX, hubY) =
                                   snapped(footprintOf(t->id), worldAt(p->a, p->b).first, worldAt(p->a, p->b).second);
        bool hubPlaced = false;
        StartClaims claims(_mission, slot, _player);
        for (const SidePlacement *p : sidePlacements(_mission, slot)) {
            const CombatType *t = combatType(p->type);
            if (t && t->building && isMainHub(t->id))
                hubPlaced = true;
            // Without a model only what the scripts name, and shield
            // generators (their fields count), are placed (unseen). Bees
            // stay in the hub.
            // Unarmed APCs too, once the hub's placed (its transports).
            if (t && std::string_view(t->name) == "unarmed-apc" && hubPlaced)
                continue;
            if (!t || p->forWhom == 1 || isBee(*t) ||
                (!*t->model && !*p->model && !*p->label && std::string_view(t->name) != "shield-generator"))
                continue;
            auto [x, y] = worldAt(p->a, p->b);
            // On its footprint's middle (docs/engines/newworlds/systems/construction.md#building-placement).
            if (t->building)
                std::tie(x, y) = snapped(footprintOf(t->id), x, y);
            LaagerPlace parked;
            const auto claimed = t->building ? std::nullopt : claims.take(t->id);
            if (claimed) {
                // Taken by an order going at the start: on its post.
                std::tie(x, y) = openSpot(claimed->first, claimed->second);
            } else if (!t->building && joinsRallyGroup(*t) && hasHub && colony != _colonies.end()) {
                // Every other vehicle the side starts with goes to its
                // colony's parking groups, put straight in its place
                // (0x588495, 0x5e73d0), wherever its record stands.
                parked = joinLaager(_world, slot, -1, hubX, hubY);
                std::tie(x, y) = openSpot(parked.x, parked.y);
            } else if (!t->building) {
                // The rest at their records' own points, as STNW.exe puts
                // them (0x583320, the factory 0x5a652b), several on one
                // point standing together till moved: units keep apart
                // only by the nodes they hold once they drive (0x4f9d50),
                // and one leaving a node it shares isn't held up there.
                // (Reluva had spread them in rings, 12000 out round a
                // building there.)
                std::tie(x, y) = openSpot(x, y);
            }
            const int id = spawnObject(_world, slot, race, *t, x, y, p->label, p->model);
            setLaagerMember(_world, parked, id);
            if (colony != _colonies.end() && t->building && buildingType(t->name))
                colony->second.structureOf[id] = colony->second.economy->addBuilt(t->name, x, y);
        }
        // Its bees (exe: every slot's colony builds and mines with its own,
        // 0x5e12f0 -> 0x5f0a60; the depot start 0x5ead00 docks a worker bee
        // in each finished depot whatever the slot): the level's placed
        // ones housed, so they build its sites and step its doors
        // (Economy::dockBee) as the player's do.
        if (colony != _colonies.end()) {
            int bees[3] = {};
            for (const SidePlacement *p : sidePlacements(_mission, slot))
                if (const CombatType *t = combatType(p->type); t && p->forWhom != 1 && isBee(*t)) {
                    const std::string_view n = t->name;
                    ++bees[n == "construction-bee" ? 0 : n == "cargo-bee" ? 1 : 2];
                }
            if (bees[0] + bees[1] + bees[2] > 0)
                colony->second.economy->setBees(bees[0], bees[1], bees[2]);
        }
        // Each building's best officer at its speciality.
        if (colony != _colonies.end()) {
            std::map<int, float> best;
            for (const Officer *o : officers(_mission, slot))
                for (const auto &[id, structure] : colony->second.structureOf) {
                    const Unit *u = _world.unit(id);
                    const BuildingType *b = u ? buildingType(u->name) : nullptr;
                    if (u && b && u->type == o->building && b->speciality == o->speciality)
                        best[structure] = std::max(best[structure], o->skill);
                }
            for (const auto &[structure, skill] : best)
                colony->second.economy->setOfficer(structure, skill);
        }
    }
    // Every order starts armed (docs/engines/newworlds/systems/ai.md#ai-colonies): the unnamed ones, the
    // named builds, patrols and sweeps (on their delay), and named orders
    // in mode 3, which form at once (a mode 3 assault then holds at its
    // first waypoint until its message: steer); a named guard or assault
    // in another mode waits for its message.
    for (const NpcOrder *o : npcOrders(_mission))
        if ((!*o->name || o->task == 9 || o->task <= 3 || o->mode == 3) && (o->slot != _player || o->human))
            queue(*o);
}

bool AiSides::payShot(const Unit &turret, float power) {
    auto c = _colonies.find(turret.slot);
    if (c == _colonies.end())
        return true;
    auto it = c->second.structureOf.find(turret.id);
    return it == c->second.structureOf.end() || c->second.economy->spend(it->second, power);
}

const Economy *AiSides::colony(int slot) const {
    auto it = _colonies.find(slot);
    return it == _colonies.end() ? nullptr : it->second.economy.get();
}

std::vector<std::pair<int, const Economy *>> AiSides::economies() const {
    std::vector<std::pair<int, const Economy *>> out;
    for (const auto &[slot, c] : _colonies)
        if (c.economy)
            out.emplace_back(slot, c.economy.get());
    return out;
}

std::pair<const Economy *, int> AiSides::structureOf(int unitId) const {
    for (const auto &[slot, c] : _colonies)
        if (const auto it = c.structureOf.find(unitId); it != c.structureOf.end() && c.economy)
            return {c.economy.get(), it->second};
    return {nullptr, 0};
}

int AiSides::doorOf(int unitId) const {
    for (const auto &[slot, c] : _colonies)
        if (const auto it = c.structureOf.find(unitId); it != c.structureOf.end() && c.economy)
            if (const ColonyStructure *s = c.economy->structure(it->second))
                return s->door;
    const auto it = _nativeDoors.find(unitId);
    return it == _nativeDoors.end() ? 0 : it->second;
}

// The team (0x5fe9eb): ten crew-party people made at the APC, by DEPARTURE,
// each docked in with its index i and no ARRIVAL walk: a wait of 7 i ticks
// (0x5f7950), the walk to CAPTURE where that's more than 1000 off, then
// CAPTURE to LOCK, the door's leg; out (as the hold ends), each after i
// ticks, LOCK to RELEASE. A crew party's legs: max(1, level distance / 19)
// ticks, not slowed, and it never waits for room (class 0x1000, 0x602b0e).
int AiSides::captureDoors(int building, bool in) {
    const Unit *b = _world.unit(building);
    if (!b)
        return 0;
    const Economy::DockPoints d = dockOf(b->kind.model);
    if (!d.known || d.vertical)
        return 0;
    auto across = [](const std::array<float, 3> &p, const std::array<float, 3> &q) {
        return maths::hypot(q[0] - p[0], q[1] - p[1]);
    };
    auto ticks = [&](const std::array<float, 3> &p, const std::array<float, 3> &q) {
        return std::max(1, int(across(p, q) / 19));
    };
    const float toCapture = across(d.departure, d.capture);
    const int walk = toCapture > 1000 ? int(toCapture / 19) : 0;
    for (int i = 0; i < 10; ++i)
        if (in)
            _doorPulses.push_back({building, 7 * i + walk + 1, ticks(d.capture, d.lock)});
        else
            _doorPulses.push_back({building, i + 1, ticks(d.lock, d.release)});
    // (The last out at RELEASE, then taken off by the task after its
    // dock-out, 0x624b04 -> 0x5f78a0: a tick.)
    return in ? 0 : 10 + ticks(d.lock, d.release) + 1;
}

bool AiSides::dockBusy(int building) const {
    for (const auto &[slot, c] : _colonies)
        if (const auto it = c.structureOf.find(building);
            it != c.structureOf.end() && c.economy && c.economy->dockBusy(it->second))
            return true;
    // (A native factory's unit holds its dock from its roll-out's start;
    // its door's pulse is queued from the job's.)
    const Unit *f = _world.unit(building);
    const bool job = std::any_of(_factoryJobs.begin(), _factoryJobs.end(),
                                 [&](const FactoryJob &j) { return j.factory == building; });
    if (!job &&
        std::any_of(_doorPulses.begin(), _doorPulses.end(), [&](const DoorPulse &p) { return p.unit == building; }))
        return true;
    for (const FactoryJob &j : _factoryJobs)
        if (j.factory == building && f) {
            const Economy::DockPoints dock = dockOf(f->kind.model);
            const float speed = dockSpeed(j.type);
            const int out = dock.known ? Economy::rollOutTicks(dock, speed) : 0;
            if (j.left * kTicksPerSecond <= out)
                return true;
        }
    return false;
}

// The doors' pulses a tick: an AI colony's building's through its
// economy, a native's its own frame.
void AiSides::stepDoors() {
    std::map<int, int> doors; // unit: 1 opening, -1 shutting
    for (auto it = _doorPulses.begin(); it != _doorPulses.end();) {
        if (it->delay > 0) {
            --it->delay;
            ++it;
            continue;
        }
        int &want = doors[it->unit];
        want = std::max(want == 0 ? -1 : want, it->leg > 8 ? 1 : -1);
        it = --it->leg <= 0 ? _doorPulses.erase(it) : std::next(it);
    }
    for (const auto &[id, want] : doors) {
        bool colony = false;
        for (auto &[slot, c] : _colonies)
            if (const auto f = c.structureOf.find(id); f != c.structureOf.end() && c.economy) {
                c.economy->stepDoor(f->second, want > 0);
                colony = true;
            }
        if (colony)
            continue;
        if (!_world.unit(id)) {
            _nativeDoors.erase(id);
            continue;
        }
        int &door = _nativeDoors[id];
        door = std::clamp(door + (want > 0 ? 1 : -1), 0, 7);
    }
}

std::pair<float, float> AiSides::wayPoint(const NpcOrder &o, int leg) const {
    if (o.ways == 0)
        return {-1.0f, -1.0f};
    const int i = std::clamp(leg, 0, o.ways - 1);
    return worldAt(o.way[i][0], o.way[i][1]);
}

void AiSides::queue(const NpcOrder &o) {
    _running.push_back(Running{&o, {}});
    if (ready(_running.back()))
        fire(_running.back());
}

// Whether an order may start now (docs/engines/newworlds/systems/ai.md#ai-colonies): its delay passed
// (patrols, sweeps and builds; guards and assaults have none); a sweep
// (task 2, but for modes 3, 5 and 6) only with an enemy within 50000 of
// its last waypoint; an assault only while its target side has anything
// left; task 10 never.
bool AiSides::ready(const Running &r) const {
    const NpcOrder &o = *r.order;
    if (o.task == 10)
        return false;
    const bool quick = o.mode == 3 || o.mode == 5 || o.mode == 6;
    // (A message skips a patrol's delay; a sweep's never: 0x5e24f0, 0x5e1b70.)
    if ((o.task <= 3 || o.task == 9) && _clock < o.delay * kScriptSecond && !(quick && o.task <= 2) &&
        !(r.seen && o.task == 1))
        return false;
    if (o.task == 2 && !quick && o.ways > 0) {
        const auto [lx, ly] = wayPoint(o, o.ways - 1);
        return std::any_of(_world.units().begin(), _world.units().end(), [&](const Unit &v) {
            return v.hp > 0 && v.built >= 1 && !v.cloaked && _world.stance(o.slot, v.slot) == 3 &&
                   std::abs(v.x - lx) <= 50000 && std::abs(v.y - ly) <= 50000;
        });
    }
    if (o.task >= 5 && o.task <= 8)
        return std::any_of(_world.units().begin(), _world.units().end(),
                           [&](const Unit &v) { return v.slot == o.task - 5 && v.hp > 0; });
    return true;
}

// Ready again for a new group: after a sweep's pass, or a group lost (up to
// three groups in all, but for modes 3, 5 and 6; an assault waits for a
// new message instead).
void AiSides::rearm(Running &r) {
    const NpcOrder &o = *r.order;
    const bool quick = o.mode == 3 || o.mode == 5 || o.mode == 6;
    const bool lost = r.units.empty();
    if (lost && (quick || ++r.groups >= 3 || (o.task >= 5 && o.task <= 8))) {
        r.done = true;
        return;
    }
    const int groups = r.groups;
    // (The units a sweep lets go: on fire at will till their report, 100 s
    // on, before another group may take them.)
    if (o.task == 2)
        for (int id : r.units)
            _letGoUntil[id] = _clock + 100;
    const bool released = r.released && quick;
    r = Running{r.order, {}};
    r.groups = groups;
    r.released = r.seen = released;
}

// A member's move given late (0x5f7950: the group's count mod 12, plus a
// tick); one already on the move is given it at once (0x5e6297: the wait
// is skipped for a mover mid-move or mid-path, flier or not).
void AiSides::moveLate(Running &r, int id, float x, float y) {
    const Unit *u = _world.unit(id);
    if (!u)
        return;
    if (u->moving()) {
        _world.moveTo(id, x, y);
        return;
    }
    _lateMoves.erase(
        std::remove_if(_lateMoves.begin(), _lateMoves.end(), [&](const LateMove &m) { return m.id == id; }),
        _lateMoves.end());
    _lateMoves.push_back({id, _ticks + r.stagger++ % 12 + 1, x, y});
}

// An order's time has come: a build tries its spot; a group gathers its
// units (beamed in, the side's own, or asked of its yards).
void AiSides::fire(Running &r) {
    r.started = true;
    if (r.order->task == 9 || r.order->task == 3) {
        build(r);
        return;
    }
    const NpcOrder &o = *r.order;
    const CombatType *t = combatType(o.type);
    if (!t || t->building) {
        r.done = true;
        return;
    }
    if (o.spawn[0] >= 0) {
        const auto [x, y] = worldAt(o.spawn[0], o.spawn[1]);
        const char race = raceOf(o.slot);
        for (int n = 0; n < o.count; ++n) {
            const float angle = float(n) * 1.1f;
            const auto [sx, sy] = openSpot(x + maths::cos(angle) * kSpacing, y + maths::sin(angle) * kSpacing);
            r.units.push_back(spawnObject(_world, o.slot, race == '?' ? t->race : race, *t, sx, sy, o.name));
            if (o.ways > 0) {
                const auto [wx, wy] = wayPoint(o, 0);
                _world.moveTo(r.units.back(), wx, wy);
            }
        }
    }
    gather(r);
}

// A group short of units: the side's idle ones of the type, nearest its
// first waypoint first; the rest asked of its vehicle yards (an AI
// colony's, free; never the player's). Once it has them all it sets off.
void AiSides::gather(Running &r) {
    const NpcOrder &o = *r.order;
    r.units.erase(std::remove_if(r.units.begin(), r.units.end(), [&](int id) { return !_world.unit(id); }),
                  r.units.end());
    if (r.gathered)
        return;
    std::set<int> busy;
    for (const Running &other : _running)
        if (!other.done)
            busy.insert(other.units.begin(), other.units.end());
    const auto [wx, wy] = wayPoint(o, 0);
    std::vector<std::pair<float, int>> idle;
    for (const Unit &u : _world.units())
        if (u.slot == o.slot && u.type == o.type && !u.building && !busy.count(u.id) &&
            !(_letGoUntil.count(u.id) && _letGoUntil[u.id] > _clock))
            idle.push_back({wx < 0 ? 0 : maths::hypot(u.x - wx, u.y - wy), u.id});
    std::sort(idle.begin(), idle.end());
    // Each unit sets off on the first leg as soon as it's the group's; the
    // later legs wait for all of them. In modes 3, 5 and 6 (a patrol's,
    // sweep's or assault's) and a mode 3 guard, it's put there instead
    // (the ground order kind 3, 0x5e5d54, these groups' first, 0x5e0510,
    // 0x5e0a40, 0x5e0f30: the mover's place step, at once).
    const bool placed = ((o.mode == 3 || o.mode == 5 || o.mode == 6) && o.task != 4) || (o.task == 4 && o.mode == 3);
    bool joined = false;
    for (size_t i = 0; i < idle.size() && int(r.units.size()) + r.awaited < o.count; ++i) {
        r.units.push_back(idle[i].second);
        if (placed && wx >= 0 && o.ways > 0) {
            // (Put there, its first leg is done: the placement reports as
            // an arrival, 0x5e0bf0, so it isn't driven on to a spot of its
            // own there after; Reluva had sent F1's held assault from its
            // place to its spread spot at the message, a second's delay
            // and two more before its hunt.)
            _world.placeNear(idle[i].second, wx, wy);
            r.sent.push_back(idle[i].second);
            continue;
        }
        joined = joined || (wx >= 0 && o.ways > 0);
    }
    // Each joining on the first leg, the move given again to every member
    // (0x5e6200 with one idle wanted): each late by the group's count.
    if (joined)
        for (size_t n = 1; n <= r.units.size(); ++n) {
            const float angle = float(n) * 2.4f;
            const float off = n > 1 ? 1800 * std::sqrt(float(n)) : 0.0f; // (as spread() below)
            moveLate(r, r.units[n - 1], wx + maths::cos(angle) * off, wy + maths::sin(angle) * off);
        }
    // Units already being made that no group is waiting for (a group gone
    // meanwhile) are this one's first; then new ones are asked for: of an
    // AI colony's yards, or of a native side's factories.
    for (int spare = outstanding(o.slot, o.type); spare > 0 && int(r.units.size()) + r.awaited < o.count; --spare)
        ++r.awaited;
    auto colony = _colonies.find(o.slot);
    const VehicleType *v = vehicleType(o.type);
    while (colony != _colonies.end() && v && int(r.units.size()) + r.awaited < o.count &&
           colony->second.economy->orderVehicle(*v))
        ++r.awaited;
    // (A native side's request is queued whether a factory stands or not,
    // waiting for one: its Production Ministry keeps it, 0x5f16f0, with no
    // timer, as a colony's.)
    const bool factory = colony == _colonies.end() && o.slot != _player;
    for (; factory && int(r.units.size()) + r.awaited < o.count; ++r.awaited)
        _factoryQueue[o.slot].push_back(o.type);
    // The player's side: a device only an order makes, of the player's
    // yards (paid for as the player's own).
    while (o.slot == _player && _playerYards && orderOnlyVehicle(o.type) && int(r.units.size()) + r.awaited < o.count &&
           _playerYards(o.type))
        ++r.awaited;
    if (int(r.units.size()) >= o.count) {
        r.gathered = true;
        r.legClock = 0; // (its first leg's time from here)
        steer(r);
    }
}

// A build order on its turn: once its spot is clear, the building goes up
// there as a site (an AI colony's in its economy). A named one keeps
// building it again whenever it's gone; the other builds once.
void AiSides::build(Running &r) {
    const NpcOrder &o = *r.order;
    const CombatType *t = combatType(o.type);
    if (!t || !t->building || o.ways == 0) {
        r.done = true;
        return;
    }
    if (r.site && _world.unit(r.site))
        return;
    // Its spot: the middle of its waypoint's tile, tested as the player's
    // hologram is (docs/engines/newworlds/systems/construction.md#building-placement); not clear, it waits for its
    // next turn (no other spot is tried).
    const auto [wx, wy] = wayPoint(o, 0);
    const float tx = (std::floor(wx / kTile) + 0.5f) * kTile;
    const float ty = (std::floor(wy / kTile) + 0.5f) * kTile;
    // Its own building already there (placed at the start): kept.
    if (const Unit *u = _world.unit(placementBlocker(_world, o.type, tx, ty));
        u && u->slot == o.slot && u->type == o.type) {
        r.site = u->id;
        if (o.task == 3)
            r.done = true;
        return;
    }
    const auto seen = [&](int bx, int by) { return !_seen || _seen(o.slot, bx, by); };
    if (placementTest(_world, o.type, tx, ty, o.slot, seen) != PlaceFail::kNone)
        return;
    const auto [x, y] = snapped(footprintOf(o.type), tx, ty);
    int structure = 0;
    auto colony = _colonies.find(o.slot);
    const BuildingType *b = buildingType(t->name);
    // The player's own side's: its colony's, built by its bees.
    if (colony == _colonies.end() && o.slot == _player && b && _playerBuild) {
        if (const int id = _playerBuild(t->name, x, y)) {
            r.site = id;
            if (o.task == 3)
                r.done = true;
        }
        return;
    }
    if (colony != _colonies.end() && b) {
        structure = colony->second.economy->order(t->name, x, y, int(x / kTile), int(y / kTile));
        if (!structure)
            return; // (a mining station off its deposit) tried again on its next turn
    }
    const char race = raceOf(o.slot);
    r.site = spawnObject(_world, o.slot, race == '?' ? t->race : race, *t, x, y, {});
    _world.unit(r.site)->built = 0;
    if (structure)
        colony->second.structureOf[r.site] = structure;
    else
        _nativeSites[r.site] = 0;
    if (o.task == 3)
        r.done = true;
}

// The AI colonies' economies moved on: sites going up, their buildings'
// health, the vehicles their yards finish (each to the order that asked
// for one of its type, oldest first).
void AiSides::colonies(double seconds) {
    factories(seconds);
    stepDoors();
    for (auto &[id, put] : _nativeSites) {
        put += seconds;
        if (Unit *u = _world.unit(id))
            u->built = float(std::min(1.0, put / kOtherBuildSeconds));
    }
    for (auto &[slot, c] : _colonies) {
        for (const auto &[id, structure] : c.structureOf)
            if (const Unit *u = _world.unit(id))
                c.economy->setHealth(structure, u->hp / u->maxHp);
        for (double left = seconds; left > 1e-9; left -= 0.25)
            c.economy->advance(std::min(left, 0.25));
        for (const ColonyStructure &s : c.economy->structures())
            for (const auto &[id, structure] : c.structureOf)
                if (structure == s.id)
                    if (Unit *u = _world.unit(id)) {
                        u->built = s.progress;
                        u->efficiency = c.economy->efficiency(s);
                    }
        for (const auto &[type, yard] : c.economy->takeVehicles()) {
            const CombatType *t = combatType(type);
            if (!t)
                continue;
            // Out of the yard's dock (as the natives' factories' units).
            float x = 0;
            float y = 0;
            if (const ColonyStructure *s = c.economy->structure(yard))
                std::tie(x, y) = c.economy->rollOutSpot(*s);
            const auto [px, py] = openSpot(x, y);
            const int id = spawnObject(_world, slot, raceOf(slot), *t, px, py, {});
            // One no order asked for (a group gone meanwhile) parks at the
            // side's rally point, armed.
            if (!deliver(slot, type, id) && t->weapon.kind != WeaponKind::kNone)
                for (const ColonyStructure &s : c.economy->structures())
                    if (s.type == "colony-hub") {
                        const LaagerPlace at = joinLaager(_world, slot, id, s.x, s.y);
                        _world.rally(id, at.x, at.y);
                        break;
                    }
        }
    }
}

// A unit a side's yard or factory finished: to the oldest group waiting
// for one of its type.
bool AiSides::deliver(int slot, int type, int id) {
    for (Running &r : _running)
        if (!r.done && r.awaited > 0 && r.order->slot == slot && r.order->type == type) {
            --r.awaited;
            r.units.push_back(id);
            // (Offered to the request, it joins the group as an idle one
            // does, 0x5f1d50 -> 0x5e6200: put on its first waypoint, or sent
            // there with the rest again; else it would stand in its yard's
            // way out, where the next roll-out looks for room.)
            const NpcOrder &o = *r.order;
            const auto [wx, wy] = wayPoint(o, 0);
            const bool placed =
                ((o.mode == 3 || o.mode == 5 || o.mode == 6) && o.task != 4) || (o.task == 4 && o.mode == 3);
            if (!r.gathered && wx >= 0 && o.ways > 0) {
                if (placed) {
                    _world.placeNear(id, wx, wy);
                    r.sent.push_back(id);
                } else {
                    for (size_t n = 1; n <= r.units.size(); ++n) {
                        const float angle = float(n) * 2.4f;
                        const float off = n > 1 ? 1800 * std::sqrt(float(n)) : 0.0f;
                        moveLate(r, r.units[n - 1], wx + maths::cos(angle) * off, wy + maths::sin(angle) * off);
                    }
                }
            }
            return true;
        }
    return false;
}

// Units of a type a side has being made (or asked of its factories) that
// no group is waiting for any more.
int AiSides::outstanding(int slot, int type) const {
    int made = 0;
    if (auto c = _colonies.find(slot); c != _colonies.end()) {
        for (const Economy::VehicleJob &j : c->second.economy->vehicleJobs())
            made += j.type == type;
    } else {
        if (auto q = _factoryQueue.find(slot); q != _factoryQueue.end())
            made += int(std::count(q->second.begin(), q->second.end(), type));
        for (const FactoryJob &j : _factoryJobs)
            made += j.slot == slot && j.type == type;
    }
    for (const Running &r : _running)
        if (!r.done && r.order->slot == slot && r.order->type == type)
            made -= r.awaited;
    return std::max(0, made);
}

// The natives' factories: each idle one takes its side's oldest request,
// builds it and rolls it out (factorySeconds), the unit out at the end,
// where its dock leaves it (setDocks), as a yard's. A factory lost gives
// its unit back to the queue.
void AiSides::factories(double seconds) {
    for (auto it = _factoryJobs.begin(); it != _factoryJobs.end();) {
        const Unit *f = _world.unit(it->factory);
        if (!f || f->hp <= 0) {
            _factoryQueue[it->slot].push_front(it->type);
            it = _factoryJobs.erase(it);
            continue;
        }
        // Its unit's room checks as it rolls out (the yard agent's dock-out,
        // 0x602d20 -> 0x601220): by RELEASE before the door's leg, by
        // DEPARTURE after it, looked at once and then every 17th tick, the
        // unit waiting (its door's pulse with it).
        if (const Economy::DockPoints dock = dockOf(f->kind.model); dock.known && _room && it->roomPassed < 2) {
            const float speed = dockSpeed(it->type);
            const int out = Economy::rollOutTicks(dock, speed);
            const float across = maths::hypot(dock.release[0] - dock.lock[0], dock.release[1] - dock.lock[1]);
            const float slowLen = dock.vertical ? maths::hypot(across, dock.release[2] - dock.lock[2]) : across;
            const int to = 2 + 3 * std::max(10, int(slowLen / speed));
            const int next = out - int(std::lround(it->left * kTicksPerSecond)) + 1;
            if (next == (it->roomPassed == 0 ? 2 : to)) {
                bool hold = it->roomLook > 0;
                if (hold) {
                    --it->roomLook;
                } else {
                    // (The building's points turned as it stands, over the
                    // ground at its middle, as Economy::dockPoint.)
                    const auto &p = it->roomPassed == 0 ? dock.release : dock.departure;
                    const std::array<float, 3> at{f->x + p[0], f->y + p[1], _world.groundAt(f->x, f->y) + p[2]};
                    hold = _room(at, it->type, nullptr);
                    if (hold)
                        it->roomLook = 16;
                    else
                        ++it->roomPassed;
                }
                if (hold) {
                    for (DoorPulse &d : _doorPulses)
                        if (d.unit == f->id && d.delay > 0)
                            ++d.delay;
                    ++it;
                    continue;
                }
            }
        }
        it->left -= seconds;
        if (it->left > 0) {
            ++it;
            continue;
        }
        if (const CombatType *t = combatType(it->type)) {
            // Out at the dock's DEPARTURE point.
            const auto [x, y] = Economy::rollOutSpot(dockOf(f->kind.model), f->x, f->y);
            const auto [px, py] = openSpot(x, y);
            const int id = spawnObject(_world, it->slot, raceOf(it->slot), *t, px, py, {});
            deliver(it->slot, it->type, id);
        }
        it = _factoryJobs.erase(it);
    }
    for (const Unit &f : _world.units()) {
        auto q = _factoryQueue.find(f.slot);
        // (Not while a capture is pending on it, 0x5f05b0.)
        if (q == _factoryQueue.end() || q->second.empty() || !f.building || f.built < 1 || f.hp <= 0 ||
            !isFactory(f.type) || f.capturePending ||
            std::any_of(_factoryJobs.begin(), _factoryJobs.end(),
                        [&](const FactoryJob &j) { return j.factory == f.id; }))
            continue;
        const Economy::DockPoints dock = dockOf(f.kind.model);
        const double busy = factorySeconds(f.type, q->second.front(), dock);
        _factoryJobs.push_back({f.id, f.slot, q->second.front(), busy});
        // Its door as a yard's (the same yard agent and dock-out, 0x5f4380
        // -> 0x5e8c50 -> 0x602d20): over the unit's slow LOCK to RELEASE
        // leg, three times its plain leg, from the roll-out's second tick.
        if (dock.known && !dock.vertical) {
            const float speed = dockSpeed(q->second.front());
            const int out = Economy::rollOutTicks(dock, speed);
            const int slow =
                3 *
                std::max(10, int(maths::hypot(dock.release[0] - dock.lock[0], dock.release[1] - dock.lock[1]) / speed));
            const int start = int(std::lround(busy * kTicksPerSecond)) - out;
            _doorPulses.push_back({f.id, start + 2, slow});
        }
        q->second.pop_front();
    }
}

Economy::DockPoints AiSides::dockOf(const std::string &model) const {
    return _docks ? _docks(model) : Economy::DockPoints{};
}

void AiSides::setDocks(std::function<Economy::DockPoints(const std::string &model)> docks) {
    _docks = std::move(docks);
    colonyDocks();
}

void AiSides::setRoom(Economy::RoomTest room) {
    _room = std::move(room);
    for (auto &[slot, c] : _colonies)
        if (c.economy)
            c.economy->setRoom(_room);
}

// The other colonies' economies' docks: their buildings', by their race's
// models.
void AiSides::colonyDocks() {
    if (!_docks)
        return;
    for (auto &[slot, c] : _colonies)
        c.economy->setDocks([docks = _docks, race = raceOf(slot)](const std::string &type) {
            return docks(buildingModel(type, race));
        });
}

std::vector<std::string> AiSides::dockModels() const {
    std::vector<std::string> out = factoryModels();
    for (const auto &[slot, c] : _colonies)
        for (const BuildingType &b : buildingTypes())
            if (std::string m = buildingModel(b.id, raceOf(slot));
                !m.empty() && std::find(out.begin(), out.end(), m) == out.end())
                out.push_back(std::move(m));
    return out;
}

std::vector<std::string> AiSides::factoryModels() {
    std::vector<std::string> out;
    for (int type : {115, 143, 151, 201})
        if (const CombatType *t = combatType(type);
            t && *t->model && std::find(out.begin(), out.end(), t->model) == out.end())
            out.push_back(t->model);
    return out;
}

bool AiSides::order(const std::string &side, const std::string &text) {
    // Several orders at once ("abort a b c", or "a b"): each in turn.
    std::string rest = text;
    const bool abort = rest.rfind("abort ", 0) == 0;
    if (abort)
        rest = rest.substr(6);
    if (rest.find(' ') != std::string::npos) {
        bool all = true;
        for (size_t at = 0; at < rest.size();) {
            const size_t end = std::min(rest.find(' ', at), rest.size());
            if (end > at)
                all = order(side, (abort ? "abort " : "") + rest.substr(at, end - at)) && all;
            at = end + 1;
        }
        return all;
    }
    std::string name = rest;
    const std::vector<int> slots = slotsNamed(side);
    const NpcOrder *found = nullptr;
    for (const NpcOrder *o : npcOrders(_mission))
        if (name == o->name && (!found || std::count(slots.begin(), slots.end(), o->slot)))
            found = o;
    if (!found)
        return false;
    // A named sweep's message (0x5e1ca0): none read once it's released;
    // the first releases it (its group, held at its first waypoint, goes
    // on); an abort then, with a group out, ends it and the order for good.
    if (found->task == 2) {
        for (Running &r : _running)
            if (r.order == found && !r.done) {
                if (r.released)
                    return true;
                r.released = r.seen = true;
                if (abort && r.started && !r.units.empty())
                    r.done = true;
                else if (!r.started && ready(r))
                    fire(r);
                return true;
            }
        if (abort)
            return true;
    }
    // An abort ends a patrol's group, or disarms a build; a guard or an
    // assault doesn't read its message: any is a trigger to it.
    if (abort && !(found->task == 4 || (found->task >= 5 && found->task <= 8))) {
        for (Running &r : _running)
            if (r.order == found)
                r.done = true;
        return true;
    }
    // An order already armed takes no second group from its message: a
    // patrol or sweep not yet gone goes now, without waiting out its delay;
    // a group out carries on; a build stays as it is.
    for (Running &r : _running)
        if (r.order == found && !r.done) {
            const bool held = !r.seen;
            r.seen = true;
            if (!r.started && ready(r))
                fire(r);
            // A mode 3 assault held at its first waypoint goes on at the
            // message itself, not at the next whole second: the handler
            // (0x5e20f0) gives its group the go (0x5e0e50), which, its
            // first leg's report already in and held (0x5e0bf0's pending
            // flag), gives the next leg at once (0x5e0a40; F1's first
            // assault its hunt, kind 9).
            else if (held && r.started && r.gathered && found->task >= 5 && found->task <= 8 && found->mode == 3)
                steer(r);
            return true;
        }
    queue(*found);
    return true;
}

void AiSides::stance(const std::string &side, const std::string &verb) {
    const int p = verb == "hostile" ? 3 : verb == "allied" ? 1 : 2;
    for (int slot : slotsNamed(side))
        _world.setStance(slot, _player, p);
}

// An order's units each second (docs/engines/newworlds/systems/ai.md#ai-colonies): each to its leg's
// waypoint, unless it's fighting; when they're all there, the next leg. At
// the end a looping patrol (task 1) goes round again, a sweep (2) lets its
// units go and waits to sweep again, a patrol or sweep in mode 5 or 6
// becomes a guard there, and an assault (5-8) goes for its target side,
// nearest first, each unit dealing first with what attacks it. A guard
// (4) goes to its spot and holds it (mode 4: protecting all its side).
void AiSides::steer(Running &r) {
    const NpcOrder &o = *r.order;
    r.units.erase(std::remove_if(r.units.begin(), r.units.end(), [&](int id) { return !_world.unit(id); }),
                  r.units.end());
    // A group wiped out: another tried, up to three.
    if (r.units.empty()) {
        rearm(r);
        return;
    }
    if (o.ways == 0 || r.guarding)
        return;
    // A mode 3 assault is formed and put at its first waypoint at the
    // start, and holds there until its script message (STNW.exe: its
    // ready test passes at once, 0x5e2010, but its group's go waits for
    // the message, 0x5e2070 / 0x5e0bf0, which the handler 0x5e20f0
    // gives): F1's Klingon scout sets off at the 8 s message, its first
    // assault at the 80 s one.
    if (o.task >= 5 && o.task <= 8 && o.mode == 3 && !r.seen && r.leg == 0 && !r.hunting)
        return;
    // (A spiral, each a little further out, so no two places come within
    // the node either side that each unit holds, World::reservedNear: 2546
    // apart at least.)
    auto spread = [&](int n, float x, float y) {
        const float angle = float(n) * 2.4f;
        const float off = n > 1 ? 1800 * std::sqrt(float(n)) : 0.0f;
        return std::pair{x + maths::cos(angle) * off, y + maths::sin(angle) * off};
    };
    // A guard holds its spot: mode 4 protecting every object of its side
    // (after their live attackers, anywhere), modes 2 and 3 firing at what
    // comes in range.
    if (o.task == 4) {
        const auto [wx, wy] = wayPoint(o, 0);
        int n = 0;
        for (int id : r.units) {
            const auto [tx, ty] = spread(++n, wx, wy);
            _world.moveTo(id, tx, ty);
            if (o.mode == 4)
                _world.protect({id});
        }
        r.guarding = true;
        return;
    }
    // A group that has lost a member is given no further move (its
    // commander's count of units wanted is never lowered as one dies,
    // 0x5e6aa0, and a move is given only when that many are idle,
    // 0x5e6200): a patrol stays where its members stopped, as a
    // recording of K1 shows (one of a Taubat pair destroyed, the other
    // never moving again in the 4.5 minutes after); an assault not yet on
    // its target never turns on it. Its members' fire at will, renewed
    // each 100 s, still steps its leg as no one is moving, so a sweep
    // comes to its end that way and lets its units go.
    if (int(r.units.size()) < o.count && !r.hunting && o.task != 4) {
        bool moving = false;
        for (int id : r.units)
            moving = moving || _world.unit(id)->moving();
        if (o.task == 2 && !moving && r.legClock >= 100) {
            r.legClock = 0;
            if (++r.leg >= o.ways)
                rearm(r);
        }
        return;
    }
    const bool patrol = o.task == 1 || o.task == 2;
    const bool assault = o.task >= 5 && o.task <= 8;
    auto [wx, wy] = wayPoint(o, r.leg);
    float cx = 0;
    float cy = 0;
    bool allThere = true;
    for (int id : r.units) {
        const Unit &u = *_world.unit(id);
        cx += u.x / float(r.units.size()), cy += u.y / float(r.units.size());
        // A leg ends when every member's move is done (STNW.exe's group
        // commander, 0x5e6880: each move task reports as it ends, and
        // the last report gives the next leg at once): a move that gave
        // up short, held up with no way round (0x5f585d), reports as an
        // arrival, and fighting on the way holds nothing up.
        if (u.moving() || std::find(r.sent.begin(), r.sent.end(), id) == r.sent.end() ||
            std::any_of(_lateMoves.begin(), _lateMoves.end(), [&](const LateMove &m) { return m.id == id; }))
            allThere = false;
    }
    // A named sweep holds at its first waypoint till its message (its hold
    // leg, 0x5e0620), its members on fire at will there.
    if (allThere && o.task == 2 && *o.name && r.leg == 0 && !r.released)
        return;
    if (allThere && !r.hunting) {
        r.legClock = 0;
        r.sent.clear();
        if (assault && r.leg + 1 >= o.ways) {
            // An assault's group has the order's waypoints plus one legs
            // (0x5e0899; the order counts its waypoints, 0x5e1fa6): a
            // drive to each waypoint in turn (0x5e0a40 below the last
            // index), then, the last waypoint reached (0x5e0bf0 steps the
            // leg), the hunt of its target side (kind 9 at the last index).
            r.hunting = true;
        } else if (patrol && (o.mode == 5 || o.mode == 6) && o.ways > 1 && r.leg + 1 == o.ways - 1 &&
                   o.slot != _player) {
            // Its last leg, in mode 5 or 6, is the protect order, given
            // from the waypoint before (0x5e0510): its post the last
            // waypoint, mode 5's objects its side's within 30000 of where
            // each unit stands as it's given it (0x6003b0), mode 6 itself.
            const auto [lx, ly] = wayPoint(o, o.ways - 1);
            int n = 0;
            for (int id : r.units) {
                const auto [tx, ty] = spread(++n, lx, ly);
                Unit &u = *_world.unit(id);
                std::vector<int> them;
                if (o.mode == 6)
                    them = {id};
                else
                    for (const Unit &v : _world.units())
                        if (v.slot == o.slot && v.hp > 0 && std::abs(v.x - u.x) <= 30000 &&
                            std::abs(v.y - u.y) <= 30000)
                            them.push_back(v.id);
                _world.moveTo(id, tx, ty);
                _world.protect({id}, them);
                u.holdX = tx, u.holdY = ty;
            }
            r.guarding = true;
            return;
        } else if (r.leg + 1 < o.ways) {
            ++r.leg;
        } else if (o.slot == _player) {
            r.done = true; // the player's units, placed, are theirs again
            return;
        } else if (patrol && (o.mode == 5 || o.mode == 6)) {
            // A guard there: mode 5 of its side's objects within 30000 of
            // each unit as it gets there, mode 6 of itself.
            for (int id : r.units) {
                const Unit &u = *_world.unit(id);
                std::vector<int> them;
                if (o.mode == 6)
                    them = {id};
                else
                    for (const Unit &v : _world.units())
                        if (v.slot == o.slot && v.hp > 0 && std::abs(v.x - u.x) <= 30000 &&
                            std::abs(v.y - u.y) <= 30000)
                            them.push_back(v.id);
                _world.protect({id}, them);
            }
            r.guarding = true;
            return;
        } else if (o.task == 1) {
            if (o.ways == 1) { // one waypoint: there it stays
                r.guarding = true;
                return;
            }
            r.leg = 0;
        } else if (o.task == 2) {
            rearm(r); // its units let go; it sweeps again when it's ready
            return;
        } else {
            r.hunting = true;
        }
        std::tie(wx, wy) = wayPoint(o, r.leg);
    }
    // An assault's prey (kind 9, 0x5e0a40 -> 0x5ff470 / 0x5ff500): its
    // target side's buildings, turrets and mines (the side's list, +0x2c:
    // only their constructors add to it), the dead dropped; none left, the
    // order is over. Each unit picks for itself, from where it stands: the
    // nearest in reach with a clear line (the weapon's vt+0x20, 0x5c2b80),
    // else the nearest; one with an attacker on record turns on it.
    // (Reluva had taken the nearest object of any kind to the group's
    // middle, so F1's Klingon tanks went for the player's tanks where the
    // original's first shot hits the colony hub.)
    std::vector<const Unit *> prey;
    if (r.hunting) {
        for (const Unit &v : _world.units())
            if (v.slot == o.task - 5 && v.hp > 0 && v.building)
                prey.push_back(&v);
        if (prey.empty()) { // nothing left of it: over
            r.done = true;
            return;
        }
    }
    auto pick = [&](const Unit &u) {
        const Unit *nearest = nullptr;
        const Unit *clear = nullptr;
        float bestN = 1e30f;
        float bestC = 1e30f;
        for (const Unit *v : prey) {
            const float d = maths::hypot(v->x - u.x, v->y - u.y);
            if (d < bestN)
                bestN = d, nearest = v;
            if (u.weapon.range > 0 && d < bestC && d <= u.weapon.range + _world.radiusOf(*v) && _world.lineClear(u, *v))
                bestC = d, clear = v;
        }
        return clear ? clear : nearest;
    };
    int n = 0;
    for (int id : r.units) {
        Unit &u = *_world.unit(id);
        ++n;
        if (r.hunting)
            u.hunting = true;
        if (u.firing || (u.ordered && u.target))
            continue;
        if (r.hunting) {
            const Unit *target = pick(u);
            // Unarmed, as F1's Klingon scout (its weapon component's line
            // test always fails, 0x548660, so the nearest building): it
            // never stands, driving to the approach spot (0x5ffc10) in its
            // scan's reach of it, 16384 out from a block's middle first;
            // again only once the move is done.
            if (u.weapon.range <= 0) {
                if (!u.moving()) {
                    const auto [sx, sy] = _world.approachSpot(u, *target, 60000.0f, false);
                    if (maths::hypot(u.x - sx, u.y - sy) > kSpacing)
                        _world.moveTo(id, sx, sy);
                }
                continue;
            }
            const Unit *a = _world.liveAttacker(u);
            _world.attack({id}, a ? a->id : target->id);
            continue;
        }
        // Each member is given the leg's move once (one already on its
        // way, as it joined, counted given): one that stopped short isn't
        // sent again (the game's group never re-orders it).
        if (std::find(r.sent.begin(), r.sent.end(), id) != r.sent.end())
            continue;
        r.sent.push_back(id);
        if (u.moving())
            continue;
        const auto [tx, ty] = spread(n, wx, wy);
        if (maths::hypot(u.x - tx, u.y - ty) > kSpacing) {
            // No way there from here last time: none now either (the path
            // would come back empty again, the ground the same), so only
            // what moveTo() does besides.
            const std::array<float, 4> from{u.x, u.y, tx, ty};
            if (auto it = _noWay.find(id); it != _noWay.end() && it->second.from == from &&
                                           it->second.pathGeneration == _world.pathGeneration() && !u.flies &&
                                           !u.building) {
                u.ordered = false;
                u.target = 0;
                u.firing = false;
                continue;
            }
            moveLate(r, id, tx, ty);
        }
    }
}

void AiSides::advance(double seconds) {
    _clock += seconds;
    // The game's ticks counted (whole ones; the rest carried), for "each
    // second" below: a clock's rounding never skips or doubles one.
    _tickRest += seconds * 20;
    const int ticks = int(std::floor(_tickRest + 1e-6));
    _tickRest -= ticks;
    const int before = _ticks;
    _ticks += ticks;
    // The members' moves given late, as their ticks come.
    for (size_t i = 0; i < _lateMoves.size();)
        if (_lateMoves[i].tick <= _ticks) {
            const LateMove m = _lateMoves[i];
            _lateMoves.erase(_lateMoves.begin() + long(i));
            if (_world.unit(m.id))
                _world.moveTo(m.id, m.x, m.y);
        } else
            ++i;
    colonies(seconds);
    for (Running &r : _running)
        if (r.started && !r.done)
            r.clock += seconds, r.legClock += seconds;
    // Each second: orders whose time has come fire; builds try their spot
    // again; groups still short gather; the rest are steered.
    if (_ticks / 20 != before / 20)
        for (size_t i = 0; i < _running.size(); ++i) {
            Running &r = _running[i];
            if (r.done)
                continue;
            if (!r.started) {
                if (ready(r))
                    fire(r);
            } else if (r.order->task == 9 || r.order->task == 3) {
                build(r);
            } else if (!r.gathered) {
                gather(r);
            } else {
                steer(r);
            }
        }
    _running.erase(std::remove_if(_running.begin(), _running.end(), [](const Running &r) { return r.done; }),
                   _running.end());
}

std::vector<ScriptEvent> AiSides::observe(const std::vector<WorldEvent> &events) {
    std::vector<ScriptEvent> out;
    for (const WorldEvent &e : events) {
        if (e.kind != WorldEvent::kDestroyed)
            continue;
        _nativeSites.erase(e.what.id);
        if (auto c = _colonies.find(e.what.slot); c != _colonies.end())
            if (auto it = c->second.structureOf.find(e.what.id); it != c->second.structureOf.end()) {
                c->second.economy->remove(it->second);
                c->second.structureOf.erase(it);
            }
        const int a = int(e.what.y / kBlock * 8);
        const int b = int(e.what.x / kBlock * 8);
        for (const std::string &n : scriptNames(e.what, _player))
            out.push_back({"destroyed", {n}, a, b});
        if (e.what.name == "colony-hub" && e.what.slot != _player) {
            out.push_back({"hub-destroyed", {raceName(e.what.side)}, a, b});
            // A joint mission's rival: its own mission fails with its hub.
            const std::vector<char> sides = missionSides(_mission);
            if (std::find(sides.begin(), sides.end(), e.what.side) != sides.end())
                out.push_back({"side-failed", {raceName(e.what.side)}, a, b});
        }
    }
    for (const WorldEvent &e : events)
        if (e.kind == WorldEvent::kDestroyed)
            _noWay.erase(e.what.id);
    // Nothing the counts come from changed (the units and their names,
    // sides, types, whether up and whether held): the same counts, so
    // none to tell, and the same colony sizes.
    const std::vector<Unit> &units = _world.units();
    bool same = _observedValid && _observed.size() == units.size();
    for (size_t i = 0; same && i < units.size(); ++i) {
        const Unit &u = units[i];
        const Observed &o = _observed[i];
        same = o.id == u.id && o.slot == u.slot && o.type == u.type && o.side == u.side && o.building == u.building &&
               o.built == (u.built >= 1) && o.held == (u.heldBy >= 0) && o.name == u.name && o.label == u.label;
    }
    if (!same) {
        _observed.resize(units.size());
        for (size_t i = 0; i < units.size(); ++i) {
            const Unit &u = units[i];
            Observed &o = _observed[i];
            o.id = u.id, o.slot = u.slot, o.type = u.type, o.side = u.side;
            o.building = u.building, o.built = u.built >= 1, o.held = u.heldBy >= 0;
            o.name = u.name, o.label = u.label;
        }
        _observedValid = true;
    }
    std::map<std::string, int> counts;
    std::map<int, int> size;
    std::map<int, int> total; // total: with the buildings other sides hold
    if (same) {
        size = _observedSize, total = _observedTotal;
    } else {
        for (const Unit &u : _world.units())
            if (!(u.slot == _player && u.building) && u.built >= 1) // (sites aren't counted)
                for (const std::string &n : scriptNames(u, _player))
                    ++counts[n];
        // Each side's groups, by class (docs/engines/newworlds/systems/ai.md#group-counts): its small and
        // large buildings and its armed vehicles, standing and not held by
        // another side; and its colony's size, small + 3 x large, as a share
        // of what it was at the start.
        for (const Unit &u : _world.units()) {
            const CombatType *t = combatType(u.type);
            if (t && u.built >= 1 && u.heldBy >= 0)
                total[u.slot] += t->mask & 0x2 ? 1 : t->mask & 0x4 ? 3 : 0;
            if (!t || u.built < 1 || u.heldBy >= 0)
                continue;
            const char race = raceOf(u.slot) == '?' ? u.side : raceOf(u.slot);
            const std::string side = u.slot == _player ? std::string() : std::string(raceName(race)) + "-";
            if (t->mask & 0x2)
                ++counts[side + "small-buildings"], size[u.slot] += 1;
            else if (t->mask & 0x4)
                ++counts[side + "large-buildings"], size[u.slot] += 3;
            else if (t->mask & 0x100)
                ++counts[side + "fighting-units"];
            total[u.slot] += t->mask & 0x2 ? 1 : t->mask & 0x4 ? 3 : 0;
        }
        _observedSize = size, _observedTotal = total;
    }
    if (_colonyBase.empty())
        _colonyBase = size, _colonyBase[-1] = 0; // (taken once)
    for (const auto &[slot, base] : _colonyBase) {
        if (slot < 0 || base <= 0)
            continue;
        // colony-size: as the game's size monitors (kind 8), what the
        // side itself holds; colony-total (kind 9) counts its buildings
        // other sides have captured too.
        const char race = raceOf(slot);
        for (const auto &[kind, now, told] : {std::tuple{"colony-size", size[slot], &_colonyShare},
                                              std::tuple{"colony-total", total[slot], &_colonyTotal}}) {
            const int share = int(now * 100 / base);
            if (auto it = told->find(slot); it != told->end() && it->second == share)
                continue;
            (*told)[slot] = share;
            if (slot == _player)
                out.push_back({kind, {std::to_string(share)}});
            else if (race != '?')
                out.push_back({kind, {raceName(race), std::to_string(share)}});
        }
    }
    if (same) // (counts_ is what they came to)
        return out;
    for (const auto &[n, c] : counts)
        if (auto it = _counts.find(n); it == _counts.end() || it->second != c)
            out.push_back({"count", {n, std::to_string(c)}});
    for (const auto &[n, c] : _counts)
        if (!counts.count(n))
            out.push_back({"count", {n, "0"}});
    _counts = std::move(counts);
    return out;
}

std::vector<AiSides::OrderStatus> AiSides::status() const {
    std::vector<OrderStatus> out;
    for (const Running &r : _running) {
        if (r.done)
            continue;
        int blocker = 0;
        std::string refusal;
        if ((r.order->task == 3 || r.order->task == 9) && r.order->ways > 0 && !r.site) {
            const auto [wx, wy] = wayPoint(*r.order, 0);
            const float tx = (std::floor(wx / kTile) + 0.5f) * kTile;
            const float ty = (std::floor(wy / kTile) + 0.5f) * kTile;
            blocker = placementBlocker(_world, r.order->type, tx, ty);
            const int slot = r.order->slot;
            const auto seen = [&](int bx, int by) { return !_seen || _seen(slot, bx, by); };
            switch (placementTest(_world, r.order->type, tx, ty, slot, seen)) {
            case PlaceFail::kEdge:
                refusal = "at the map's edge";
                break;
            case PlaceFail::kGround:
                refusal = "not ground it can stand on";
                break;
            case PlaceFail::kUnseen:
                refusal = "not seen by its side";
                break;
            case PlaceFail::kTaken:
                refusal = "taken";
                break;
            case PlaceFail::kUnits:
                refusal = "units in the way";
                break;
            case PlaceFail::kDeposit:
                refusal = "no ore";
                break;
            case PlaceFail::kNone:
                break;
            }
        }
        out.push_back({r.order, r.started, r.gathered, r.hunting, r.guarding,
                       r.order->task == 2 && *r.order->name && r.leg == 0 && !r.released, int(r.units.size()),
                       r.awaited, r.leg, r.gathered ? r.legClock : r.clock, r.site, blocker, refusal, r.units});
    }
    return out;
}

std::vector<std::string> AiSides::running() const {
    std::vector<std::string> out;
    for (const Running &r : _running)
        if (!r.done)
            out.push_back(r.order->name);
    return out;
}

void AiSides::syncState(save::Serializer &s) {
    // The running orders, each by its place in the mission's list.
    const std::vector<const NpcOrder *> orders = npcOrders(_mission);
    const uint32_t n = s.count(_running.size());
    if (s.loading())
        _running.assign(n, Running{});
    for (Running &r : _running) {
        save::syncIndex(s, r.order, orders);
        s(r.units)(r.leg)(r.clock)(r.legClock)(r.started)(r.gathered)(r.hunting)(r.done)(r.awaited)(r.site);
        s(r.groups)(r.guarding)(r.seen)(r.sent)(r.released)(r.stagger);
    }
    // The other colonies' economies, made as the mission starts.
    if (s.count(_colonies.size()) != _colonies.size() && s.loading())
        s.fail("other colonies than the mission's");
    for (auto &[slot, colony] : _colonies) {
        int k = slot;
        s(k);
        if (s.loading() && k != slot)
            s.fail("other colonies than the mission's");
        s(colony.structureOf);
        colony.economy->syncState(s);
    }
    s(_factoryQueue)(_factoryJobs)(_doorPulses)(_nativeDoors);
    s(_races)(_nativeSites)(_colonyBase)(_colonyShare)(_colonyTotal)(_counts)(_clock)(_ticks)(_tickRest);
    // (The units that found no way last time: kept, as whether they look
    // again depends on it.)
    s(_noWay)(_lateMoves)(_letGoUntil);
    if (s.loading()) // (made again from what's loaded)
        _observedValid = false;
}

} // namespace reluva::newworlds
