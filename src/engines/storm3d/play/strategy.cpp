// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/play/strategy.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <numeric>
#include <set>

namespace reluva::storm3d {

Strategy::Personality Strategy::personalityOf(const std::string &file, const ConfigFile::Loader &loader) {
    return personalityOf(file, loader, bare());
}

Strategy::Personality Strategy::personalityOf(const std::string &file, const ConfigFile::Loader &loader,
                                              const Personality &base) {
    Personality p = base;
    ConfigFile config;
    if (config.load(file, loader))
        return p;
    p.read = true;
    p.attackTroops = config.number("attack_troops_priority", p.attackTroops);
    p.attackEnemyBase = config.number("attack_enemy_base_priority", p.attackEnemyBase);
    p.defend = config.number("defend_priority", p.defend);
    p.exploration = config.number("exploration_priority", p.exploration);
    p.resource = config.number("resource_priority", p.resource);
    p.escort = config.number("escort_priority", p.escort);
    p.perimeter = config.number("perimeter_priority", p.perimeter);
    p.intrinsicValueBonus = config.number("intrinsic_value_bonus", p.intrinsicValueBonus);
    p.distanceFromHome = config.number("distance_from_home_priority_modifier", p.distanceFromHome);
    p.distanceFromEnemy = config.number("distance_from_enemy_priority_modifier", p.distanceFromEnemy);
    p.distanceFromGoal = config.number("distance_from_goal_match_modifier", p.distanceFromGoal);
    p.forceRatio = config.number("max_matching_force_ratio", p.forceRatio);
    p.minAttack = int(config.number("min_attack_force", p.minAttack));
    p.minDefense = int(config.number("min_defense_force", p.minDefense));
    p.minResource = int(config.number("min_resource_force", p.minResource));
    p.minExploration = int(config.number("min_exploration_force", p.minExploration));
    p.minEscort = int(config.number("min_escort_force", p.minEscort));
    static constexpr const char *kKinds[6] = {"ATTACK_BASE", "ATTACK", "DEFEND", "EXPLORE", "RESOURCE", "ESCORT"};
    for (size_t k = 0; k < 6; ++k) {
        p.maxEval[k] = int(config.number(std::string("MAX_EVAL_") + kKinds[k], p.maxEval[k]));
        p.maxExec[k] = int(config.number(std::string("MAX_EXEC_") + kKinds[k], p.maxExec[k]));
        if ((p.maxExec[k] > p.maxEval[k] && p.maxEval[k] > 0) ||
            (p.maxEval[k] < 0 && p.maxExec[k] < 0 && p.maxExec[k] < p.maxEval[k]))
            p.maxEval[k] = p.maxExec[k];
    }
    p.period = std::max(1, int(config.number("recompute_strategy_period", p.period)));
    return p;
}

std::vector<double> Strategy::relaxed(std::vector<double> threat, int across, int down) {
    constexpr double kCorner = 1.41;
    for (int cycle = 0; cycle < kRelaxCycles; ++cycle) {
        std::vector<double> next = threat;
        for (int z = 0; z < down; ++z)
            for (int x = 0; x < across; ++x) {
                const double here = threat[size_t(z * across + x)];
                if (here <= kRelaxFrom)
                    continue;
                for (int dz = -1; dz <= 1; ++dz)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int nx = x + dx;
                        const int nz = z + dz;
                        if ((dx == 0 && dz == 0) || nx < 0 || nz < 0 || nx >= across || nz >= down)
                            continue;
                        const double given = here * kRelaxBy / (dx != 0 && dz != 0 ? kCorner : 1);
                        double &there = next[size_t(nz * across + nx)];
                        there = std::max(there, given);
                    }
            }
        for (double &t : next)
            if (t < kRelaxFrom)
                t = 0;
        threat = std::move(next);
    }
    return threat;
}

std::vector<int> Strategy::stepsFrom(const std::vector<bool> &from, int across, int down) {
    const int far = std::max(across, down);
    std::vector<int> steps(from.size(), far);
    std::deque<size_t> next;
    for (size_t k = 0; k < from.size(); ++k)
        if (from[k]) {
            steps[k] = 0;
            next.push_back(k);
        }
    while (!next.empty()) {
        const size_t k = next.front();
        next.pop_front();
        const int x = int(k) % across;
        const int z = int(k) / across;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = x + dx;
                const int nz = z + dz;
                if (nx < 0 || nz < 0 || nx >= across || nz >= down)
                    continue;
                const size_t n = size_t(nz * across + nx);
                if (steps[n] > steps[k] + 1) {
                    steps[n] = steps[k] + 1;
                    next.push_back(n);
                }
            }
    }
    return steps;
}

