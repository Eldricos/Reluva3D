// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/mission_sim.h"

#include "common/maths.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/game/model_pose.h"
#include "engines/newworlds/game/placement.h"
#include "engines/newworlds/game/start_data.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <set>
#include <tuple>

namespace reluva::newworlds {

namespace {

constexpr float kBlock = 16384;
// The game's tick (docs/engines/newworlds/systems/game-tick.md#the-simulation-clock): everything moves on in
// these, whatever time the caller passes.
constexpr double kTick = 0.05;
// How long before something counts as stuck: a unit with a path that
// hasn't got nearer, a group still gathering, one idle on a leg, a build
// whose spot hasn't cleared, a unit firing at something it doesn't harm.
// How long an object's alert lasts (the game's 41 Tricorder redraws,
// taken as ticks), and the least time between two colony-in-danger
// alerts (0x4df380: 30000 ms).
constexpr int kAlertTicks = 41;
constexpr double kAttackVoiceEvery = 30;
constexpr double kUnitStuck = 30;
constexpr double kGathering = 180;
constexpr double kOnLeg = 240;
constexpr double kBuilding = 120;
constexpr double kHarmless = 120;

std::pair<float, float> worldAt(int a, int b) {
    return {float(b) / 8 * kBlock, float(a) / 8 * kBlock};
}

std::string orderName(const NpcOrder &o) {
    std::string task = o.task == 4                  ? "guard"
                       : o.task == 1 || o.task == 2 ? "patrol"
                       : o.task == 3 || o.task == 9 ? "build"
                                                    : "assault";
    const CombatType *t = combatType(o.type);
    return std::string(*o.name ? o.name : "(unnamed)") + " [slot " + std::to_string(o.slot) + " " + task + " " +
           std::to_string(o.count) + " x " + (t ? t->name : std::to_string(o.type)) + "]";
}

} // namespace

std::string unitLine(int type, int group, int voice, int line) {
    struct Set {
        const char *stem;
        int lines[4]; // selected, selected, ordered, ordered
        char voices[2];
    };
    static const std::map<int, Set> kSets = [] {
        // The voices in the game's order (its first and second recorded
        // voice); the unarmed APCs, the colony's transports, have none.
        const Set fapc{"fapc", {3, 4, 7, 12}, {'a', 'b'}};
        const Set ffgs{"ffgs", {2, 3, 9, 10}, {'d', 'c'}};
        const Set fmsg{"fmsg", {3, 4, 8, 12}, {'e', 'b'}};
        const Set fpa{"fpa", {1, 3, 7, 9}, {'a', 'c'}};
        const Set fpv{"fpv", {4, 5, 7, 8}, {'d', 'b'}};
        const Set fsv{"fsv", {1, 5, 10, 11}, {'e', 'c'}};
        const Set kapc{"kapc", {1, 2, 4, 5}, {'a', 'b'}};
        const Set kdt{"kdt", {1, 2, 4, 5}, {'d', 'b'}};
        const Set kfgs{"kfgs", {1, 2, 4, 5}, {'d', 'c'}};
        const Set kmdb{"kmdb", {1, 2, 4, 5}, {'e', 'b'}};
        const Set kpa{"kpa", {1, 2, 4, 5}, {'a', 'c'}};
        const Set ksv{"ksv", {1, 2, 4, 5}, {'e', 'c'}};
        const Set rapc{"rapc", {3, 4, 7, 12}, {'a', 'b'}};
        const Set rct{"rct", {4, 5, 7, 8}, {'d', 'b'}};
        const Set rfgs{"rfgs", {2, 3, 9, 10}, {'d', 'c'}};
        const Set rpa{"rpa", {1, 3, 7, 9}, {'a', 'c'}};
        const Set rsv{"rsv", {1, 5, 10, 11}, {'e', 'c'}};
        return std::map<int, Set>{{56, fapc}, {97, ffgs},  {154, fmsg}, {47, fpa},   {9, fpa},   {8, fpv},   {62, fsv},
                                  {40, kapc}, {10, kdt},   {229, kdt},  {228, kmdb}, {36, kpa},  {37, kfgs}, {95, ksv},
                                  {64, rapc}, {230, rapc}, {35, rct},   {148, rct},  {98, rfgs}, {87, rpa},  {63, rsv}};
    }();
    const auto it = kSets.find(type);
    if (it == kSets.end() || group < 0 || group > 2)
        return {};
    const Set &set = it->second;
    if (group == 2)
        return std::string(1, set.stem[0]) + "neg1";
    char number[4];
    std::snprintf(number, sizeof number, "%03d", set.lines[group * 2 + (line & 1)]);
    return set.stem + std::string(number) + set.voices[voice & 1];
}

std::pair<std::string, std::string> driveSound(int type) {
    static const std::map<int, std::pair<const char *, const char *>> kSounds = {
        {8, {"fedactor.cat", "fpvstart"}},   {117, {"fedactor.cat", "fpvstart"}}, {261, {"fedactor.cat", "fpvstart"}},
        {264, {"fedactor.cat", "fpvstart"}}, {55, {"fedactor.cat", "fapcstar"}},  {56, {"fedactor.cat", "fapcstar"}},
        {154, {"fedactor.cat", "fmsgstar"}}, {9, {"fedactor.cat", "fpastart"}},   {47, {"fedactor.cat", "fpastart"}},
        {97, {"fedactor.cat", "fscostar"}},  {37, {"fedactor.cat", "fscostar"}},  {62, {"fedactor.cat", "fsvstart"}},
        {199, {"fedactor.cat", "ftugstar"}}, {40, {"kliactor.cat", "kapcstar"}},  {88, {"kliactor.cat", "kapcstar"}},
        {10, {"kliactor.cat", "kdtstart"}},  {229, {"kliactor.cat", "kdtstart"}}, {36, {"kliactor.cat", "kdtstart"}},
        {228, {"kliactor.cat", "kmbstar"}},  {95, {"kliactor.cat", "ksvstart"}},  {64, {"romactor.cat", "rapcstar"}},
        {89, {"romactor.cat", "rapcstar"}},  {230, {"romactor.cat", "rapcstar"}}, {35, {"romactor.cat", "rctstart"}},
        {148, {"romactor.cat", "rctstart"}}, {149, {"romactor.cat", "rctstart"}}, {200, {"romactor.cat", "rctstart"}},
        {87, {"romactor.cat", "rpastart"}},  {98, {"romactor.cat", "rscostar"}},  {63, {"romactor.cat", "rsvstart"}},
        {107, {"foractor.cat", "tgpstart"}}, {111, {"foractor.cat", "tgpstart"}}, {112, {"foractor.cat", "tgpstart"}},
        {113, {"foractor.cat", "tgpstart"}}, {139, {"foractor.cat", "tgpstart"}}, {140, {"foractor.cat", "tgpstart"}},
        {141, {"foractor.cat", "tgpstart"}}, {144, {"foractor.cat", "tgpstart"}}, {108, {"foractor.cat", "hstart"}},
        {227, {"foractor.cat", "mras"}}};
    const auto it = kSounds.find(type);
    return it == kSounds.end() ? std::pair<std::string, std::string>{}
                               : std::pair<std::string, std::string>{it->second.first, it->second.second};
}

std::pair<std::string, std::string> buildingSound(int type) {
    static const std::map<int, std::pair<const char *, const char *>> kSounds = {
        // Federation
        {16, {"fedbuild.cat", "fsec"}},
        {21, {"fedbuild.cat", "fshield"}},
        {22, {"fedbuild.cat", "fpower"}},
        {158, {"fedbuild.cat", "fpower"}},
        {23, {"fedbuild.cat", "fcomstn"}},
        {24, {"fedbuild.cat", "fvyard"}},
        {26, {"fedbuild.cat", "frespro"}},
        {27, {"fedbuild.cat", "fshutpad"}},
        {44, {"fedbuild.cat", "faccom"}},
        {45, {"fedbuild.cat", "fmine"}},
        {163, {"fedbuild.cat", "fmine"}},
        {77, {"fedbuild.cat", "fcyard"}},
        {80, {"fedbuild.cat", "fphasdef"}},
        {83, {"fedbuild.cat", "fphotdef"}},
        {122, {"fedbuild.cat", "fstore"}},
        {123, {"fedbuild.cat", "fsickbay"}},
        {126, {"fedbuild.cat", "fscience"}},
        {171, {"fedbuild.cat", "fhfarm"}},
        // Klingon
        {28, {"klibuild.cat", "kchub"}},
        {29, {"klibuild.cat", "kshield"}},
        {30, {"klibuild.cat", "kpower"}},
        {172, {"klibuild.cat", "kpower"}},
        {31, {"klibuild.cat", "kvyard"}},
        {32, {"klibuild.cat", "kstore"}},
        {49, {"klibuild.cat", "kief"}},
        {73, {"klibuild.cat", "kief"}},
        {50, {"klibuild.cat", "klfarm"}},
        {51, {"klibuild.cat", "krespro"}},
        {52, {"klibuild.cat", "kmine"}},
        {189, {"klibuild.cat", "kmine"}},
        {53, {"klibuild.cat", "kcyard"}},
        {54, {"klibuild.cat", "kdisdef"}},
        {68, {"klibuild.cat", "kcolhous"}},
        {75, {"klibuild.cat", "karsenal"}},
        {82, {"klibuild.cat", "kphotdef"}},
        {124, {"klibuild.cat", "ksickbay"}},
        {127, {"klibuild.cat", "kscience"}},
        // Romulan (its shield generator has the archive's own copy of fshield)
        {43, {"rombuild.cat", "rchub"}},
        {216, {"rombuild.cat", "rchub"}},
        {65, {"rombuild.cat", "rmine"}},
        {173, {"rombuild.cat", "rmine"}},
        {66, {"rombuild.cat", "rstore"}},
        {217, {"rombuild.cat", "rstore"}},
        {67, {"rombuild.cat", "raccom"}},
        {218, {"rombuild.cat", "raccom"}},
        {69, {"rombuild.cat", "fshield"}},
        {219, {"rombuild.cat", "fshield"}},
        {70, {"rombuild.cat", "rpower"}},
        {178, {"rombuild.cat", "rpower"}},
        {220, {"rombuild.cat", "rpower"}},
        {71, {"rombuild.cat", "rvyard"}},
        {221, {"rombuild.cat", "rvyard"}},
        {72, {"rombuild.cat", "rborder"}},
        {74, {"rombuild.cat", "rinsecb"}},
        {78, {"rombuild.cat", "rconyard"}},
        {81, {"rombuild.cat", "rdisdef"}},
        {84, {"rombuild.cat", "rphotdef"}},
        {121, {"rombuild.cat", "rprocfac"}},
        {125, {"rombuild.cat", "ruh"}},
        {128, {"rombuild.cat", "rscien"}},
        {182, {"rombuild.cat", "rcelbio"}},
        {222, {"rombuild.cat", "rcelbio"}}};
    const auto it = kSounds.find(type);
    return it == kSounds.end() ? std::pair<std::string, std::string>{}
                               : std::pair<std::string, std::string>{it->second.first, it->second.second};
}

std::string mapPosition(float x, float y) {
    return std::to_string(int(y / kBlock * 8)) + ":" + std::to_string(int(x / kBlock * 8));
}

namespace {

// What the game places only when the side isn't a player's (J3's vehicle
// yard, J3's and J6's tanks: ai_data.cpp's forWhom 2) stays out of a
// player's start. Each such record takes out one start placement of its
// type at its spot.
class ComputerOnly {
public:
    ComputerOnly(std::string_view mission, char side) {
        for (const SidePlacement *q : sidePlacements(mission, side == 'K' ? 1 : side == 'R' ? 2 : 0))
            if (q->forWhom == 2)
                _left.push_back(q);
    }
    bool take(const StartPlacement &p) {
        for (auto it = _left.begin(); it != _left.end(); ++it)
            if ((*it)->type == p.type && std::abs((*it)->a - p.a) <= 2 && std::abs((*it)->b - p.b) <= 2) {
                _left.erase(it);
                return true;
            }
        return false;
    }

private:
    std::vector<const SidePlacement *> _left;
};

} // namespace

std::vector<ColonyBuilding> MissionSim::placedColony(std::string_view mission, char side) {
    std::vector<ColonyBuilding> out;
    ComputerOnly computerOnly(mission, side);
    // The level's own record of each (the side placements: its point in the
    // block, as the exe's position records give it, 0x4f31e0); the start
    // table's are moved to their quarter's middle, a quarter of a tile out
    // for the smallest footprints.
    std::set<const SidePlacement *> used;
    auto record = [&](const StartPlacement &p) {
        const SidePlacement *best = nullptr;
        int bestD = 3;
        for (int slot = 0; slot < 8; ++slot)
            for (const SidePlacement *sp : sidePlacements(mission, slot))
                if (sp->type == p.type && !used.count(sp))
                    if (const int d = std::max(std::abs(sp->a - p.a), std::abs(sp->b - p.b)); d < bestD)
                        bestD = d, best = sp;
        if (!best)
            return std::pair{p.a, p.b};
        used.insert(best);
        return std::pair{best->a, best->b};
    };
    for (const StartPlacement &p : startPlacements(mission, side))
        if (const ObjectType *t = objectType(p.type); t && t->building && *t->model && !computerOnly.take(p)) {
            // On its footprint's middle, as the game puts it
            // (docs/engines/newworlds/systems/construction.md#building-placement), from its record's point.
            const auto [ra, rb] = record(p);
            const auto [x, y] = snapped(footprintOf(p.type), worldAt(ra, rb).first, worldAt(ra, rb).second);
            const ColonyBuilding c{t->name, t->model, int(std::lround(y / kBlock * 8)),
                                   int(std::lround(x / kBlock * 8))};
            if (std::string_view(t->name) == "colony-hub")
                out.insert(out.begin(), c);
            else
                out.push_back(c);
        }
    if (!out.empty() && out[0].name != "colony-hub")
        out.clear();
    return out;
}

namespace {

// The headless colony: the mission's own, else its hub where the
// recordings put the colony.
std::vector<ColonyBuilding> headlessColony(std::string_view mission, char side) {
    std::vector<ColonyBuilding> out = MissionSim::placedColony(mission, side);
    if (out.empty())
        if (const ColonySite site = colonySite(mission, side); site.a >= 0)
            out.push_back({"colony-hub", buildingModel("colony-hub", side), site.a, site.b});
    return out;
}

// The labels the side's own placements give the colony's starting buildings
// (C9's "mine1", R8's "primary-colony-building"), whatever owns them (the
// economy, or nothing but the world): each labelled placement on the
// nearest unlabelled building of its type within a block of it (the
// colony stands on its footprints' middles). The placements used go in
// claimed.
std::vector<std::string> colonyLabels(const std::vector<ColonyBuilding> &colony, std::string_view mission, int slot,
                                      std::set<const SidePlacement *> &claimed) {
    std::vector<std::string> out(colony.size());
    for (const SidePlacement *p : sidePlacements(mission, slot)) {
        const ObjectType *t = objectType(p->type);
        if (!t || !t->building || !*p->label)
            continue;
        size_t best = colony.size();
        int bestDistance = 8 + 1; // a block, in map positions, and one
        for (size_t i = 0; i < colony.size(); ++i)
            if (const int d = std::abs(colony[i].a - p->a) + std::abs(colony[i].b - p->b);
                out[i].empty() && colony[i].name == t->name && d < bestDistance)
                best = i, bestDistance = d;
        if (best < colony.size()) {
            out[best] = p->label;
            claimed.insert(p);
        }
    }
    return out;
}

} // namespace

MissionSim::MissionSim(std::string_view mission, char side, const Ground &ground)
    : MissionSim(mission, side, ground.terrain(),
                 ColonyMap{[&ground](int bx, int by) { return ground.depositAt(bx, by); },
                           [&ground](int bx, int by) { return ground.depositAmount(bx, by); }},
                 ground.blocksWide(), ground.blocksHigh(), headlessColony(mission, side)) {
}

MissionSim::MissionSim(std::string_view mission, char side, Terrain terrain, const ColonyMap &map, int blocksWide,
                       int blocksHigh, std::vector<ColonyBuilding> colony, CarriedCapacity carried)
    : _mission(mission), _side(side), _player(side == 'K'   ? 1
                                              : side == 'R' ? 2
                                                            : 0),
      _blocksWide(blocksWide), _blocksHigh(blocksHigh), _ground(map), _colony(std::move(colony)) {
    _world = std::make_unique<World>(std::move(terrain));
    // The level's objects as it loads knock down the decor in their blocks
    // (0x58626b sets the flag at 0x5862a5, clears it at 0x586462); nothing
    // placed after does (World::knockDown).
    _world->setKnockDown(true);
    _world->preparePaths();
    // The game's default stock (docs/engines/newworlds/systems/economy.md#the-stock), or the mission's own;
    // the Romulan recordings start a construction yard's cost short.
    Stock stock = _side == 'R' ? Stock{500, 988, 2211, 497, 3500, 5000} : Stock{500, 1000, 2300, 500, 4000, 5000};
    startStock(_mission, _side, stock);
    _economy = std::make_unique<Economy>(_side, stock, carried.capacity, map, carried.bank);
    _economy->setOfficers(int(officers(_mission, _player).size()));
    _economy->setTransports(true);
    _economy->setGround([w = _world.get()](float x, float y) { return w->groundAt(x, y); });
    for (const ColonyBuilding &c : _colony) {
        const auto [x, y] = worldAt(c.a, c.b);
        _structureIds.push_back(_economy->addBuilt(c.name, x, y));
    }
    if (std::any_of(_colony.begin(), _colony.end(), [](const ColonyBuilding &c) { return c.name == "vehicle-yard"; }))
        _economy->startingYardStock();
    // The other sides as the mission places them, and the colony's own
    // buildings as things they can shoot at.
    _ai = std::make_unique<AiSides>(_mission, _player, *_world);
    _ai->setGround(map);
    // The devices the player's side's orders want (J8's, R9's), of the
    // colony's own yards, once it can pay for one (asked again each second
    // till then, so without the "held up" report each time).
    _ai->setPlayerYards([this](int type) {
        const VehicleType *v = orderOnlyVehicle(type);
        const Stock st = _economy->stock();
        for (int m = 0; v && m < kMaterials; ++m)
            if (st[size_t(m)] < v->cost[size_t(m)])
                return false;
        return v && _economy->orderVehicle(*v);
    });
    _ai->setPlayerBuild([this](const std::string &name, float x, float y) {
        const int a = int(std::lround(y / kBlock * 8));
        const int b = int(std::lround(x / kBlock * 8));
        const int index = placeUpgrade(name, buildingModel(name, _side), a, b, x, y);
        return index < 0 || size_t(index) >= _colonyObjects.size() ? 0 : _colonyObjects[size_t(index)];
    });
    _ai->start();
    // One mixed-ore counter for every colony's mines, as the game's.
    _economy->setOreCycle(&_oreCycle);
    _ai->setOreCycle(&_oreCycle);
    // Every side's starting tolerances towards those it is neutral to.
    for (const SideInfo *info : slotsOf(_mission))
        for (int to = 0; to < 7; ++to)
            if (info->stance[size_t(to)] == 2)
                setNeutralThreshold(info->slot, to);
    std::set<const SidePlacement *> labelled;
    const std::vector<std::string> labels = colonyLabels(_colony, _mission, _player, labelled);
    for (size_t i = 0; i < _colony.size(); ++i)
        spawnColonyObject(i, labels[i]);
    _script = findMissionScript(_mission, _side);
    _fieldWork = std::make_unique<FieldWork>(_mission, _player, *_world,
                                             _script ? _script->sites : std::map<std::string, std::pair<int, int>>{});
    _fieldWork->placeOfficers();
    // (A capture ordered while an APC's plan was held, given as it ends.)
    _world->setCaptureOrder([this](int unit, int target) { return _fieldWork->capture(unit, target); });
    _research = std::make_unique<Research>(_mission, _player);
    _effects = std::make_unique<ScriptEffects>(_player, *_world, _ai.get(), _economy.get(), _script);

    // The mission's own vehicles (docs/engines/newworlds/systems/starts.md#starting-colonies): bees inside
    // the hub (the construction and cargo bees flying out to work); those
    // that fight, scout or scan in the colony's parking groups (joinLaager:
    // 16 to a block, the first round the hub), put straight in their
    // places whatever spot the mission gives; unarmed APCs in the hub (the
    // colony's transports); the rest at their records' own points.
    // Without any, four ground scouts in a row south of the hub. Each on
    // the nearest open tile.
    float hx = float(_blocksWide) * kBlock / 2;
    float hy = float(_blocksHigh) * kBlock / 2;
    if (!_colony.empty())
        std::tie(hx, hy) = worldAt(_colony[0].a, _colony[0].b);
    float anchorX = hx;
    float anchorY = hy; // (the hub as placed: its footprint's middle)
    if (!_colonyObjects.empty())
        if (const Unit *hub = _world->unit(_colonyObjects[0]))
            anchorX = hub->x, anchorY = hub->y;
    auto onHub = [&](const StartPlacement &p) {
        return !_colony.empty() && p.a == _colony[0].a && p.b == _colony[0].b;
    };
    auto bee = [](int type) {
        const CombatType *ct = combatType(type);
        return ct && isBee(*ct);
    };
    struct Start {
        UnitKind kind;
        float x;
        float y;
        int type;
        std::string label; // its selection set's (the level's named record)
        bool park = false; // into the colony's parking groups
    };
    // A starting object's set, from the level's named record of its type
    // at its spot (the two tables round the spot differently: within an
    // eighth either way), each record taken once.
    std::vector<const SidePlacement *> named;
    for (const SidePlacement *sp : sidePlacements(_mission, _player))
        if (*sp->label)
            named.push_back(sp);
    auto labelFor = [&](const StartPlacement &sp) -> std::string {
        for (auto it = named.begin(); it != named.end(); ++it)
            if ((*it)->type == sp.type && std::abs((*it)->a - sp.a) <= 1 && std::abs((*it)->b - sp.b) <= 1) {
                std::string label = (*it)->label;
                named.erase(it);
                return label;
            }
        return {};
    };
    std::vector<Start> start;
    ComputerOnly computerOnly(_mission, _side);
    StartClaims claims(_mission, _player, _player);
    for (const StartPlacement &p : startPlacements(_mission, _side)) {
        const ObjectType *t = objectType(p.type);
        if (!t || t->building || computerOnly.take(p))
            continue;
        const CombatType *ct = combatType(p.type);
        if ((onHub(p) || !_colony.empty()) && bee(p.type)) {
            ++_housed;
            ++_beesHoused[ct->name];
        } else if (!_colony.empty() && ct && std::string_view(ct->name) == "unarmed-apc") {
            ++_garage; // the colony's transports start in the hub
        } else if (*t->model) {
            auto [x, y] = worldAt(p.a, p.b);
            float sx = 0;
            float sy = 0;
            const auto claimed = ct ? claims.take(p.type) : std::nullopt;
            const bool park =
                !claimed && !_colony.empty() && ct && joinsRallyGroup(*ct); // (wherever it starts: 0x588495)
            if (claimed)
                std::tie(sx, sy) = *claimed; // (taken by an order going at the start: on its post)
            else if (park)
                sx = x, sy = y; // (placed in its group's place below)
            else
                sx = x, sy = y; // (at its record's own point, as the game's: 0x583320)
            start.push_back({UnitKind{t->name, t->model, kPaceSpeed * t->pace}, sx, sy, p.type, labelFor(p), park});
        }
    }
    _economy->setBees(_beesHoused["construction-bee"], _beesHoused["cargo-bee"], _beesHoused["worker-bee"]);
    if (start.empty())
        for (int i = 0; i < 4; ++i)
            start.push_back({groundScout(_side), hx + (float(i) - 1.5f) * 2500, hy - 1.4f * kTile, 0, {}});
    for (const Start &at : start) {
        const LaagerPlace parked = at.park ? joinLaager(*_world, _player, -1, anchorX, anchorY) : LaagerPlace{};
        const auto [px, py] = _world->openSpot(at.park ? parked.x : at.x, at.park ? parked.y : at.y);
        if (const CombatType *ct = combatType(at.type)) {
            const int id = spawnObject(*_world, _player, _side, *ct, px, py, at.label, at.kind.model, true);
            setLaagerMember(*_world, parked, id);
            _world->unit(id)->kind = at.kind;
        } else {
            _world->unit(_world->addUnit(_side, at.kind, px, py, 3.1416f / 2))->slot = _player;
        }
    }
    // The player's own named objects the colony doesn't cover (K7's escape
    // pods, R8's abandoned base and its turrets): placed for the scripts.
    // (The colony's own carry their labels.)
    for (const SidePlacement *p : sidePlacements(_mission, _player))
        if (const CombatType *t = combatType(p->type); t && *p->label && t->building && !labelled.count(p)) {
            const auto [x, y] = worldAt(p->a, p->b);
            spawnObject(*_world, _player, _side, *t, x, y, p->label, p->model, true);
        }

    // The fog, marked for everyone placed; repairs; hits lessened by
    // shield fields and security officers, made stronger by them; the
    // defensive turrets' power.
    _fog = std::make_unique<Fog>(_blocksWide, _blocksHigh);
    _ai->setSeen([this](int slot, int bx, int by) { return _fog->has(bx, by, Fog::kSeen, slot); });
    _fog->refresh(*_world);
    _fieldWork->setFog(_fog.get());
    _repairs = std::make_unique<Repairs>(*_world);
    _repairs->setEngineering([this](int id) { return _fieldWork->skill(id, 1); });
    _world->setDamage([this](const Unit &target, float damage) {
        return shieldedDamage(target, damage, _fog.get(), target.slot == _player ? _fieldWork->skill(target.id, 2) : 0);
    });
    _world->setShotPower([this](const Unit &turret, float power) {
        if (turret.slot == _player) {
            for (size_t i = 0; i < _colonyObjects.size() && i < _structureIds.size(); ++i)
                if (_colonyObjects[i] == turret.id)
                    return _economy->spend(_structureIds[i], power);
            return true;
        }
        return _ai->payShot(turret, power);
    });
    _world->setMarksmanship(
        [this](const Unit &shooter) { return shooter.slot == _player ? _fieldWork->skill(shooter.id, 2) : 0.0f; });

    // The start placed: no more knocking down.
    _world->setKnockDown(false);
    // Units placed where they can't move.
    for (const Unit &u : _world->units())
        if (!u.building && !u.flies && !_world->passableAt(u.x, u.y)) {
            _placedBadly.insert(u.id);
            note("placed on ground it can't move on: slot " + std::to_string(u.slot) + " " + u.name + " at " +
                 mapPosition(u.x, u.y));
        }
    if (_script) {
        _run = std::make_unique<MissionRun>(*_script, findMissionScript("generic", 'F'));
        const ScriptEvent startEvent{"start", {}};
        deliver(startEvent, _run->fire(startEvent));
    }
}

std::string finishedClip(const std::string &building, char side) {
    const BuildingType *b = buildingType(building);
    const CombatType *t = typeNamed(b && !b->upgradeOf.empty() ? b->upgradeOf : building, side, true);
    return t && t->race == side ? buildingFinishedClip(t->id) : std::string();
}

// A colony building as something the other sides can shoot at (its
// side's type of that name).
namespace {
// The side's building of that name.
const CombatType *buildingOfSide(const std::string &name, char side) {
    const CombatType *t = typeNamed(name, side, true);
    return t && t->race == side ? t : nullptr;
}
} // namespace

void MissionSim::spawnColonyObject(size_t index, const std::string &label) {
    if (_colonyObjects.size() <= index)
        _colonyObjects.resize(index + 1, 0);
    const ColonyBuilding &c = _colony[index];
    if (const CombatType *t = buildingOfSide(c.name, _side)) {
        const auto [x, y] = worldAt(c.a, c.b);
        _colonyObjects[index] = spawnObject(*_world, _player, _side, *t, x, y, label, c.model, true);
    }
}

bool MissionSim::placementSpot(const std::string &name, float x, float y, int &a, int &b, bool &fits) const {
    const CombatType *t = buildingOfSide(name, _side);
    if (!t)
        return false;
    const auto [sx, sy] = snapped(footprintOf(t->id), x, y);
    a = int(std::lround(sy / kBlock * 8)), b = int(std::lround(sx / kBlock * 8));
    const auto seen = [this](int bx, int by) { return _fog->has(bx, by, Fog::kSeen, _player); };
    const auto ore = [this](int bx, int by) {
        return _ground.depositKind && _ground.depositAmount && _ground.depositKind(bx, by) > 0 &&
               _ground.depositAmount(bx, by) > 0;
    };
    fits = placementTest(*_world, t->id, x, y, _player, seen, ore) == PlaceFail::kNone;
    return true;
}

int MissionSim::placeBuilding(const std::string &name, const std::string &model, int a, int b) {
    const auto [x, y] = worldAt(a, b);
    int sa = 0;
    int sb = 0;
    bool fits = false;
    if (placementSpot(name, x, y, sa, sb, fits) && !fits)
        return -1;
    return placeUpgrade(name, model, a, b, x, y);
}

int MissionSim::placeUpgrade(const std::string &name, const std::string &model, int a, int b, float x, float y) {
    const int id = _economy->order(name, x, y, int(x / kTile), int(y / kTile));
    if (id == 0)
        return -1;
    _colony.push_back({name, model, a, b});
    _structureIds.push_back(id);
    spawnColonyObject(_colony.size() - 1);
    return int(_colony.size()) - 1;
}

bool MissionSim::raze(int unit) {
    for (size_t i = 0; i < _colonyObjects.size() && i < _structureIds.size(); ++i) {
        if (_colonyObjects[i] != unit || !_economy->raze(_structureIds[i]))
            continue;
        // Its officers go to the hub; then it stands empty and is razed.
        const int hub = _colonyObjects.empty() ? 0 : _colonyObjects[0];
        for (size_t o = 0; hub > 0 && o < _fieldWork->officers().size(); ++o)
            if (_fieldWork->officers()[o].in == unit)
                _fieldWork->moveOfficer(o, hub);
        _razing.push_back(unit);
        return true;
    }
    return false;
}

bool MissionSim::cancelBuild(int structure) {
    if (!_economy->cancel(structure))
        return false;
    for (size_t i = 0; i < _structureIds.size() && i < _colonyObjects.size(); ++i)
        if (_structureIds[i] == structure && _colonyObjects[i] > 0) {
            _world->remove(_colonyObjects[i]);
            _colonyObjects[i] = -2;
        }
    return true;
}

bool MissionSim::razing(int unit) const {
    return std::find(_razing.begin(), _razing.end(), unit) != _razing.end();
}

void MissionSim::setPosture(int slot, int posture) {
    const char race = _ai->raceOf(slot);
    for (int s = 0; s < 7; ++s)
        if (s != _player && (s == slot || (race != '?' && _ai->raceOf(s) == race))) {
            _world->setStance(_player, s, posture);
            if (posture == 2)
                setNeutralThreshold(_player, s);
        }
}

// As the game's stance setter does when a side turns neutral: its count of
// shots taken starts again, against its tolerance towards the attacker.
void MissionSim::setNeutralThreshold(int target, int attacker) {
    const SideInfo *info = sideInfo(_mission, target);
    _hits[size_t(target)][size_t(attacker)] = 0;
    _threshold[size_t(target)][size_t(attacker)] = info ? info->tolerance[size_t(attacker)] : 1;
}

void MissionSim::fireScript(const ScriptEvent &e) {
    if (_run && !_run->finished())
        deliver(e, _run->fire(e));
}

void MissionSim::runTimers(double seconds) {
    if (_run && !_run->finished())
        deliver({"timer", {}}, _run->advance(seconds));
}

std::vector<MissionSim::Said> MissionSim::takeSaid() {
    std::vector<Said> out;
    out.swap(_said);
    return out;
}

std::vector<std::string> MissionSim::takeVoices() {
    std::vector<std::string> out;
    out.swap(_voices);
    return out;
}

bool MissionSim::alerted(int unit) const {
    auto it = _alerts.find(unit);
    return it != _alerts.end() && _world->tick() - it->second < kAlertTicks;
}

std::vector<WorldEvent> MissionSim::takeEvents() {
    std::vector<WorldEvent> out;
    out.swap(_events);
    return out;
}

void MissionSim::note(const std::string &line) {
    char at[32];
    std::snprintf(at, sizeof at, "%5.0f s  ", _clock);
    _log.push_back(at + line);
}

void MissionSim::advance(double seconds, const std::function<void()> &beforeTick) {
    // Whole ticks, the rest kept for the next call: a run is the same
    // whether it's moved on a frame (1/60 s) or a second at a time.
    _pending += std::max(seconds, 0.0);
    while (_pending >= kTick - 1e-9) {
        _pending = std::max(_pending - kTick, 0.0);
        if (_pending < 1e-9) // (a frame's rounding: 3 x 1/60 s is a tick)
            _pending = 0;
        if (beforeTick)
            beforeTick();
        step();
    }
}

double MissionSim::tickShare() const {
    return std::clamp(_pending / kTick, 0.0, 1.0);
}

void MissionSim::dangerAlert(const Unit *t) {
    const CombatType *ct = t ? combatType(t->type) : nullptr;
    if (t && t->building && t->built >= 1 && ct && (ct->mask & 0xe) && _clock - _lastAttackVoice >= kAttackVoiceEvery) {
        _voices.push_back("attack");
        _lastAttackVoice = _clock;
    }
}

void MissionSim::step() {
    const double dt = kTick;
    ++_ticks;
    _clock = double(_ticks) * kTick;
    const bool second = _ticks % 20 == 0;
    std::vector<ScriptEvent> happened;
    _repairs->advance(dt);
    _world->advance(dt);
    // (The sides' and AIs' parts run after every object's update, 0x52d260:
    // their orders take effect the next tick.)
    _ai->advance(dt);
    _fog->tick(*_world);
    // What combat did: a side shot at by one it is neutral to turning
    // hostile to it after its tolerance of shots (STNW.exe's weapon fire,
    // 0x5cdec0: any side, not only the player); the colony's buildings lost.
    const auto events = _world->takeEvents();
    for (const WorldEvent &e : events) {
        if (e.kind == WorldEvent::kShot && e.toSlot >= 0 && e.toSlot < 7 && e.fromSlot >= 0 && e.fromSlot < 7 &&
            e.toSlot != e.fromSlot && _world->stance(e.toSlot, e.fromSlot) == 2) {
            int &hits = _hits[size_t(e.toSlot)][size_t(e.fromSlot)];
            if (++hits >= _threshold[size_t(e.toSlot)][size_t(e.fromSlot)]) {
                _world->setStance(e.toSlot, e.fromSlot, 3);
                _threshold[size_t(e.toSlot)][size_t(e.fromSlot)] = 0;
            }
        }
        if (e.kind == WorldEvent::kHit)
            _struck[e.from] = e.to;
        if (e.kind == WorldEvent::kBurst)
            _struck[e.from] = 0; // (the ground)
        // A hit: an alert on what it struck; on one of the colony's
        // finished buildings, the colony-in-danger alert (0x5c4b20 ->
        // 0x4df380: a small or large building or a mine, class bits 0xe,
        // not a turret; any hit, by anyone; once in 30 s, all alike).
        if (e.kind == WorldEvent::kHit && e.toSlot == _player) {
            _alerts[e.to] = _world->tick();
            dangerAlert(_world->unit(e.to));
        }
        if (e.kind != WorldEvent::kDestroyed)
            continue;
        _fieldWork->destroyed(e.what.id);
        for (size_t i = 0; i < _colonyObjects.size(); ++i)
            if (_colonyObjects[i] == e.what.id) {
                _colonyObjects[i] = -1;
                if (i < _structureIds.size()) {
                    _economy->remove(_structureIds[i]);
                    // Bees docked inside it went with it: the hub's counts drop.
                    const auto lost = _economy->takeLostBees();
                    _beesHoused["construction-bee"] -= lost[0];
                    _beesHoused["cargo-bee"] -= lost[1];
                    _beesHoused["worker-bee"] -= lost[2];
                }
            }
        note("destroyed: slot " + std::to_string(e.what.slot) + " " + e.what.name + " at " +
             mapPosition(e.what.x, e.what.y));
    }
    _events.insert(_events.end(), events.begin(), events.end());
    auto said = _ai->observe(events);
    happened.insert(happened.end(), said.begin(), said.end());
    rollOut();
    runTransports(dt);
    // Buildings being razed: once empty, gone (the game's own blow,
    // through the usual destruction).
    for (auto it = _razing.begin(); it != _razing.end();) {
        int structure = 0;
        for (size_t i = 0; i < _colonyObjects.size() && i < _structureIds.size(); ++i)
            if (_colonyObjects[i] == *it)
                structure = _structureIds[i];
        if (!structure) {
            it = _razing.erase(it);
        } else if (_economy->evacuated(structure)) {
            if (Unit *u = _world->unit(*it))
                u->hp = 0;
            it = _razing.erase(it);
        } else {
            ++it;
        }
    }
    auto done = _effects->advance(dt);
    for (const int id : _effects->takeStruck()) // (a meteor's hit alerts as a shot's)
        if (const Unit *t = _world->unit(id); t && t->slot == _player)
            dangerAlert(t);
    happened.insert(happened.end(), done.begin(), done.end());
    auto found = _research->advance(dt);
    happened.insert(happened.end(), found.begin(), found.end());
    auto worked = _fieldWork->advance(dt, [this](const ScriptEvent &e) { return _run && _run->handles(e); });
    happened.insert(happened.end(), worked.begin(), worked.end());
    if (second)
        sightings(happened);
    // The economy: what COLONY SIZE counts beside its buildings
    // (docs/engines/newworlds/systems/economy.md#the-economy): the side's vehicles but its
    // transports, its bees, and objects the economy doesn't hold (escape
    // pods, the containment device, R8's inert buildings); then construction, power, mining;
    // the buildings' progress and efficiency back on their objects.
    _economy->setVehicles(int(std::count_if(_world->units().begin(), _world->units().end(),
                                            [&](const Unit &u) {
                                                return u.slot == _player && u.name != "unarmed-apc" &&
                                                       (!u.building || u.name == "escape-pod" ||
                                                        u.name == "containment-device" ||
                                                        u.name.rfind("inert-", 0) == 0);
                                            })) +
                          int(_economy->bees().size()));
    // What the economy reports: its officers' lines (for the screen), the
    // reports that raise an alert (a mine exhausted, a crew beamed down),
    // the rest for the script.
    for (ScriptEvent &e : _economy->advance(dt)) {
        if (e.kind == "officer") {
            _voices.push_back(e.args.empty() ? std::string() : e.args[0]);
            continue;
        }
        // A building finished: its clip, whether or not the script hears
        // it (the economy's are the player's alone).
        if (e.kind == "built" && !e.args.empty())
            if (std::string clip = finishedClip(e.args[0], _side); !clip.empty())
                _voices.push_back(std::move(clip));
        // A vehicle finished: the script hears built <type> as it rolls
        // out (rollOut), by the name it knows it by, not the panel's.
        if (e.kind == "vehicle-built")
            continue;
        auto alertOn = [&](int structure) {
            for (size_t i = 0; i < _structureIds.size() && i < _colonyObjects.size(); ++i)
                if (_structureIds[i] == structure && _colonyObjects[i] > 0) {
                    _alerts[_colonyObjects[i]] = _world->tick();
                    // (Its report flashes it on the Tricorder as a hit does:
                    // STNW.exe's report, 0x5c9980, sets the same flag,
                    // 0x5c9a05, from the hub's crew down, 0x5e90c9, and a
                    // mine's exhaustion, 0x5effc9.)
                    if (Unit *u = _world->unit(_colonyObjects[i]))
                        u->reportedTick = _world->tick();
                }
        };
        if (e.kind == "beamed-down" && !e.args.empty()) {
            alertOn(std::atoi(e.args[0].c_str()));
            continue;
        }
        if (e.kind == "mine-exhausted")
            for (const ColonyStructure &c : _economy->structures())
                if (isMineType(c.type) && mineReportPlace(c) == std::pair(e.a, e.b))
                    alertOn(c.id);
        happened.push_back(std::move(e));
    }
    for (size_t i = 0; i < _colonyObjects.size() && i < _structureIds.size(); ++i)
        if (Unit *u = _colonyObjects[i] > 0 ? _world->unit(_colonyObjects[i]) : nullptr)
            for (const ColonyStructure &c : _economy->structures())
                if (c.id == _structureIds[i])
                    u->built = c.progress, u->efficiency = _economy->efficiency(c);
    // The colony's state for the scripts' monitors: the stock once a
    // second, its building counts as they change.
    if (second) {
        const Stock st = _economy->stock();
        for (int m = 0; m < kMaterials; ++m) {
            std::string name = materialName(m);
            std::transform(name.begin(), name.end(), name.begin(),
                           [](unsigned char c) { return char(std::tolower(c)); });
            happened.push_back({"stock", {name, std::to_string(st[size_t(m)])}});
        }
    }
    std::map<std::string, int> counts;
    for (const ColonyStructure &c : _economy->structures())
        counts[c.type] += c.progress >= 1;
    for (const auto &[type, n] : counts)
        if (auto it = _lastCounts.find(type); it == _lastCounts.end() || it->second != n)
            happened.push_back({"count", {type, std::to_string(n)}});
    for (const auto &[type, n] : _lastCounts)
        if (!counts.count(type))
            happened.push_back({"count", {type, "0"}});
    _lastCounts = std::move(counts);
    if (second)
        watchUnits();
    // The script hears what happened, and its timers run.
    if (_run && !_run->finished()) {
        for (const ScriptEvent &e : happened)
            deliver(e, _run->fire(e));
        deliver({"timer", {}}, _run->advance(dt));
    }
}

// The colony's buildings' officer terms (the best officer posted of its
// speciality; an upgrade, with no object of its own, its host's) and
// health; vehicles out of the yards: bees into the hub, the rest at their
// yard's dock's DEPARTURE point, armed ones on to the rally point.
void MissionSim::rollOut() {
    for (size_t i = 0; i < _colonyObjects.size() && i < _structureIds.size(); ++i) {
        const BuildingType *b = buildingType(_colony[i].name);
        const int wanted = b ? b->speciality : 0;
        int in = _colonyObjects[i];
        // (An upgrade's or add-on's host: the building it's fitted to.)
        const ColonyStructure *fitted = b && !b->upgradeOf.empty() ? _economy->structure(_structureIds[i]) : nullptr;
        for (size_t j = 0; fitted && j < _structureIds.size() && j < _colonyObjects.size(); ++j)
            if (_structureIds[j] == fitted->host)
                in = _colonyObjects[j];
        float best = 0;
        for (const FieldWork::OfficerAt &o : _fieldWork->officers())
            if (o.in == in && o.in > 0 && o.officer->speciality == wanted)
                best = std::max(best, o.skill);
        _economy->setOfficer(_structureIds[i], best);
        if (const Unit *u = _colonyObjects[i] > 0 ? _world->unit(_colonyObjects[i]) : nullptr)
            _economy->setHealth(_structureIds[i], u->hp / u->maxHp);
    }
    for (const auto &[type, yard] : _economy->takeVehicles()) {
        // The script hears of it by its type's name (the economy's own
        // report names its panel line: kept from the script); not of a
        // bee, which goes into the hub with no word from Engineering.
        const VehicleType *v = vehicleType(type);
        if (const CombatType *ct = combatType(type); ct && !(v && v->bee()))
            fireScript({"built", {ct->name}});
        if (v && v->bee()) {
            ++_housed;
            if (const CombatType *ct = combatType(type))
                ++_beesHoused[ct->name];
            _economy->setBees(_beesHoused["construction-bee"], _beesHoused["cargo-bee"], _beesHoused["worker-bee"]);
            continue;
        }
        if (const CombatType *ct = combatType(type);
            ct && std::string_view(ct->name) == "unarmed-apc" && _economy->hub()) {
            ++_garage; // it drives into the hub, a transport
            continue;
        }
        // Out of the yard's dock, at its DEPARTURE point (as a natives'
        // factory's unit).
        float x = float(_blocksWide) * kBlock / 2;
        float y = float(_blocksHigh) * kBlock / 2;
        if (const ColonyStructure *c = _economy->structure(yard))
            std::tie(x, y) = _economy->rollOutSpot(*c);
        const ObjectType *t = objectType(type);
        const CombatType *ct = combatType(type);
        if (!ct || (!t && !orderOnlyVehicle(type)))
            continue;
        const auto [px, py] = _world->openSpot(x, y);
        const int id = spawnObject(*_world, _player, _side, *ct, px, py, {}, t ? t->model : "", true);
        if (t)
            _world->unit(id)->kind = UnitKind{t->name, t->model, kPaceSpeed * t->pace};
        // A device goes to the order that asked for it; an armed one
        // drives on to the rally point.
        if (orderOnlyVehicle(type) && _ai->delivered(type, id))
            continue;
        if (ct->weapon.kind != WeaponKind::kNone && !_colony.empty()) {
            const auto [hx, hy] = worldAt(_colony[0].a, _colony[0].b);
            const LaagerPlace at = joinLaager(*_world, _player, id, hx, hy);
            const auto [qx, qy] = _world->openSpot(at.x, at.y);
            _world->rally(id, qx, qy);
        }
    }
}

void MissionSim::useModels(const Archives &archives) {
    // Read now, all of it: the sim keeps no hold on the archives, which
    // may go before it does (the callbacks below own what they use).
    // Each building's dock (docs/engines/newworlds/systems/bees.md#docking): its model's dock points, by
    // the .mdl's names for the .geo's attachments.
    auto dockAt = [&archives](const std::string &geoName) {
        Economy::DockPoints d;
        if (geoName.rfind("geo/", 0) != 0)
            return d;
        const std::string mdlName = "mdl/" + geoName.substr(4, geoName.size() - 8) + ".mdl";
        GeoModel geo;
        MdlModel mdl;
        bool haveGeo = false;
        bool haveMdl = false;
        for (const auto &a : archives) {
            std::vector<uint8_t> data;
            if (const CatEntry *e = !haveGeo ? a->find(geoName) : nullptr; e && !a->read(*e, data))
                haveGeo = !parseGeo(data, geo);
            if (const CatEntry *e = !haveMdl ? a->find(mdlName) : nullptr; e && !a->read(*e, data))
                haveMdl = !parseMdl(data, mdl);
        }
        if (haveGeo)
            d.radius = geo.radius; // (its bees lost within 1.5 times it, docs/engines/newworlds/systems/bees.md#bees)
        if (!haveGeo || !haveMdl)
            return d;
        auto point = [&](const char *name, std::array<float, 3> &out) {
            for (const MdlModel::Name &n : mdl.points)
                if (n.name == name && n.value >= 0 && size_t(n.value) < geo.attachments.size()) {
                    const auto &p = geo.attachments[size_t(n.value)].position;
                    out = {p.x, p.y, p.z};
                    return true;
                }
            return false;
        };
        d.known = point("VEHICLE_DOCK_ARRIVAL", d.arrival) && point("VEHICLE_DOCK_CAPTURE", d.capture) &&
                  point("VEHICLE_DOCK_LOCK", d.lock) && point("VEHICLE_DOCK_RELEASE", d.release) &&
                  point("VEHICLE_DOCK_DEPARTURE", d.departure);
        // (Turned as the building stands: a half turn from the model's axes,
        // WorldView::setBuildings.)
        for (auto *p : {&d.arrival, &d.capture, &d.lock, &d.release, &d.departure})
            (*p)[0] = -(*p)[0], (*p)[1] = -(*p)[1];
        // Vertical: CAPTURE to LOCK within 10 degrees of straight up or down.
        const float dx = d.lock[0] - d.capture[0];
        const float dy = d.lock[1] - d.capture[1];
        const float dz = d.lock[2] - d.capture[2];
        d.vertical =
            d.known && std::abs(dz) >= maths::cos(10 * 3.14159265f / 180) * maths::hypot(maths::hypot(dx, dy), dz);
        return d;
    };
    auto dockOf = [&dockAt, side = _side](const std::string &type) { return dockAt(buildingModel(type, side)); };
    auto docks = std::make_shared<std::map<std::string, Economy::DockPoints>>();
    for (const BuildingType &b : buildingTypes())
        (*docks)[b.id] = dockOf(b.id);
    for (const ColonyBuilding &c : _colony)
        if (!docks->count(c.name))
            (*docks)[c.name] = dockOf(c.name);
    _economy->setDocks([docks](const std::string &type) {
        const auto it = docks->find(type);
        return it == docks->end() ? Economy::DockPoints{} : it->second;
    });
    // Each building's construction sections, from its deconstructed model
    // (docs/engines/newworlds/systems/construction.md#construction): <stem>_d.geo (<stem>d.geo for a stem
    // ending _a; prostor's is prost_d, landpad's landpd_d). An upgrade's is
    // its building's at the stage: <stem>_bd improved, <stem>_cd advanced
    // (fch_bd, rcy_bd from rcy_a).
    auto sections = std::make_shared<std::map<std::string, std::array<int, 4>>>();
    // And where its construction bee ends each section, as the map draws
    // it at work (WorldView's bees at work): the section's last cell
    // (sectionEndCell), the bee's grab tip on its middle, its body 369.4
    // out along the face's outward normal, the site drawn as its finished
    // building stands (a half turn from the model's axes, at its type's
    // scale, raised as far as the finished model reaches below its
    // origin); its -y along the face inward, nosed down by the normal's
    // height, on a level face its top along the cell's own up.
    auto poses = std::make_shared<std::map<std::string, std::array<Economy::SitePose, 4>>>();
    auto sitePoses = [&archives](const GeoModel &site, const std::string &model, const std::string &rawModel) {
        std::array<Economy::SitePose, 4> out{};
        float scale = 1;
        for (int id = 1; id < 400; ++id)
            if (const CombatType *t = combatType(id);
                t && t->building && *t->model && t->scale > 0 && rawModel == t->model) {
                scale = t->scale;
                break;
            }
        float zMin = 0;
        for (const auto &a : archives)
            if (const CatEntry *e = a->find(model)) {
                std::vector<uint8_t> data;
                GeoModel built;
                if (!a->read(*e, data) && !parseGeo(data, built))
                    zMin = built.zMin;
                break;
            }
        const float lift = std::max(0.0f, -zMin) * scale;
        const float reach = 369.4f;
        for (size_t k = 0; k < 4; ++k) {
            std::array<float, 3> at{};
            std::array<float, 3> n{};
            if (!sectionEndCell(site, k, at, n))
                continue;
            Economy::SitePose &p = out[k];
            p.known = true;
            p.body = {-(at[0] * scale + n[0] * reach), -(at[1] * scale + n[1] * reach),
                      lift + at[2] * scale + n[2] * reach};
            const float wnx = -n[0];
            const float wny = -n[1];
            const float wnz = n[2];
            float a = 3.14159265f;
            if (maths::hypot(wnx, wny) > 1e-3f) {
                a = maths::atan2(-wnx, wny);
            } else {
                const auto faces = constructionFaces(site);
                const FaceGrid fg = faceGrid(site, faces[k].back().first);
                const float ux = -float(fg.up[0]);
                const float uy = -float(fg.up[1]);
                if (maths::hypot(ux, uy) > 1e-3f)
                    a = maths::atan2(ux, -uy);
            }
            p.heading = std::remainder(a - 3.14159265f / 2, 2 * 3.14159265f);
            p.pitch = maths::asin(std::clamp(-wnz, -1.0f, 1.0f));
        }
        return out;
    };
    for (const BuildingType &b : buildingTypes()) {
        const bool upgrade = !b.upgradeOf.empty();
        const auto ends = [&](const char *tail) {
            const size_t n = std::strlen(tail);
            return b.id.size() > n && b.id.compare(b.id.size() - n, n, tail) == 0;
        };
        const char stage = !upgrade ? 0 : ends("-upgrade") ? 'b' : ends("-advanced") ? 'c' : 0;
        if (upgrade && !stage)
            continue; // (an add-on: no model of its own)
        std::string model = buildingModel(upgrade ? b.upgradeOf : b.id, _side);
        for (char &ch : model)
            ch = ch == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(ch)));
        if (model.size() < 4 || model.compare(model.size() - 4, 4, ".geo") != 0)
            continue;
        const size_t slash = model.rfind('/') + 1;
        std::string stem = model.substr(slash, model.size() - 4 - slash);
        const bool lettered = stem.size() > 2 && stem.compare(stem.size() - 2, 2, "_a") == 0;
        if (stage)
            stem = (lettered ? stem.substr(0, stem.size() - 1) : stem + "_") + stage + "d";
        else
            stem = stem == "prostor" ? "prost_d" : stem == "landpad" ? "landpd_d" : lettered ? stem + "d" : stem + "_d";
        const std::string name = model.substr(0, slash) + stem + ".geo";
        for (const auto &a : archives)
            if (const CatEntry *e = a->find(name)) {
                std::vector<uint8_t> data;
                GeoModel geo;
                // (Weighted by the bee's cycles, cells of its faces.)
                if (!a->read(*e, data) && !parseGeo(data, geo) && geo.sections.size() == 4) {
                    (*sections)[b.id] = constructionCycles(geo);
                    (*poses)[b.id] = sitePoses(geo, model, buildingModel(upgrade ? b.upgradeOf : b.id, _side));
                }
                break;
            }
    }
    _economy->setSections([sections](const std::string &type) {
        const auto it = sections->find(type);
        return it == sections->end() ? std::array<int, 4>{} : it->second;
    });
    _economy->setSitePoses([poses](const std::string &type) {
        const auto it = poses->find(type);
        return it == poses->end() ? std::array<Economy::SitePose, 4>{} : it->second;
    });
    // The natives' factories' and the other colonies' buildings', by
    // model.
    auto modelDocks = std::make_shared<std::map<std::string, Economy::DockPoints>>();
    for (const std::string &model : _ai->dockModels())
        (*modelDocks)[model] = dockAt(model);
    _ai->setDocks([modelDocks](const std::string &model) {
        const auto it = modelDocks->find(model);
        return it == modelDocks->end() ? Economy::DockPoints{} : it->second;
    });
    // Where an APC goes in to capture a building: its dock's DEPARTURE
    // point, by the building's model (every building type's).
    auto entries = std::make_shared<std::map<std::string, std::array<float, 2>>>();
    for (int id = 0; id < 512; ++id)
        if (const CombatType *t = combatType(id); t && t->building && t->model && *t->model) {
            std::string model = t->model;
            for (char &ch : model)
                ch = ch == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(ch)));
            if (!entries->count(model))
                if (const Economy::DockPoints d = dockAt(model); d.known)
                    (*entries)[model] = {d.departure[0], d.departure[1]};
        }
    _fieldWork->setTeamDoors([this](int building, bool in) { return _ai->captureDoors(building, in); });
    _fieldWork->setDockBusy([this](int building) { return _ai->dockBusy(building); });
    _fieldWork->setEntry([entries](const Unit &b, float &x, float &y) {
        const CombatType *t = combatType(b.type);
        std::string model = !b.kind.model.empty() ? b.kind.model : t && t->model ? t->model : "";
        for (char &ch : model)
            ch = ch == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(ch)));
        const auto it = entries->find(model);
        if (it == entries->end())
            return false;
        x = b.x + it->second[0], y = b.y + it->second[1];
        return true;
    });
    // Each model's bounds radius, by name, from the first archive that
    // has it.
    auto radii = std::make_shared<std::map<std::string, float>>();
    auto bottoms = std::make_shared<std::map<std::string, float>>(); // each model's lowest z
    // Each model with a gun's muzzle, and its model description (the fire task's
    // line, World::muzzleAt).
    struct Gun {
        GeoModel geo;
        MdlModel mdl;
    };
    auto guns = std::make_shared<std::map<std::string, Gun>>();
    const ModelDescriptions modelDescriptions(archives);
    for (const auto &a : archives)
        for (const CatEntry &e : a->entries()) {
            if (e.name.size() < 4 || e.name.compare(e.name.size() - 4, 4, ".geo") != 0)
                continue;
            auto [it, fresh] = radii->try_emplace(e.name, 0.0f);
            std::vector<uint8_t> data;
            GeoModel geo;
            if (fresh && !a->read(e, data) && !parseGeo(data, geo)) {
                it->second = geo.radius, (*bottoms)[e.name] = geo.zMin;
                Gun g;
                GeoModel::Vec3 p{};
                if (geo.attachments.size() > 0 && modelDescriptions.find(e.name, g.mdl) &&
                    (muzzlePoint(geo, g.mdl, -1, 0, 0, p) || muzzlePoint(geo, g.mdl, 0, 0, 0, p))) {
                    g.geo = std::move(geo);
                    (*guns)[e.name] = std::move(g);
                }
            }
        }
    _world->setOriginLift([bottoms, radii](const Unit &u) {
        const CombatType *t = combatType(u.type);
        std::string model = !u.kind.model.empty() ? u.kind.model : t ? t->model : "";
        for (char &c : model)
            c = c == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(c)));
        const auto it = model.empty() ? bottoms->end() : bottoms->find(model);
        if (it == bottoms->end())
            return 0.0f;
        // (A ground vehicle's body raised: ai_data.h raisedBody.)
        // (A non-ground one, an unarmed transport, only once it has had a
        // path: till then its bottom on the ground, 0.9 x its depth.)
        if (!u.flies && raisedBody(u.type)) {
            if (!u.lifted && t && !(t->mask & 0x4541100))
                return 0.9f * std::max(0.0f, -it->second);
            if (const auto r = radii->find(model); r != radii->end())
                return 0.9f * (std::max(0.0f, -it->second) + r->second);
        }
        return -it->second * (t && t->scale > 0 ? t->scale : 1.0f);
    });
    _world->setMuzzle([guns](const Unit &u, int gun, float yaw, float pitch, float &x, float &y, float &z) {
        const CombatType *t = combatType(u.type);
        std::string model = !u.kind.model.empty() ? u.kind.model : t && t->model ? t->model : "";
        for (char &ch : model)
            ch = ch == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(ch)));
        const auto it = guns->find(model);
        GeoModel::Vec3 p{};
        if (it == guns->end() || !muzzlePoint(it->second.geo, it->second.mdl, gun, yaw, pitch, p))
            return false;
        x = p.x, y = p.y, z = p.z;
        return true;
    });
    _world->setPivots([guns](const Unit &u, int gun, std::array<float, 6> &out) {
        const CombatType *t = combatType(u.type);
        std::string model = !u.kind.model.empty() ? u.kind.model : t && t->model ? t->model : "";
        for (char &ch : model)
            ch = ch == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(ch)));
        const auto it = guns->find(model);
        GeoModel::Vec3 a{};
        GeoModel::Vec3 e{};
        if (it == guns->end() || !gunPivots(it->second.geo, it->second.mdl, gun, a, e))
            return false;
        out = {a.x, a.y, a.z, e.x, e.y, e.z};
        return true;
    });
    _world->setRadius([radii](const Unit &u) {
        const CombatType *t = combatType(u.type);
        std::string model = !u.kind.model.empty() ? u.kind.model : t ? t->model : "";
        for (char &c : model) // (as the archives name it)
            c = c == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(c)));
        const auto it = model.empty() ? radii->end() : radii->find(model);
        if (it == radii->end())
            return 0.0f;
        // (Its bounds radius times its type's scale, building or unit:
        // STNW.exe's model component scales both by it, 0x5d62a0.)
        return it->second * objectScale(u.type, u.x, u.y);
    });
    // A type's radius, for the room boxes' heights (its model's bounds
    // radius times its scale, 0x5d6080).
    _typeRadius = [radii](int type) {
        const CombatType *t = combatType(type);
        std::string model = t && t->model ? t->model : "";
        for (char &c : model)
            c = c == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(c)));
        const auto it = model.empty() ? radii->end() : radii->find(model);
        return it == radii->end() ? 0.0f : it->second * (t->scale > 0 ? t->scale : 1.0f);
    };
    // The bees' and roll-outs' room checks at docks, the colony's and the
    // other colonies' (0x601220: 1024 each way across, half the mover's
    // radius each way up).
    auto room = [this](const std::array<float, 3> &at, int type, const void *self) {
        return roomTaken(at, 1024, 0.5f * _typeRadius(type), 0, self);
    };
    _economy->setRoom(room);
    _ai->setRoom(room);
}

