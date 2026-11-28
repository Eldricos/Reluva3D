// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/play/strategy.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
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

namespace {

// Each cell's steps, eight ways, to the nearest that `from` takes; with
// none, the grid's longer side (0x4215a0).
std::vector<int> stepsFrom(const std::vector<bool> &from, int across, int down) {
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

} // namespace

std::vector<Strategy::Goal> Strategy::goalsOf(const std::vector<Cell> &cells, int across, int down,
                                              const Personality &p) {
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
                goals.push_back({kind, x, z, std::trunc(priority), strength, least});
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
    return goals;
}

std::vector<std::optional<size_t>> Strategy::assign(const std::vector<Ship> &ships, const std::vector<Goal> &goals,
                                                    const Personality &p) {
    struct Match {
        double utility;
        size_t ship;
        size_t goal;
    };
    std::vector<Match> matches;
    for (size_t s = 0; s < ships.size(); ++s)
        for (size_t g = 0; g < goals.size(); ++g) {
            const double cx = (goals[g].x + 0.5) * kCell;
            const double cz = (goals[g].z + 0.5) * kCell;
            const double far = std::abs(cx - ships[s].x) + std::abs(cz - ships[s].z);
            matches.push_back({goals[g].priority + std::trunc(far * p.distanceFromGoal) + 1, s, g});
        }
    std::stable_sort(matches.begin(), matches.end(),
                     [](const Match &a, const Match &b) { return a.utility > b.utility; });
    std::vector<std::optional<size_t>> to(ships.size());
    std::set<std::pair<size_t, size_t>> refused; // a ship taken back from a goal isn't offered it again
    // Enough: its ships and its strength (0x411ac0).
    auto enough = [&](size_t g, const std::vector<double> &strength, const std::vector<int> &count) {
        return count[g] >= goals[g].ships && strength[g] >= goals[g].needed;
    };
    for (int round = 0; round < 8; ++round) {
        std::vector<double> strength(goals.size(), 0);
        std::vector<int> count(goals.size(), 0);
        for (size_t s = 0; s < ships.size(); ++s)
            if (to[s]) {
                strength[*to[s]] += ships[s].strength;
                ++count[*to[s]];
            }
        // Best matches first: a ship not yet committed goes to a goal that
        // still wants more.
        for (const Match &m : matches) {
            if (to[m.ship] || refused.count({m.ship, m.goal}) || enough(m.goal, strength, count))
                continue;
            to[m.ship] = m.goal;
            strength[m.goal] += ships[m.ship].strength;
            ++count[m.goal];
        }
        // Those at goals still short are taken back, to try elsewhere.
        bool changed = false;
        for (size_t s = 0; s < ships.size(); ++s)
            if (to[s] && !enough(*to[s], strength, count)) {
                refused.insert({s, *to[s]});
                to[s].reset();
                changed = true;
            }
        if (!changed)
            break;
    }
    return to;
}

} // namespace reluva::storm3d