std::vector<Strategy::Goal> Strategy::goalsOf(const std::vector<Cell> &cells, int across, int down,
                                              const Personality &p, const std::vector<Escorted> &escorted) {
    std::vector<bool> ours(cells.size());
    std::vector<bool> theirs(cells.size());
    std::vector<bool> seen(cells.size());
    std::vector<double> threat(cells.size());
    for (size_t k = 0; k < cells.size(); ++k) {
        ours[k] = cells[k].ourStations > 0;
        theirs[k] = cells[k].enemyStations > 0;
        seen[k] = cells[k].explored;
        threat[k] = cells[k].threat;
    }
    const std::vector<int> home = stepsFrom(ours, across, down);
    const std::vector<int> enemy = stepsFrom(theirs, across, down);
    const std::vector<int> explored = stepsFrom(seen, across, down);
    threat = relaxed(threat, across, down);
    std::vector<Goal> goals;
    for (int z = 0; z < down; ++z)
        for (int x = 0; x < across; ++x) {
            const size_t k = size_t(z * across + x);
            const Cell &c = cells[k];
            const double base =
                enemy[k] * p.distanceFromEnemy + home[k] * p.distanceFromHome + (home[k] == 1 ? p.perimeter : 0);
            const double ships = c.enemyShips * p.attackTroops;
            const double value = c.value * p.intrinsicValueBonus;
            const double moons = c.moons * p.resource;
            const double needed = threat[k] * p.forceRatio;
            auto add = [&](Kind kind, double priority, int least, double strength) {
                goals.push_back({kind, x, z, std::trunc(priority), strength, least, (float(x) + 0.5f) * kCell,
                                 (float(z) + 0.5f) * kCell, 0});
            };
            if (c.enemyStations > 0)
                add(Kind::kAttackBase, base + c.enemyStations * p.attackEnemyBase + moons - ships + value, p.minAttack,
                    needed);
            if (c.enemyShips > 0 && c.enemyStations == 0)
                add(Kind::kAttack, base + moons + ships + value, p.minAttack, needed);
            if (c.ourStations > 0)
                add(Kind::kDefend, base + c.ourStations * p.defend + moons + ships, p.minDefense, needed);
            if (!c.explored && explored[k] == 1)
                add(Kind::kExplore, base + p.exploration, p.minExploration, 0);
            if (c.moons > 0)
                add(Kind::kResource, base + moons + ships, p.minResource, needed);
        }
    // Escorting, by where the ship is now; its point where it was (0x40f060).
    for (const Escorted &e : escorted) {
        const size_t k = size_t(std::clamp(e.z, 0, down - 1) * across + std::clamp(e.x, 0, across - 1));
        const double priority =
            enemy[k] * p.distanceFromEnemy + home[k] * p.distanceFromHome + p.escort + (home[k] == 1 ? p.perimeter : 0);
        goals.push_back({Kind::kEscort, e.x, e.z, std::trunc(priority), 0, p.minEscort, e.px, e.pz, e.unit});
    }
    return goals;
}

std::vector<Strategy::Goal> Strategy::capped(std::vector<Goal> goals, const Personality &p) {
    std::stable_sort(goals.begin(), goals.end(), [](const Goal &a, const Goal &b) { return a.priority < b.priority; });
    std::array<int, 6> counted{};
    std::vector<Goal> kept;
    for (const Goal &g : goals) {
        const size_t k = size_t(g.kind);
        if (p.maxEval[k] == kNoCap || counted[k] < p.maxEval[k]) {
            ++counted[k];
            kept.push_back(g);
        }
    }
    return kept;
}