bool MissionSim::roomTaken(const std::array<float, 3> &at, float across, float high, int selfUnit,
                           const void *selfBee) const {
    // What the room task's query counts (0x5d1720 -> 0x5cf390, each
    // object's vt+0x1c 0x5c8ae0: its origin within the box widened by its
    // radius, on x, y and z; then 0x5d19d0): objects of the vehicles'
    // classes (0x4540f40: armed vehicles, the bees, armed APCs, science
    // vehicles, scouts ...) alive and not the mover. Buildings (the dock's
    // own among them), transports (0x80) and crew parties (0x1000) never.
    auto inBox = [&](float x, float y, float z, float r) {
        return std::abs(x - at[0]) <= across + r && std::abs(y - at[1]) <= across + r &&
               std::abs(z - at[2]) <= high + r;
    };
    for (const Unit &u : _world->units()) {
        if (u.building || u.hp <= 0 || u.id == selfUnit)
            continue;
        const CombatType *t = combatType(u.type);
        if (!t || !(t->mask & 0x4540f40))
            continue;
        if (inBox(u.x, u.y, _world->groundAt(u.x, u.y) + _world->liftOf(u), _world->radiusOf(u)))
            return true;
    }
    // The bees out in the world (not in a hub, waiting in its dock or
    // docked in their building).
    auto bees = [&](const Economy &e) {
        for (const Economy::Bee &b : e.bees()) {
            if (&b == selfBee || b.home || b.hidden || (b.worker && b.flight == 0 && b.pods.empty() && !b.working))
                continue;
            float z = b.z;
            if (b.worker) {
                const float f = b.flight > 0 ? float(b.flown) / float(b.flight) : 0;
                z = _world->groundAt(b.x, b.y) + (b.flight > 0 ? 500.0f * std::min(1.0f, 4 * std::min(f, 1 - f)) : 0);
            }
            if (inBox(b.x, b.y, z, _typeRadius ? _typeRadius(e.beeType(b)) : 0))
                return true;
        }
        return false;
    };
    if (_economy && bees(*_economy))
        return true;
    for (const auto &[slot, e] : _ai->economies())
        if (bees(*e))
            return true;
    return false;
}

