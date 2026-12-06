// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/game/build_list.h"

#include <algorithm>
#include <array>

namespace reluva::botf {

namespace {

// The main lines' output types in the list's order (food, industry,
// energy, intelligence, research), and each one's place in systInfo's
// mainBuildings (food, energy, industry, intelligence, research).
constexpr std::array<int, 5> kLineOutputs = {0, 13, 2, 10, 7};
constexpr std::array<int, 5> kLineSlots = {0, 2, 1, 3, 4};
constexpr int kTradeGoodsOutput = 4; // trade goods are the queue's own item, not a building
constexpr int kBuildsShips = 18;
constexpr int kDilithiumPlanet = 11;
constexpr int kZeroCostTurns = 5;

const SavedSystem *systemOf(const SavedGame &game, int system) {
    if (system < 0 || size_t(system) >= game.galaxy.systems.size())
        return nullptr;
    const SavedSystem &s = game.galaxy.systems[size_t(system)];
    if (s.controllingRace < 0 || size_t(s.controllingRace) >= game.technology.size())
        return nullptr;
    return &s;
}

bool mayBuild(const SavedTechnology &t, int building) {
    return building >= 0 && size_t(building) < t.buildable.size() && t.buildable[size_t(building)];
}

int countOf(const SavedSystem &s, int building) {
    int n = 0;
    for (const SavedBuildings &b : s.buildings)
        if (b.building == building)
            n += b.count;
    return n;
}

// The empire's group for a main line: that of a building it may build
// whose output is the line's.
int lineGroup(const SavedTechnology &t, const Buildings &buildings, int output) {
    for (size_t b = 0; b < t.buildable.size(); ++b)
        if (const BuildingKind *k = t.buildable[b] ? buildings.find(int(b)) : nullptr)
            if (k->group != kOtherGroup && k->outputType == output)
                return k->group;
    return -1;
}

// What a line without buildings starts at: the level 1 building its
// empire's line upgrades from (Xerxes' Type 1 replicators, with the
// Federation's Type 2 ones known).
const BuildingKind *firstOfLine(const SavedTechnology &t, const Buildings &buildings, int output) {
    for (size_t b = 0; b < t.buildable.size(); ++b) {
        const BuildingKind *k = t.buildable[b] ? buildings.find(int(b)) : nullptr;
        if (!k || k->group == kOtherGroup || k->outputType != output)
            continue;
        while (k->level > 1 && k->upgradeOf >= 0 && buildings.find(k->upgradeOf))
            k = buildings.find(k->upgradeOf);
        return k;
    }
    return nullptr;
}

// Whether the system meets a building's needs beyond the empire's
// technology: its residents, its status, its planets, and the limit.
bool fits(const SavedGame &game, int system, const BuildingKind &k) {
    const SavedSystem &s = game.galaxy.systems[size_t(system)];
    const int empire = s.controllingRace;
    if (k.raceBarred & (1 << empire))
        return false;
    if (s.residentRace < 0 || s.residentRace >= 64 || !((k.residents >> s.residentRace) & 1))
        return false;
    if (k.status != kAnySystem) {
        // Only the home system is worked out; the others are the minor
        // races' memberships.
        const bool home = size_t(empire) < game.races.size() && game.races[size_t(empire)].homeSystem == system;
        if (k.status != 0 || !home)
            return false;
    }
    if (k.planet == kDilithiumPlanet && s.dilithium <= 0)
        return false;
    if (k.planet != kNoPlanet && k.planet != kDilithiumPlanet &&
        std::none_of(s.planets.begin(), s.planets.end(), [&](const SavedPlanet &p) { return p.type == k.planet; }))
        return false;
    if (k.buildLimit == 1 && countOf(s, k.number) > 0)
        return false;
    if (k.buildLimit == 2)
        for (const SavedSystem &other : game.galaxy.systems)
            if (other.controllingRace == empire && countOf(other, k.number) > 0)
                return false;
    return true;
}

} // namespace

std::vector<BuildChoice> buildableStructures(const SavedGame &game, int system, const Buildings &buildings) {
    std::vector<BuildChoice> list;
    const SavedSystem *s = systemOf(game, system);
    if (!s)
        return list;
    const SavedTechnology &t = game.technology[size_t(s->controllingRace)];
    // Each line's building: the system's, or its empire's first.
    std::array<const BuildingKind *, 5> lines{};
    for (size_t l = 0; l < lines.size(); ++l) {
        lines[l] = buildings.find(s->mainBuildings[size_t(kLineSlots[l])]);
        if (!lines[l])
            lines[l] = firstOfLine(t, buildings, kLineOutputs[l]);
    }
    // An upgrade for each line whose next building the empire may build,
    // for all the system's: Xerxes' 2 Type 1 farms, 105 more each.
    for (const BuildingKind *from : lines) {
        const int count = from ? countOf(*s, from->number) : 0;
        if (count <= 0)
            continue;
        for (size_t b = 0; b < t.buildable.size(); ++b)
            if (const BuildingKind *to = t.buildable[b] ? buildings.find(int(b)) : nullptr;
                to && to->upgradeOf == from->number) {
                list.push_back({to, from, count, nullptr, count * (to->buildCost - from->buildCost)});
                break;
            }
    }
    for (const BuildingKind *k : lines)
        if (k)
            list.push_back({k, nullptr, 0, nullptr, k->buildCost});
    std::array<int, 5> groups{};
    for (size_t l = 0; l < groups.size(); ++l)
        groups[l] = lineGroup(t, buildings, kLineOutputs[l]);
    std::vector<BuildChoice> others;
    for (size_t b = 0; b < t.buildable.size(); ++b) {
        const BuildingKind *k = t.buildable[b] ? buildings.find(int(b)) : nullptr;
        if (!k || k->outputType == kTradeGoodsOutput ||
            std::find(groups.begin(), groups.end(), k->group) != groups.end())
            continue;
        if (!fits(game, system, *k))
            continue;
        // A building every empire may build gives way to the empire's own
        // that does the same: the Basic Shipyard to the Starfleet Shipyard.
        if (k->raceBarred == 0) {
            bool own = false;
            for (size_t o = 0; o < t.buildable.size() && !own; ++o)
                if (const BuildingKind *mine = t.buildable[o] ? buildings.find(int(o)) : nullptr)
                    own = mine->raceBarred != 0 && mine->outputType == k->outputType &&
                          mine->buildLimit == k->buildLimit && mine->group == k->group;
            if (own)
                continue;
        }
        others.push_back({k, nullptr, 0, nullptr, k->buildCost});
    }
    std::sort(others.begin(), others.end(),
              [](const BuildChoice &a, const BuildChoice &b) { return a.building->name < b.building->name; });
    list.insert(list.end(), others.begin(), others.end());
    return list;
}

std::vector<BuildChoice> buildableShips(const SavedGame &game, int system, const Buildings &buildings,
                                        const ShipClasses &ships) {
    std::vector<BuildChoice> list;
    const SavedSystem *s = systemOf(game, system);
    if (!s)
        return list;
    bool shipyard = false;
    for (const SavedBuildings &b : s->buildings)
        if (const BuildingKind *k = buildings.find(b.building))
            shipyard = shipyard || (k->outputType == kBuildsShips && b.count > 0);
    if (!shipyard)
        return list;
    const SavedTechnology &t = game.technology[size_t(s->controllingRace)];
    auto known = [&](const ShipClass &c) {
        for (size_t f = 0; f < c.levels.size(); ++f)
            if (c.levels[f] > t.levels[f])
                return false;
        return true;
    };
    for (const ShipClass &c : ships.all()) {
        // Outposts and starbases are built in space, not in a shipyard.
        if (c.race != s->controllingRace || !known(c) || c.role == ShipRole::kOutpost ||
            c.role == ShipRole::kStarbase || c.role == ShipRole::kMonster)
            continue;
        // A class gives way to the one replacing it, once that's known.
        const bool replaced = std::any_of(ships.all().begin(), ships.all().end(), [&](const ShipClass &other) {
            return other.upgradeOf == c.number && other.race == c.race && known(other);
        });
        if (!replaced)
            list.push_back({nullptr, nullptr, 0, &c, c.buildCost});
    }
    std::sort(list.begin(), list.end(),
              [](const BuildChoice &a, const BuildChoice &b) { return a.ship->name < b.ship->name; });
    return list;
}

int buildTurns(int cost, int industry) {
    if (cost <= 0)
        return kZeroCostTurns;
    const int perTurn = std::max(1, industry);
    return (cost + perTurn - 1) / perTurn;
}

} // namespace reluva::botf