void Strategy::plan(Scheduler &s, const std::vector<Goal> &goals, const std::vector<Ship> &ships,
                    const Personality &p) {
    std::map<size_t, const Ship *> byUnit;
    for (const Ship &ship : ships)
        byUnit[ship.unit] = &ship;
    // Those a walk took from a goal it found done go on together, a squad
    // of their own.
    std::set<size_t> moved;
    for (std::vector<size_t> &group : s.pending) {
        std::erase_if(group, [&](size_t u) { return !byUnit.count(u) || moved.count(u); });
        moved.insert(group.begin(), group.end());
    }
    // Ships gone, or no longer the player's, leave their squads; empty
    // squads go.
    // A save from before squads had their numbers: each counts as new.
    if (s.squadIds.size() != s.squads.size()) {
        s.squadIds.clear();
        s.paired.clear();
        for (size_t q = 0; q < s.squads.size(); ++q)
            s.squadIds.push_back(s.nextSquad++);
    }
    std::set<size_t> squadded;
    for (std::vector<size_t> &squad : s.squads) {
        std::erase_if(squad, [&](size_t u) { return !byUnit.count(u) || moved.count(u); });
        squadded.insert(squad.begin(), squad.end());
    }
    for (size_t q = s.squads.size(); q-- > 0;)
        if (s.squads[q].empty()) {
            s.squads.erase(s.squads.begin() + std::ptrdiff_t(q));
            s.squadIds.erase(s.squadIds.begin() + std::ptrdiff_t(q));
        }
    std::set<uint32_t> fresh;
    auto addSquad = [&](std::vector<size_t> units) {
        s.squads.push_back(std::move(units));
        s.squadIds.push_back(s.nextSquad);
        fresh.insert(s.nextSquad++);
    };
    for (std::vector<size_t> &group : s.pending)
        if (!group.empty())
            addSquad(std::move(group));
    s.pending.clear();
    // A new ship, a squad of one.
    for (const Ship &ship : ships)
        if (!squadded.count(ship.unit) && !moved.count(ship.unit))
            addSquad({ship.unit});
    s.goals = goals;
    s.committed.clear();
    s.taken.clear();
    s.barred.clear();
    s.bids.clear();
    // Pairings last as long as their squad and goal (0x4144d0): a goal
    // gets one from each squad when it has none, and a new squad one
    // for each goal (0x414620, 0x4146d0), each only from a squad with a
    // ship it may send then. A squad whose ships a script holds when a
    // goal appears never bids for it after.
    const std::set<uint32_t> present(s.squadIds.begin(), s.squadIds.end());
    std::erase_if(s.paired, [&](const auto &pair) {
        return !present.count(pair.first) ||
               std::none_of(goals.begin(), goals.end(), [&](const Goal &g) { return g.same(pair.second); });
    });
    auto paired = [&](uint32_t id, const Goal &goal) {
        return std::any_of(s.paired.begin(), s.paired.end(),
                           [&](const auto &pair) { return pair.first == id && pair.second.same(goal); });
    };
    auto sendable = [&](size_t q) {
        return std::any_of(s.squads[q].begin(), s.squads[q].end(), [&](size_t u) { return !byUnit[u]->refused; });
    };
    // The pairings are the program's one list of bids, kept in its order
    // from plan to plan: each new one goes to the front (0x414546), the
    // new squads' first, a squad's goals as its kinds' lists hold them
    // (0x4146d0), then the bare goals', each goal's squads in their order
    // (0x414620); a stable sort by utility after (0x413a30, 0x414da0)
    // leaves those tied as they were.
    auto list = [](Kind kind) {
        switch (kind) {
        case Kind::kAttackBase:
        case Kind::kAttack:
            return 0;
        case Kind::kEscort:
        case Kind::kDefend:
            return 1;
        case Kind::kResource:
            return 2;
        case Kind::kExplore:
            break;
        }
        return 3;
    };
    std::vector<size_t> byList(goals.size());
    std::iota(byList.begin(), byList.end(), size_t(0));
    std::stable_sort(byList.begin(), byList.end(),
                     [&](size_t a, size_t b) { return list(goals[a].kind) < list(goals[b].kind); });
    std::vector<bool> bare(goals.size());
    for (size_t g = 0; g < goals.size(); ++g)
        bare[g] = std::none_of(s.paired.begin(), s.paired.end(),
                               [&](const auto &pair) { return pair.second.same(goals[g]); });
    std::vector<std::pair<uint32_t, Goal>> made;
    auto pair = [&](size_t q, size_t g) {
        if (!paired(s.squadIds[q], goals[g]) && sendable(q))
            made.emplace_back(s.squadIds[q], goals[g]);
    };
    for (size_t q = 0; q < s.squads.size(); ++q)
        if (fresh.count(s.squadIds[q]))
            for (size_t g : byList)
                if (!bare[g])
                    pair(q, g);
    for (size_t g = 0; g < goals.size(); ++g)
        if (bare[g])
            for (size_t q = 0; q < s.squads.size(); ++q)
                pair(q, g);
    s.paired.insert(s.paired.begin(), made.rbegin(), made.rend());
    std::map<uint32_t, size_t> squadOf;
    for (size_t q = 0; q < s.squads.size(); ++q)
        squadOf[s.squadIds[q]] = q;
    std::vector<size_t> unbid; // pairings with no ship to bid, last
    for (size_t k = 0; k < s.paired.size(); ++k) {
        const size_t q = squadOf.at(s.paired[k].first);
        const size_t g = size_t(
            std::find_if(goals.begin(), goals.end(), [&](const Goal &goal) { return goal.same(s.paired[k].second); }) -
            goals.begin());
        Bid bid{q, g, 0, {}, k};
        int64_t sum = 0;
        for (size_t unit : s.squads[q]) {
            const Ship &ship = *byUnit[unit];
            if (ship.refused)
                continue;
            const double far = std::abs(goals[g].px - ship.x) + std::abs(goals[g].pz - ship.z);
            const int64_t utility = int64_t(goals[g].priority) + int64_t(std::trunc(far * p.distanceFromGoal)) + 1;
            bid.ships.emplace_back(utility, unit);
            sum += utility;
        }
        if (bid.ships.empty()) {
            unbid.push_back(k);
            continue;
        }
        bid.utility = sum / int64_t(bid.ships.size());
        std::stable_sort(bid.ships.begin(), bid.ships.end(),
                         [](const auto &a, const auto &b) { return a.first > b.first; });
        s.bids.push_back(std::move(bid));
    }
    std::stable_sort(s.bids.begin(), s.bids.end(), [](const Bid &a, const Bid &b) { return a.utility > b.utility; });
    std::vector<std::pair<uint32_t, Goal>> sorted;
    for (const Bid &bid : s.bids)
        sorted.push_back(s.paired[bid.pairing]);
    for (size_t k : unbid)
        sorted.push_back(s.paired[k]);
    s.paired = std::move(sorted);
    for (size_t k = 0; k < s.bids.size(); ++k)
        s.bids[k].pairing = k;
}