// The colony's transports at work (docs/engines/newworlds/systems/bees.md#transports): each ride waiting
// takes one from the hub, which drives to where its people are, stops to
// take them on, drives them to where they're going, stops to set them
// down and drives home into the hub. One lost on the way loses its
// passengers; a hub lost loses those inside it, and those out stand idle
// once they're done.
void MissionSim::runTransports(double dt) {
    // A stop (STNW.exe's 0x5e7e70, docs/engines/newworlds/systems/economy.md#colony-size): at a
    // vertical dock, flown in to its LOCK (and out to its RELEASE after),
    // its people moved across inside at once; at a level dock, or without
    // dock points, it docks nowhere: those it takes walk out to it from the
    // building's LOCK (crew-party speed, 380 a second), and those it sets
    // down get off at once and walk in (walk).
    constexpr float kWalkSpeed = 380;
    auto walkFrom = [&](const ColonyStructure &c, float x, float y) {
        const Economy::DockPoints &d = _economy->docksOf(c);
        const float lx = c.x + (d.known ? d.lock[0] : 0);
        const float ly = c.y + (d.known ? d.lock[1] : 0);
        return maths::hypot(x - lx, y - ly) / kWalkSpeed;
    };
    auto stop = [&](int id, const Shuttle &sh, bool taking, double &walk) {
        walk = 0;
        const ColonyStructure *c = _economy->structure(id);
        if (!c)
            return 4.0;
        // A vertical dock: its way in and out flown (runTransports' dock
        // legs), its people moved across at once (0x5eeae6, 0x5eed5f).
        if (_economy->docksOf(*c).vertical)
            return 0.0;
        // Taking: its people dock out in turn, a party a person, and walk
        // over (0x5e8c50, 0x5e8100: it leaves on the last's arrival; the
        // dock's own pace isn't traced, a tick each); setting down: at once,
        // each walking in (0x5eebe8).
        if (taking) {
            const Economy::Ride *r = nullptr;
            for (const Economy::Ride &w : _economy->rides())
                if (w.id == sh.ride)
                    r = &w;
            return double(walkFrom(*c, sh.tx, sh.ty)) + double(std::max(0, (r ? r->people : 1) - 1)) / 20.0;
        }
        walk = walkFrom(*c, sh.tx, sh.ty);
        return 0.0;
    };
    // Crews in and out of a level dock (a crew party's dock legs, 19 a
    // tick over the points' level distance, a tick at least, not slowed:
    // 0x5f8110 / 0x5f8280): out (taken), each in turn after its slot's
    // wait, its LOCK to RELEASE leg; in (set down, after its walk), to
    // CAPTURE first if more than 1000 off it (its ARRIVAL to CAPTURE's
    // time), then CAPTURE to LOCK. The door steps over those legs.
    auto crewDoors = [&](int id, bool out, int people, int after) {
        const ColonyStructure *c = _economy->structure(id);
        if (!c)
            return;
        const Economy::DockPoints &d = _economy->docksOf(*c);
        if (!d.known || d.vertical)
            return;
        auto ticks = [](const std::array<float, 3> &a, const std::array<float, 3> &b) {
            return std::max(1, int(maths::hypot(b[0] - a[0], b[1] - a[1]) / 19));
        };
        for (int k = 0; k < std::max(1, people); ++k)
            if (out)
                _doorPulses.push_back({id, k + 1, ticks(d.lock, d.release)});
            else
                _doorPulses.push_back({id, after + ticks(d.arrival, d.capture), ticks(d.capture, d.lock)});
    };
    {
        std::map<int, int> doors; // structure: 1 opening, -1 shutting
        for (auto it = _doorPulses.begin(); it != _doorPulses.end();) {
            if (it->delay > 0) {
                --it->delay;
                ++it;
                continue;
            }
            int &want = doors[it->structure];
            want = std::max(want == 0 ? -1 : want, it->leg > 8 ? 1 : -1);
            if (--it->leg <= 0)
                it = _doorPulses.erase(it);
            else
                ++it;
        }
        for (const auto &[id, want] : doors)
            _economy->stepDoor(id, want > 0);
    }
    const ColonyStructure *hub = _economy->hub();
    if (!hub)
        _garage = 0;
    // Where it pulls up (STNW.exe's personnel transport, 0x5e7e70): at a
    // vertical dock (the mines', the Federation sickbay's; 0x5bcf60) its
    // ARRIVAL, to dock; at a level one its DEPARTURE (0x601ff0). Without
    // dock points, twice the building's radius out on the side it comes
    // from (docs/engines/newworlds/systems/bees.md#transports; 1.2 tiles south without its model).
    auto door = [&](float x, float y, float fromX, float fromY) {
        for (const ColonyStructure &c : _economy->structures())
            if (std::abs(c.x - x) < 1 && std::abs(c.y - y) < 1)
                if (const Economy::DockPoints &d = _economy->docksOf(c); d.known) {
                    const auto &p = d.vertical ? d.arrival : d.departure;
                    return _world->openSpot(x + p[0], y + p[1]);
                }
        float r = 0.6f * kTile;
        for (const Unit &u : _world->units())
            if (u.building && std::abs(u.x - x) < 1 && std::abs(u.y - y) < 1)
                r = _world->radiusOf(u);
        const float dx = fromX - x;
        const float dy = fromY - y;
        const float d = maths::hypot(dx, dy);
        return d < 1 ? _world->openSpot(x, y - 2 * r) : _world->openSpot(x + dx / d * 2 * r, y + dy / d * 2 * r);
    };
    auto structureAt = [&](int id, float &x, float &y) {
        for (const ColonyStructure &c : _economy->structures())
            if (c.id == id) {
                x = c.x, y = c.y;
                return true;
            }
        return false;
    };
    auto rideOf = [&](int id) -> const Economy::Ride * {
        for (const Economy::Ride &r : _economy->rides())
            if (r.id == id)
                return &r;
        return nullptr;
    };
    // A leg's flight (STNW.exe's transport plan, 0x5e7ff0 -> 0x5e8970):
    // farther from the stop than twice its radius, it shuts its door, waits
    // for room to rise (0x601220), takes off straight up over 50 ticks to
    // its lane's height (world z 9000 + 500 a lane, eight lanes, 0x5f4090;
    // not over the ground) turning to the stop, cruises to twice the
    // stop's radius short of its middle at that height, then (the
    // stop's landing, 0x601ff0) flies to the dock's ARRIVAL above its spot
    // and comes down onto it; each a curve matching place and speed at its
    // ends (0x5f9790), a leg's ticks its length over the speed, ten at
    // least. The speed its type's: 500 a tick the Federation's, 100 the
    // others' (0x66b6d0, 0x66b8d0, 0x66bb8c). Nearer, it goes on the
    // ground (and a recording of K1 shows a Klingon one driving so).
    // A recording of a Federation pickup shows it so: down from out of
    // view onto its stop, its door shut, opened once landed; shut again
    // and up and away.
    auto flightSpeed = [](const Unit &u) { return u.type == 55 ? 500.0f : 100.0f; };
    // A leg's ticks (0x5f7dd0): its length over the speed, ten at least.
    auto legTicks = [&](const Unit &u, const std::array<float, 3> &a, const std::array<float, 3> &b) {
        return std::max(10, int(maths::hypot(b[0] - a[0], b[1] - a[1], b[2] - a[2]) / flightSpeed(u)));
    };
    // A height lane (0x5f4090, the side's eight): kept if held, else the
    // one fewest hold (the lowest of those); given back at the end of its
    // cruise and of its way down into a vertical dock (0x603aa0).
    auto takeLane = [&](Shuttle &sh) {
        if (sh.lane < 0) {
            std::array<int, 8> used = _economy->beeLanes(); // (the side's bees' too)
            for (const Shuttle &o : _shuttles)
                if (&o != &sh && o.lane >= 0)
                    ++used[size_t(o.lane)];
            sh.lane = int(std::min_element(used.begin(), used.end()) - used.begin());
        }
        return 9000 + 500 * float(sh.lane);
    };
    auto goTo = [&](Shuttle &sh, float x, float y) {
        Unit *u = _world->unit(sh.unit);
        std::tie(sh.tx, sh.ty) = door(x, y, u ? u->x : x, u ? u->y : y - 1);
        sh.tries = 0;
        float r = 0.6f * kTile;
        for (const Unit &b : _world->units())
            if (b.building && std::abs(b.x - x) < 1 && std::abs(b.y - y) < 1)
                r = _world->radiusOf(b);
        sh.bx = x, sh.by = y, sh.br = r, sh.vert = false, sh.stop = 0;
        float over = 5000;
        sh.over = {sh.tx, sh.ty, 0};
        for (const ColonyStructure &c : _economy->structures())
            if (std::abs(c.x - x) < 1 && std::abs(c.y - y) < 1)
                if (const Economy::DockPoints &d = _economy->docksOf(c); d.known) {
                    sh.stop = c.id;
                    sh.over[0] = x + d.arrival[0], sh.over[1] = y + d.arrival[1];
                    if (d.arrival[2] >= 1000)
                        over = d.arrival[2];
                    if (d.vertical) {
                        // (Its points over the building's ground; CAPTURE
                        // and LOCK, and RELEASE, on the ground if LOCK is
                        // less than 250 up, 0x6029cd: the Klingon and
                        // Romulan mines'.)
                        const float g = _world->groundAt(x, y);
                        auto at = [&](const std::array<float, 3> &q, bool low) {
                            const float px = x + q[0];
                            const float py = y + q[1];
                            return std::array<float, 3>{px, py, low ? _world->groundAt(px, py) : g + q[2]};
                        };
                        const bool low = d.lock[2] < 250;
                        sh.vert = true;
                        sh.over = at(d.arrival, false);
                        sh.capture = at(d.capture, low), sh.lock = at(d.lock, low), sh.release = at(d.release, low);
                        sh.departure = at(d.departure, false);
                        sh.tx = sh.lock[0], sh.ty = sh.lock[1];
                    }
                }
        if (!sh.vert)
            sh.over[2] = _world->groundAt(sh.tx, sh.ty) + over;
        // (Far, it flies; near a vertical dock, it rises and goes in.)
        const bool far = u && (u->flies || maths::hypot(u->x - x, u->y - y) > 2 * r);
        if (far || sh.vert) {
            sh.then = far ? 2 : 13;
            _world->setPath(sh.unit, {});
            if (sh.docked) // out of the dock it's in first (0x5ef910)
                sh.hold = sh.then, sh.fdur = 0, sh.clearIn = 0, sh.flight = 14;
            else
                sh.flight = 1;
            return;
        }
        if (sh.docked) { // (out first, then off on the ground)
            sh.hold = -1, sh.fdur = 0, sh.clearIn = 0, sh.flight = 14;
            return;
        }
        _world->moveTo(sh.unit, sh.tx, sh.ty);
    };
    // A curve's place at s (0-1) of its ticks, place, speed and pull
    // matching at both ends (the pull none).
    auto curve = [](const Shuttle &sh, float s, int k) {
        const float s3 = s * s * s;
        const float s4 = s3 * s;
        const float s5 = s4 * s;
        const float T = float(sh.fdur);
        const float a = 1 - 10 * s3 + 15 * s4 - 6 * s5;
        const float b = s - 6 * s3 + 8 * s4 - 3 * s5;
        const float c = 10 * s3 - 15 * s4 + 6 * s5;
        const float d = -4 * s3 + 7 * s4 - 3 * s5;
        return a * sh.p0[size_t(k)] + b * T * sh.v0[size_t(k)] + c * sh.p1[size_t(k)] + d * T * sh.v1[size_t(k)];
    };
    // A leg from where it is (going on at the last leg's speed, if that
    // just ended) to `to`, at `speedAtEnd` there.
    auto segment = [&](Shuttle &sh, const Unit &u, std::array<float, 3> to, std::array<float, 3> speedAtEnd,
                       int ticks) {
        sh.p0 = {u.x, u.y, _world->groundAt(u.x, u.y) + u.alt};
        sh.v0 = sh.ft >= sh.fdur && sh.fdur > 0 ? sh.v1 : std::array<float, 3>{};
        sh.p1 = to, sh.v1 = speedAtEnd;
        sh.ft = 0;
        sh.fdur = ticks > 0 ? ticks : legTicks(u, sh.p0, to);
    };
    // A leg's average speed (0x5f7e10): its length over its ticks.
    auto pace = [](const std::array<float, 3> &a, const std::array<float, 3> &b, int ticks) {
        return std::array<float, 3>{(b[0] - a[0]) / float(ticks), (b[1] - a[1]) / float(ticks),
                                    (b[2] - a[2]) / float(ticks)};
    };
    // Room (0x601220, roomTaken): at a dock's points a box 1024 each way
    // across; to rise, 1.5 times its radius each way round where it'll come
    // to its stop (0x5e8b2e: twice the stop's radius short of its middle,
    // at the stop's height); half its radius each way up. Looked for at
    // once and then every 17th tick (its count set to 16), it waiting.
    auto roomAt = [&](Shuttle &sh, const Unit &u, const std::array<float, 3> &at, float across = 0) {
        if (--sh.clearIn > 0)
            return false;
        const float r = _world->radiusOf(u);
        if (roomTaken(at, across > 0 ? across : 1.5f * r, 0.5f * r, u.id, nullptr)) {
            sh.clearIn = 17;
            return false;
        }
        return true;
    };
    // A vertical dock's way in (the dock-in plan, 0x602360): to 2500
    // short of ARRIVAL first if more than 10000 off, to ARRIVAL, down to
    // CAPTURE (if more than 1000 off), then slowly (three times a leg's
    // ticks) to LOCK, each going on into the next; 4 ticks there.
    auto dockIn = [&](Shuttle &sh, Unit &u) {
        const std::array<float, 3> here{u.x, u.y, _world->groundAt(u.x, u.y) + u.alt};
        const int lockTicks = 3 * legTicks(u, sh.capture, sh.lock);
        const std::array<float, 3> intoLock = pace(sh.capture, sh.lock, lockTicks);
        const bool viaCapture =
            maths::hypot(sh.capture[0] - sh.over[0], sh.capture[1] - sh.over[1], sh.capture[2] - sh.over[2]) > 1000;
        const int captureTicks = legTicks(u, sh.over, sh.capture);
        const std::array<float, 3> atOver = viaCapture ? pace(sh.over, sh.capture, captureTicks) : intoLock;
        sh.fdur = 0;
        switch (sh.flight) {
        case 8: {
            const float dx = sh.over[0] - here[0];
            const float dy = sh.over[1] - here[1];
            const float d = maths::hypot(dx, dy);
            if (d > 10000) {
                const std::array<float, 3> near{sh.over[0] - dx / d * 2500, sh.over[1] - dy / d * 2500, sh.over[2]};
                segment(sh, u, near, {}, 0);
                sh.flight = 9;
                return;
            }
            [[fallthrough]];
        }
        case 9:
            segment(sh, u, sh.over, atOver, 0);
            sh.flight = 10;
            return;
        case 10:
            if (viaCapture) {
                // (Room by CAPTURE first, 1024 across, 0x62768c: else it
                // stops over ARRIVAL and looks every 16 ticks.)
                sh.clearIn = 0;
                if (!roomAt(sh, u, sh.capture, 1024)) {
                    sh.flight = 17;
                    return;
                }
                sh.fdur = 1, sh.ft = 1; // (going on at its speed)
                segment(sh, u, sh.capture, intoLock, captureTicks);
                sh.flight = 11;
                return;
            }
            [[fallthrough]];
        default:
            sh.fdur = 1, sh.ft = 1;
            segment(sh, u, sh.lock, {}, lockTicks);
            sh.flight = 12;
            return;
        }
    };
    // The dock's door over a slow leg in or out (0x601b80): a frame open
    // a tick, then shut a frame a tick from 8 ticks before its end.
    auto stepDoor = [&](const Shuttle &sh) {
        if (sh.stop)
            _economy->stepDoor(sh.stop, sh.fdur - sh.ft >= 8);
    };
    // One tick of a flight: true while it's still aloft (or about to be).
    auto fly = [&](Shuttle &sh, Unit &u) {
        auto stepCurve = [&]() {
            ++sh.ft;
            const float s = std::min(1.0f, float(sh.ft) / float(sh.fdur));
            u.x = curve(sh, s, 0), u.y = curve(sh, s, 1);
            u.alt = std::max(0.0f, curve(sh, s, 2) - _world->groundAt(u.x, u.y));
            return sh.ft >= sh.fdur;
        };
        auto aloft = [&]() {
            _world->letGoAll(u);
            u.flies = true;
        };
        switch (sh.flight) {
        case 1: // its door shut
            u.doorOpen = false;
            if (u.door == 0)
                sh.flight = sh.then, sh.clearIn = 0;
            return true;
        case 2: { // room to rise, then up
            const float dx = sh.bx - u.x;
            const float dy = sh.by - u.y;
            const float d = std::max(1.0f, maths::hypot(dx, dy));
            const float qx = sh.bx - dx / d * 2 * sh.br;
            const float qy = sh.by - dy / d * 2 * sh.br;
            if (!u.flies && !roomAt(sh, u, {qx, qy, _world->groundAt(sh.bx, sh.by)}))
                return true;
            const float height = takeLane(sh);
            aloft();
            const std::array<float, 3> top{u.x, u.y, height};
            const std::array<float, 3> end{qx, qy, height};
            sh.fdur = 0;
            segment(sh, u, top, pace(top, end, legTicks(u, top, end)), 50);
            sh.h0 = u.heading, sh.h1 = maths::atan2(dy, dx);
            sh.flight = 3;
            return true;
        }
        case 3: { // taking off, turning to the stop
            // (The climb task, 0x5f6b50 -> its tick 0x5f6f70: the timed turn
            // stepped (0x5fa400) before the timed move, its share 3 u^2 -
            // 2 u^3 at u = the ticks it had run before this one over its
            // ticks, 0 the first tick; at its last, (n - 1) / n, and left
            // there (the turn dropped, 0x5fa49c), the cruise's facing
            // easing the rest. No facing of its way meanwhile.)
            const float s = float(sh.ft) / float(sh.fdur);
            const float e = s * s * (3 - 2 * s);
            u.heading = sh.h0 + std::remainder(sh.h1 - sh.h0, 2 * 3.14159265f) * e;
            const bool done = stepCurve();
            if (done) {
                const float dx = sh.bx - u.x;
                const float dy = sh.by - u.y;
                const float d = std::max(1.0f, maths::hypot(dx, dy));
                const float qx = sh.bx - dx / d * 2 * sh.br;
                const float qy = sh.by - dy / d * 2 * sh.br;
                const std::array<float, 3> end{qx, qy, 9000 + 500 * float(sh.lane)};
                segment(sh, u, end, {}, legTicks(u, sh.p1, end));
                sh.flight = 4;
            }
            return true;
        }
        case 4: { // cruising; its lane given back at the end
            // (The leg's task, 0x5f65e0 -> its tick 0x5f6ef0: the timed
            // move, then the facing (0x5f9de0, its non-ground case) eased
            // towards its way, as a flier's.)
            const float fromX = u.x;
            const float fromY = u.y;
            const bool over = stepCurve();
            World::faceWay(u, u.x - fromX, u.y - fromY);
            if (over) {
                sh.lane = -1;
                if (sh.vert) {
                    sh.flight = 15, sh.hold = 0;
                    return true;
                }
                const float gz = _world->groundAt(sh.tx, sh.ty);
                const float z = _world->groundAt(u.x, u.y) + u.alt;
                sh.fdur = 0;
                if (maths::hypot(sh.tx - u.x, sh.ty - u.y) < 3000 && std::abs(z - gz) <= 500) {
                    segment(sh, u, {sh.tx, sh.ty, gz}, {}, 0);
                    sh.flight = 7;
                } else {
                    segment(sh, u, sh.over, {}, 0);
                    sh.flight = 5;
                }
            }
            return true;
        }
        case 5: // over its spot
            if (stepCurve())
                sh.flight = 6, sh.clearIn = 0;
            return true;
        case 6: // room to come down
            if (!roomAt(sh, u, {sh.tx, sh.ty, _world->groundAt(sh.tx, sh.ty)}))
                return true;
            sh.fdur = 0;
            segment(sh, u, {sh.tx, sh.ty, _world->groundAt(sh.tx, sh.ty)}, {}, 0);
            sh.flight = 7;
            return true;
        case 7: // coming down
            if (stepCurve()) {
                u.alt = 0, u.flies = false;
                sh.flight = 0;
                _world->setPath(sh.unit, {});
                return false;
            }
            return true;
        case 15: { // at a vertical dock: in, once no other is in or on its way (80 ticks between looks)
            if (sh.hold > 0 && --sh.hold > 0)
                return true;
            for (const Shuttle &o : _shuttles)
                if (&o != &sh && (o.docked || (o.flight >= 8 && o.flight <= 12) || o.flight == 14) &&
                    std::abs(o.bx - sh.bx) < 1 && std::abs(o.by - sh.by) < 1) {
                    sh.hold = 80;
                    return true;
                }
            const float z = _world->groundAt(u.x, u.y) + u.alt;
            if (maths::hypot(sh.over[0] - u.x, sh.over[1] - u.y) >= 3000) {
                // (Far from ARRIVAL: in a lane again for the way in,
                // climbing to it straight up first if it's above.)
                const float height = takeLane(sh);
                if (height > z) {
                    sh.fdur = 0;
                    segment(sh, u, {u.x, u.y, height}, {}, 0);
                    sh.flight = 16;
                    return true;
                }
                sh.flight = 8;
            } else
                sh.flight = 10;
            dockIn(sh, u);
            return true;
        }
        case 16: // climbing to its lane for the way in
            if (stepCurve()) {
                sh.flight = 8;
                dockIn(sh, u);
            }
            return true;
        case 13: // near a vertical dock, on the ground: up from where it is
            aloft();
            sh.flight = 15, sh.hold = 0;
            return true;
        case 9:
        case 10:
        case 11: {
            // (Leg 9, to 2500 short of ARRIVAL, is the leg task 0x5f65e0
            // (0x6026ed), its nose eased towards its way; the rest the climb
            // task 0x5f6b50 (0x602749, 0x602c16), which turns it to the
            // dock's poses (0x5bd400 ..), not followed: it keeps its facing.)
            const float fromX = u.x;
            const float fromY = u.y;
            const bool over = stepCurve();
            if (sh.flight == 9)
                World::faceWay(u, u.x - fromX, u.y - fromY);
            if (over)
                dockIn(sh, u);
            return true;
        }
        case 12: // into LOCK, then its 4 ticks there; its lane given back
            if (sh.ft < sh.fdur) {
                stepCurve();
                stepDoor(sh);
                if (sh.ft >= sh.fdur)
                    sh.hold = 4;
                return true;
            }
            if (--sh.hold > 0)
                return true;
            sh.lane = -1;
            sh.docked = true;
            sh.flight = 0;
            return false;
        case 17: // over ARRIVAL, waiting for room by CAPTURE
            if (!roomAt(sh, u, sh.capture, 1024))
                return true;
            sh.fdur = 0; // (from rest)
            segment(sh, u, sh.capture, pace(sh.capture, sh.lock, 3 * legTicks(u, sh.capture, sh.lock)),
                    legTicks(u, sh.over, sh.capture));
            sh.flight = 11;
            return true;
        case 14: // out of the dock to its RELEASE, slowly (0x602d20), room there first
            if (sh.fdur == 0) {
                if (!roomAt(sh, u, sh.release, 1024))
                    return true;
                segment(sh, u, sh.release, {}, 3 * legTicks(u, sh.lock, sh.release));
                return true;
            }
            if (sh.ft < sh.fdur) {
                stepCurve();
                stepDoor(sh);
                if (sh.ft >= sh.fdur)
                    sh.clearIn = 0;
                return true;
            }
            // (Room by DEPARTURE too, though it doesn't go there.)
            if (!roomAt(sh, u, sh.departure, 1024))
                return true;
            sh.docked = false;
            // (It ends there, hovering; on the Klingon and Romulan mines,
            // on the ground.)
            if (u.alt <= 0)
                u.flies = false;
            sh.flight = std::max(0, sh.hold);
            if (sh.hold < 0)
                _world->moveTo(sh.unit, sh.tx, sh.ty);
            return sh.flight != 0;
        default:
            return false;
        }
    };
    // Rides ready for one: an idle transport on the map, the nearest (one
    // parked at the hub's stop or standing where it stopped), else one of
    // those in the hub while it has any.
    for (const Economy::Ride &r : _economy->rides()) {
        if (r.wait > 0 ||
            std::any_of(_shuttles.begin(), _shuttles.end(), [&](const Shuttle &s) { return s.ride == r.id; }))
            continue;
        {
            float fx = 0;
            float fy = 0;
            Shuttle *best = nullptr;
            float bestD = 0;
            if (structureAt(r.from, fx, fy))
                for (Shuttle &o : _shuttles)
                    if (o.leg == 5 || o.leg == 6) // (not one left stranded, 7)
                        if (const Unit *u = _world->unit(o.unit); u && u->hp > 0)
                            if (const float d = maths::hypot(u->x - fx, u->y - fy); !best || d < bestD)
                                best = &o, bestD = d;
            if (best) {
                best->leg = 0, best->ride = r.id;
                goTo(*best, fx, fy);
                continue;
            }
        }
        if (!hub || _garage <= 0)
            continue;
        const int type = _side == 'K' ? 88 : _side == 'R' ? 89 : 55;
        const CombatType *ct = combatType(type);
        const ObjectType *t = objectType(type);
        float fx = 0;
        float fy = 0;
        if (!ct || !t || !structureAt(r.from, fx, fy))
            continue;
        const auto [px, py] = door(hub->x, hub->y, fx, fy);
        Shuttle sh{spawnObject(*_world, _player, _side, *ct, px, py, {}, t->model, true), r.id};
        _world->unit(sh.unit)->kind = UnitKind{t->name, t->model, kPaceSpeed * t->pace};
        --_garage;
        goTo(sh, fx, fy);
        _shuttles.push_back(sh);
    }
    for (auto it = _shuttles.begin(); it != _shuttles.end();) {
        Shuttle &sh = *it;
        Unit *u = _world->unit(sh.unit);
        const Economy::Ride *r = rideOf(sh.ride);
        if (!u || u->hp <= 0) {
            if (r && r->loaded)
                _economy->rideLost(sh.ride);
            it = _shuttles.erase(it);
            continue;
        }
        // Free (its ride done or called off): given back to the vehicle
        // pool (0x5f1540): a ride waiting for one; else a hub with room for
        // ten and no transport of its own takes it, parked outside at its
        // stop (0x5e9f50, 0x5e9ed0); else it stands where it is (0x5cab90).
        auto release = [&](Shuttle &one) {
            float fx = 0;
            float fy = 0;
            one.ride = 0;
            for (const Economy::Ride &w : _economy->rides())
                if (w.wait <= 0 && !w.loaded && structureAt(w.from, fx, fy) &&
                    std::none_of(_shuttles.begin(), _shuttles.end(),
                                 [&](const Shuttle &o) { return o.ride == w.id; })) {
                    one.leg = 0, one.ride = w.id;
                    goTo(one, fx, fy);
                    return;
                }
            const ColonyStructure *home = _economy->hubWithRoom();
            if (home && std::none_of(_shuttles.begin(), _shuttles.end(),
                                     [&](const Shuttle &o) { return &o != &one && (o.leg == 4 || o.leg == 6); })) {
                one.leg = 4;
                goTo(one, home->x, home->y);
                return;
            }
            one.leg = 5;
            _world->setPath(one.unit, {});
            // (In a vertical dock, out to its RELEASE to wait there; aloft
            // on a leg, it stops and hovers where it is: nothing in the
            // game moves an idle one, 0x5e7cd0, 0x5f6f70.)
            if (one.docked)
                one.hold = 0, one.fdur = 0, one.clearIn = 0, one.flight = 14;
            else
                one.flight = 0;
        };
        if (!r && sh.leg < 4) { // its ride called off
            // (Its stop destroyed: its plan dropped with nothing after,
            // 0x5e7800 -> 0x5caf60(0): it stops where it is, on the ground
            // or hovering aloft, its people aboard, and no one's transport
            // again.)
            const bool stopGone = std::none_of(
                _economy->structures().begin(), _economy->structures().end(),
                [&](const ColonyStructure &c) { return std::abs(c.x - sh.bx) < 1 && std::abs(c.y - sh.by) < 1; });
            if (stopGone && sh.docked) {
                // (Docked inside it, off the map: deleted with it, its people
                // aboard too, 0x5e7800 -> 0x5c9190.)
                _world->remove(sh.unit);
                it = _shuttles.erase(it);
                continue;
            }
            if (stopGone) {
                sh.flight = 0, sh.docked = false, sh.lane = -1, sh.ride = 0;
                sh.leg = 7;
                _world->setPath(sh.unit, {});
            } else
                release(sh);
            ++it;
            continue;
        }
        // Its door (the transport's stop, 0x5e7e70: the plan opens it once
        // pulled up, 0x5e7f82, before the people cross; the drive on to the
        // next stop starts by shutting it, 0x5e8b18): a frame a tick. Nothing
        // shuts it when it parks (the recording of K1: an APC from its last
        // stop drives to the next with its door open).
        // (Not in a vertical dock: the building's door works there, not its own.)
        if ((sh.leg == 1 || sh.leg == 3) && !sh.docked)
            u->doorOpen = true;
        else if (sh.leg == 2)
            u->doorOpen = false;
        u->door = std::clamp(u->door + (u->doorOpen ? 1 : -1), 0, 7);
        if (sh.flight && fly(sh, *u)) {
            ++it;
            continue;
        }
        if (sh.leg >= 5) { // idle: parked at the hub's stop (6), where it stopped (5), or stranded (7)
            ++it;
            continue;
        }
        // (There within 100 of its stop, else sent to it again: 0x5eeb87, 0x61c494.)
        const bool there = !u->moving() && maths::hypot(u->x - sh.tx, u->y - sh.ty) < 100;
        if (!u->moving() && !there && sh.leg % 2 == 0 && ++sh.tries < 3)
            _world->moveTo(sh.unit, sh.tx, sh.ty); // sent off its way: back to it
        const bool arrived = !u->moving() && (there || sh.tries >= 3);
        float x = 0;
        float y = 0;
        if (sh.leg == 0 && arrived) {
            double walk = 0;
            sh.leg = 1, sh.wait = r ? stop(r->from, sh, true, walk) : 0;
            if (r)
                crewDoors(r->from, true, r->people, 0);
        } else if ((sh.leg == 1 || sh.leg == 3) && (sh.wait -= dt) <= 0) {
            if (sh.leg == 1 && r) {
                _economy->rideLoaded(sh.ride);
                sh.leg = 2;
                if (structureAt(r->to, x, y) || (hub && (x = hub->x, y = hub->y, true)))
                    goTo(sh, x, y);
            } else if (sh.leg == 3) {
                _economy->rideDelivered(sh.ride, sh.walk);
                release(sh);
            }
        } else if (sh.leg == 2 && arrived) {
            sh.leg = 3, sh.wait = r ? stop(r->to, sh, false, sh.walk) : 0;
            if (r)
                crewDoors(r->to, false, r->people, int(sh.walk * 20));
        } else if (sh.leg == 4 && arrived) {
            sh.leg = 6; // parked outside the hub, on the map
            _world->setPath(sh.unit, {});
        }
        ++it;
    }
    // (The lanes its transports hold, for its bees' choosing.)
    std::array<int, 8> held{};
    for (const Shuttle &sh : _shuttles)
        if (sh.lane >= 0)
            ++held[size_t(sh.lane)];
    _economy->setTransportLanes(held);
}

// The scripts' sightings, once each: a site seen or scanned (the fog's
// marks on its block: the game's cell monitors), and a side's units (by
// race), or one of the player's units (by kind), near a site (how near is
// near is Reluva's).
void MissionSim::sightings(std::vector<ScriptEvent> &happened) {
    if (!_script)
        return;
    constexpr float kNear = 1.5f * kBlock;
    for (const auto &[site, at] : _script->sites) {
        const auto [sx, sy] = worldAt(at.first, at.second);
        const int bx = at.second / 8;
        const int by = at.first / 8;
        if (_fog->has(bx, by, Fog::kSeen, _player) && _seenSites.insert(site).second)
            happened.push_back({"seen", {site}, at.first, at.second});
        if (_fog->has(bx, by, Fog::kScanned, _player) && _scannedSites.insert(site).second)
            happened.push_back({"cell-scanned", {site}, at.first, at.second});
        for (const Unit &u : _world->units()) {
            if (u.building || maths::hypot(u.x - sx, u.y - sy) >= kNear)
                continue;
            const std::string who = u.slot == _player ? u.name : raceName(u.side);
            if (!who.empty() && _approached.insert({who, site}).second)
                happened.push_back({"approach", {who, site}, at.first, at.second});
        }
    }
}

// What the script said: the rules' part done here (the AI's orders and
// stances, research opened, effects, the outcome); everything kept for
// the screen.
void MissionSim::deliver(const ScriptEvent &fired, const std::vector<MissionRun::Output> &out) {
    for (const MissionRun::Output &o : out) {
        switch (o.kind) {
        case MissionRun::Output::kWon:
            note("mission won");
            break;
        case MissionRun::Output::kLost:
            _lost = true;
            note("mission lost");
            break;
        case MissionRun::Output::kFailing:
            note("mission failing");
            break;
        case MissionRun::Output::kAi:
            if (!_ai->order(o.sender, o.text))
                note("script's ai order not found: " + o.sender + " " + o.text);
            else
                note("ai " + o.sender + " " + o.text);
            break;
        case MissionRun::Output::kStance:
            _ai->stance(o.sender, o.text);
            break;
        case MissionRun::Output::kResearch:
            _research->unlock(o.text);
            break;
        case MissionRun::Output::kEffect:
        case MissionRun::Output::kStock:
            _effects->apply(o.sender, o.text);
            break;
        default:
            break;
        }
    }
    if (!out.empty())
        _said.push_back({fired, out});
}