bool Strategy::met(const Scheduler &s, const std::vector<Ship> &ships, size_t goal) {
    int count = 0;
    double strength = 0;
    for (const auto &[unit, g] : s.committed)
        if (g == goal) {
            ++count;
            for (const Ship &ship : ships)
                if (ship.unit == unit)
                    strength += ship.strength;
        }
    return count >= s.goals[goal].ships && strength >= s.goals[goal].needed;
}

std::vector<size_t> Strategy::walk(Scheduler &s, const std::vector<Ship> &ships,
                                   const std::function<bool(const Goal &)> &done) {
    size_t total = 0;
    for (const std::vector<size_t> &squad : s.squads)
        total += squad.size();
    std::set<size_t> ordered;
    // Ships gone to a pending squad are no longer the bidding squad's.
    std::set<size_t> pending;
    for (const std::vector<size_t> &group : s.pending)
        pending.insert(group.begin(), group.end());
    for (const Bid &bid : s.bids) {
        if (s.committed.size() >= total)
            break;
        const Goal &goal = s.goals[bid.goal];
        if (done && done(goal))
            continue;
        // The whole squad goes, not stopping once the goal has enough.
        if (!met(s, ships, bid.goal))
            for (const auto &[utility, unit] : bid.ships)
                if (!s.committed.count(unit) && !s.barred.count({unit, bid.goal}) && !pending.count(unit)) {
                    s.committed[unit] = bid.goal;
                    s.taken.push_back(unit);
                }
        if (met(s, ships, bid.goal) || goal.kind == Kind::kDefend || goal.kind == Kind::kEscort)
            ordered.insert(bid.goal);
    }
    // The least of those started and short is let go.
    std::optional<size_t> least;
    std::set<size_t> started;
    for (const auto &[unit, g] : s.committed)
        started.insert(g);
    for (size_t g : started)
        if (!met(s, ships, g) && (!least || s.goals[g].priority < s.goals[*least].priority))
            least = g;
    if (least)
        for (auto it = s.committed.begin(); it != s.committed.end();)
            if (it->second == *least) {
                s.barred.insert({it->first, *least});
                std::erase(s.taken, it->first);
                it = s.committed.erase(it);
            } else {
                ++it;
            }
    return {ordered.begin(), ordered.end()};
}

void Strategy::finished(Scheduler &s, size_t goal) {
    std::vector<size_t> group;
    for (auto it = s.committed.begin(); it != s.committed.end();)
        if (it->second == goal) {
            group.push_back(it->first);
            std::erase(s.taken, it->first);
            it = s.committed.erase(it);
        } else {
            ++it;
        }
    if (!group.empty())
        s.pending.push_back(std::move(group));
}

} // namespace reluva::storm3d