// Each second: a unit still more than half a block from where it's going
// that hasn't got a block nearer along its path in half a minute is stuck
// (one milling round its group's spot isn't).
void MissionSim::watchUnits() {
    // Firing at one target for two minutes without denting it.
    std::map<int, Shooting> shooting;
    for (const Unit &u : _world->units()) {
        const Unit *t = u.firing && u.target ? _world->unit(u.target) : nullptr;
        if (!t)
            continue;
        auto it = _shooting.find(u.id);
        if (it == _shooting.end() || it->second.target != t->id || t->hp < it->second.hp - 0.5f) {
            shooting[u.id] = {t->id, t->hp, _clock};
            _harmless.erase(u.id); // (telling now, or on another)
            continue;
        }
        shooting[u.id] = it->second;
        if (_clock - it->second.since >= kHarmless && _harmless.insert(u.id).second) {
            const std::string why = harmlessBy(u, *t);
            note("firing without effect: slot " + std::to_string(u.slot) + " " + u.name + " at " +
                 mapPosition(u.x, u.y) + " on slot " + std::to_string(t->slot) + "'s " + t->name +
                 (why.empty() ? "" : " (" + why + ")"));
        }
    }
    _shooting = std::move(shooting);
    std::map<int, Track> next;
    for (const Unit &u : _world->units()) {
        if (u.building || !u.moving() || u.firing)
            continue;
        const auto [ex, ey] = u.path.back();
        if (maths::hypot(ex - u.x, ey - u.y) < kBlock / 2)
            continue;
        // How far it has still to go along its path (a detour round a
        // cliff can take it away from where it's going a good while).
        float left = 0;
        float px = u.x;
        float py = u.y;
        for (const auto &[wx, wy] : u.path)
            left += maths::hypot(wx - px, wy - py), px = wx, py = wy;
        auto it = _tracks.find(u.id);
        // Kept: the same destination, and no nearer than a block closer.
        if (it == _tracks.end() || maths::hypot(ex - it->second.x, ey - it->second.y) > kBlock / 2 ||
            left < it->second.left - kBlock) {
            next[u.id] = {ex, ey, left, _clock};
            _stuck.erase(u.id); // (going again: stuck no longer)
            continue;
        }
        next[u.id] = it->second;
        if (_clock - it->second.since >= kUnitStuck && _stuck.insert(u.id).second)
            note("stuck: slot " + std::to_string(u.slot) + " " + u.name + " at " + mapPosition(u.x, u.y) +
                 " on its way to " + mapPosition(ex, ey));
    }
    _tracks = std::move(next);
}

std::string MissionSim::harmlessBy(const Unit &u, const Unit &t) const {
    if (t.built < 1)
        return "as the game's: a building still going up takes no harm";
    if (u.cooldown == 0 && !u.muzzleClear && u.muzzleCount > 0)
        return "as the game's: aimed, but no gun's muzzle has a clear line to it (the ground between), so no shot goes, "
               "and it keeps it as its target";
    if (_world->hitDamage(u, t) > 0) {
        // Its shots strike something else in the way first, as the game's
        // do (the first object along their path), one taking no lasting
        // harm: a building still going up, or one repaired as fast.
        const auto it = _struck.find(u.id);
        // Its shots land, and the target mends as fast (its repair, the
        // game's rules: repairs.cpp).
        if (it != _struck.end() && it->second == t.id)
            return "as the game's: each hit repaired as fast as it lands";
        if (it != _struck.end() && it->second == 0)
            return "as the game's: its shells come down on the ground in the way (a hillside its arc doesn't clear)";
        const Unit *other = it != _struck.end() ? _world->unit(it->second) : nullptr;
        if (!other)
            return {};
        return "its shots strike slot " + std::to_string(other->slot) + "'s " + other->name +
               (other->built < 1 ? ", still being built," : "") +
               " in the way first (Reluva's nearest along the path; the game's, its spatial index's first)";
    }
    const float shot = _world->shotDamage(u);
    const CombatType *ct = combatType(t.type);
    const bool field =
        ct && ct->shielded && _fog && _fog->has(int(t.x / kBlock), int(t.y / kBlock), Fog::kShielded, t.slot);
    const float security = t.slot == _player ? _fieldWork->skill(t.id, 2) : 0;
    char why[160];
    char by[64] = "";
    if (security > 0)
        std::snprintf(by, sizeof by, ", / %g for its security officer", 4 * security + 1);
    std::snprintf(why, sizeof why, "as the game's: each hit %g%s%s, cut to 0", shot,
                  field ? ", halved in its shield field" : "", by);
    return why;
}

std::vector<std::string> MissionSim::problems() const {
    std::vector<std::string> out;
    for (int id : _stuck)
        if (const Unit *u = _world->unit(id); u && u->moving() && _tracks.count(id))
            out.push_back("stuck: unit, slot " + std::to_string(u->slot) + " " + u->name + " at " +
                          mapPosition(u->x, u->y));
    for (int id : _placedBadly)
        if (const Unit *u = _world->unit(id))
            out.push_back("stuck: unit placed on ground it can't move on, slot " + std::to_string(u->slot) + " " +
                          u->name + " at " + mapPosition(u->x, u->y));
    // (Hits the game's own rules make 0 it fires on just the same: its
    // target choice doesn't weigh damage. Waiting, not stuck.)
    for (int id : _harmless)
        if (const Unit *u = _world->unit(id); u && _shooting.count(id))
            if (const Unit *t = _world->unit(_shooting.at(id).target)) {
                const std::string why = harmlessBy(*u, *t);
                out.push_back((why.empty() ? "stuck: " : "waits: ") + std::string("firing without effect, slot ") +
                              std::to_string(u->slot) + " " + u->name + " at " + mapPosition(u->x, u->y) + " on slot " +
                              std::to_string(t->slot) + "'s " + t->name + (why.empty() ? "" : " (" + why + ")"));
            }
    for (const AiSides::OrderStatus &s : _ai->status()) {
        const NpcOrder &o = *s.order;
        if (!s.started)
            continue;
        if (o.task == 3 || o.task == 9) {
            if (!s.site && s.legSeconds >= kBuilding) {
                // A building on its spot: the game's order waits there for
                // good too (no search for another spot; docs/engines/newworlds/systems/ai.md#ai-build-orders).
                // So does one whose spot's ground won't take it: the game's
                // task (0x5e1260) tests the same spot every tick, for good.
                const Unit *b = s.blocker ? _world->unit(s.blocker) : nullptr;
                const bool forGood = b || s.refusal == "not ground it can stand on" || s.refusal == "at the map's edge";
                out.push_back(
                    std::string(forGood ? "waits: build never placed, as the game's" : "stuck: build never placed") +
                    " (its spot " + std::to_string(o.way[0][0]) + ":" + std::to_string(o.way[0][1]) + " " +
                    (b ? "has slot " + std::to_string(b->slot) + "'s " + b->name + " at " + mapPosition(b->x, b->y)
                     : !s.refusal.empty() ? s.refusal
                                          : std::string("refused by the economy")) +
                    "): " + orderName(o));
            }
            continue;
        }
        if (!s.gathered && s.legSeconds >= kGathering) {
            // A group waits as the game's would: for a yard its side doesn't
            // have, for its yards' queue, or for yards standing idle (no crew
            // once the hub is gone, too little power).
            const Economy *colony = _ai->colony(o.slot);
            int yards = 0;
            int working = 0;
            if (colony)
                for (const ColonyStructure &c : colony->structures())
                    if (c.type == "vehicle-yard" && c.progress >= 1) {
                        ++yards;
                        working += c.crew > 0 && colony->efficiency(c) > 0.35f;
                    }
            const std::string why = !yards     ? "no vehicle yard"
                                    : !working ? "its vehicle yards idle (no crew or power)"
                                               : std::to_string(colony->vehicleJobs().size()) + " vehicles queued";
            out.push_back("waits: group gathering for " + std::to_string(int(s.legSeconds)) + " s (has " +
                          std::to_string(s.units) + ", " + std::to_string(s.awaited) + " being made; " + why +
                          "): " + orderName(o));
        } else if (s.gathered && !s.hunting && !s.guarding && !s.holding && o.task != 4 && s.units > 0 &&
                   s.units >= o.count && s.legSeconds >= kOnLeg &&
                   std::none_of(s.ids.begin(), s.ids.end(), [&](int id) {
                       const Unit *u = _world->unit(id);
                       return u && (u->moving() || u->firing);
                   })) {
            const auto [wx, wy] = worldAt(o.way[s.leg][0], o.way[s.leg][1]);
            // (A group short of a member stays where it is, as the game's:
            // AiSides::steer. Only a whole one idle is a fault.)
            out.push_back("stuck: group idle on leg " + std::to_string(s.leg + 1) + " for " +
                          std::to_string(int(s.legSeconds)) + " s, bound for " + mapPosition(wx, wy) + ": " +
                          orderName(o));
        }
    }
    return out;
}

void MissionSim::syncState(save::Serializer &s) {
    // The mission it's of (the loader makes the same one first).
    std::string mission = _mission;
    char side = _side;
    s(mission)(side);
    if (s.loading() && (mission != _mission || side != _side))
        s.fail("another mission's state");
    _world->syncState(s);
    _economy->syncState(s);
    _ai->syncState(s);
    _fog->syncState(s);
    _repairs->syncState(s);
    _fieldWork->syncState(s);
    _research->syncState(s);
    _effects->syncState(s);
    bool scripted = _run != nullptr;
    s(scripted);
    if (s.loading() && scripted != (_run != nullptr))
        s.fail("a mission script of another shape");
    if (_run && scripted)
        _run->syncState(s);
    s(_colony)(_colonyObjects)(_structureIds)(_beesHoused)(_housed)(_garage)(_shuttles)(_doorPulses)(_razing);
    s(_hits)(_threshold)(_said)(_events)(_voices)(_lastAttackVoice)(_alerts)(_lastCounts)(_seenSites)(_scannedSites);
    s(_approached)(_tracks)(
        _shooting)(_stuck)(_placedBadly)(_harmless)(_log)(_clock)(_ticks)(_pending)(_lost)(_oreCycle);
    s(_struck); // (what each unit's shots last struck: the check's reasons read it)
}

} // namespace reluva::newworlds
