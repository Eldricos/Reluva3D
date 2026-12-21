// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/storm3d/formats/config_file.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <optional>
#include <string>
#include <vector>

namespace reluva::storm3d {

/**
 * Where a computer player sends its ships: the strategic map's goals,
 * scored by its personality and matched to its ships, as the game's own
 * description of its scheduler (AI/AIPs/Scheduler_README.txt) has it.
 * See docs/engines/storm3d/games/armada/systems/computer-player.md.
 */
class Strategy {
public:
    /** No cap on a kind's goals: the program's -99999 (0x41a9af). */
    static constexpr int kNoCap = -99999;
    /**
     * A personality's priorities, modifiers and least forces (an .aip's),
     * by the keys the program reads (0x41af90); all 0 and a period of 100
     * before any file (0x41a920).
     */
    struct Personality {
        double attackTroops = 0;        // attack_troops_priority
        double attackEnemyBase = 0;     // attack_enemy_base_priority
        double defend = 0;              // defend_priority
        double exploration = 0;         // exploration_priority
        double resource = 0;            // resource_priority
        double escort = 0;              // escort_priority
        double perimeter = 0;           // perimeter_priority
        double intrinsicValueBonus = 0; // intrinsic_value_bonus
        double distanceFromHome = 0;    // distance_from_home_priority_modifier
        double distanceFromEnemy = 0;   // distance_from_enemy_priority_modifier
        double distanceFromGoal = 0;    // distance_from_goal_match_modifier
        double forceRatio = 0;          // max_matching_force_ratio: the threat's share a goal wants committed
        int minAttack = 0;              // min_attack_force: the ships an attack wants, on a base too
        int minDefense = 0;             // min_defense_force
        int minResource = 0;            // min_resource_force
        int minExploration = 0;         // min_exploration_force
        int minEscort = 0;              // min_escort_force
        // MAX_EVAL_<kind> and MAX_EXEC_<kind>, by Kind: how many goals of a
        // kind are bid on, the cheapest first; 0 none, kNoCap all. MAX_EXEC
        // only raises MAX_EVAL as a file's read (0x41b733).
        std::array<int, 6> maxEval{kNoCap, kNoCap, kNoCap, kNoCap, kNoCap, kNoCap};
        std::array<int, 6> maxExec{kNoCap, kNoCap, kNoCap, kNoCap, kNoCap, kNoCap};
        int period = 100;  // recompute_strategy_period: the updates between its plans
        bool read = false; // a file was read: without one, its player does nothing (0x418f2e)
    };
    /**
     * A personality from its file, over `base` where it says nothing: a
     * computer player's own, as a mission's file only changes what it has
     * (0x41a770).
     */
    static Personality personalityOf(const std::string &file, const ConfigFile::Loader &loader,
                                     const Personality &base);
    /** The same over a bare one. */
    static Personality personalityOf(const std::string &file, const ConfigFile::Loader &loader);
    /** A computer player's before any file (0x41a920). */
    static Personality bare() { return {}; }

    /** The strategic map's cell, 400 across (strategic_AI_config.txt's resolutions). */
    static constexpr float kCell = 400;
    /** How its threat spreads: strategic_AI_config.txt's two cycles of 0.8, over 25 (0x41ff40). */
    static constexpr int kRelaxCycles = 2;
    static constexpr double kRelaxBy = 0.8;
    static constexpr double kRelaxFrom = 25;

    /** What a cell of the strategic map holds, for one player (0x420920 on). */
    struct Cell {
        int ourStations = 0;
        int enemyStations = 0;
        int enemyShips = 0; // the others' units there that aren't stations, seen or not
        double threat = 0;  // their maxHealth times attackPower, added up, stations too
        double value = 0;   // their intrinsicValue, added up
        int moons = 0;      // dilithium moons
        bool explored = false;
    };
    /**
     * A grid's threat spread to the cells about each over kRelaxFrom: each
     * cycle, each of its eight neighbours gets the most of its own and
     * kRelaxBy of it, over 1.41 corner to corner; under kRelaxFrom, none.
     */
    static std::vector<double> relaxed(std::vector<double> threat, int across, int down);
    enum class Kind { kAttackBase, kAttack, kDefend, kExplore, kResource, kEscort };
    /** A goal at a cell or a ship to escort, its raw priority, and what it wants committed. */
    struct Goal {
        Kind kind = Kind::kExplore;
        int x = 0;
        int z = 0;
        double priority = 0;
        double needed = 0; // strength: the spread threat there times max_matching_force_ratio
        int ships = 0;     // and ships at least
        float px = 0;      // its point, from the map's corner: the cell's middle, or where the escorted ship was
        float pz = 0;
        size_t escorted = 0; // an escort's ship
        /**
         * The same goal as `other`, from one plan to the next: a cell's, or
         * an escort's of the same ship wherever it's gone, made as the ship
         * comes and kept till it goes (0x419d10), its pairings with it.
         */
        bool same(const Goal &other) const {
            if (kind == Kind::kEscort)
                return other.kind == kind && escorted == other.escorted;
            return kind == other.kind && x == other.x && z == other.z;
        }
    };
    /** A ship of its own a computer player escorts: a freighter or a construction ship (0x419d10). */
    struct Escorted {
        size_t unit = 0;
        int x = 0; // its cell now
        int z = 0;
        float px = 0; // where it was when it came, from the map's corner
        float pz = 0;
    };
    /**
     * Each cell's steps, eight ways, to the nearest that `from` takes;
     * with none, the grid's longer side (0x4215a0).
     */
    static std::vector<int> stepsFrom(const std::vector<bool> &from, int across, int down);
    /**
     * The goals on a map of `across` by `down` cells (row by row), each
     * cell's valid ones and their raw priorities, whole numbers (0x40e4a0
     * on): the steps, eight ways, from the nearest cell with our stations
     * and with theirs, times their modifiers, and perimeter_priority on the
     * ring next to ours; then, attacking where they've ships and no
     * stations, their ships times attack_troops_priority and their value
     * times intrinsic_value_bonus, and moons times resource_priority;
     * defending ours, our stations times defend_priority, their ships' and
     * the moons'; attacking a base, theirs times
     * attack_enemy_base_priority, less their ships', with the value and
     * moons; exploring a cell next to one seen, exploration_priority; a
     * cell with moons, the moons' and their ships'.
     */
    static std::vector<Goal> goalsOf(const std::vector<Cell> &cells, int across, int down, const Personality &p,
                                     const std::vector<Escorted> &escorted = {});
    /**
     * The goals bid on: of each kind, the first MAX_EVAL in the order of
     * their priority, lowest first, as the program sorts them (0x4142e0).
     */
    static std::vector<Goal> capped(std::vector<Goal> goals, const Personality &p);

    /** A ship to send: which, where it is (x and z), its strength (maxHealth times attackPower), and if it's refused. */
    struct Ship {
        size_t unit = 0;
        float x = 0;
        float z = 0;
        double strength = 0;
        bool refused = false; // a script's (SetSpecialForcesFlag, or its orders): in a squad, but not sent (0x4109f0)
    };
    /** A squad's bid for a goal: its utility, and its ships' own, best first. */
    struct Bid {
        size_t squad = 0;
        size_t goal = 0;
        int64_t utility = 0;
        std::vector<std::pair<int64_t, size_t>> ships; // utility, unit
        size_t pairing = 0;                            // its place in the scheduler's pairings
    };
    /**
     * A computer player's scheduler between its plans (0x413300): its
     * squads, kept from plan to plan; the goals and bids of its last plan;
     * and which ship is committed to which goal.
     */
    struct Scheduler {
        std::vector<std::vector<size_t>> squads; // units
        std::vector<uint32_t> squadIds;          // each squad's number, for as long as it lasts
        uint32_t nextSquad = 0;
        std::vector<Goal> goals;
        std::vector<std::pair<uint32_t, Goal>> paired; // squad number, goal: those it may bid for, as last sorted
        std::vector<Bid> bids;
        std::map<size_t, size_t> committed;         // unit, goal
        std::vector<size_t> taken;                  // the committed, in the order the walks took them
        std::set<std::pair<size_t, size_t>> barred; // unit, goal: taken back, not offered it again till the next plan
        std::vector<std::vector<size_t>>
            pending; // ships of goals a walk found done: a squad each, new at the next plan
    };
    /**
     * A plan (0x413710, 0x414090, 0x413a30): ships gone out of their
     * squads, new ones a squad each, the walks' pending squads made;
     * every commitment let go; squads paired with goals, a pairing made
     * only when its squad is new or its goal has none, and kept while
     * both last; and each paired squad's bid for its goal, its
     * ships' utility the goal's priority and their distance to its point,
     * x and z added, times distance_from_goal_match_modifier, whole, and 1
     * (0x410640); the squad's their whole average, the bids best first,
     * those tied in the order they last had, a new one before them.
     */
    static void plan(Scheduler &s, const std::vector<Goal> &goals, const std::vector<Ship> &ships,
                     const Personality &p);
    /**
     * One walk of the bids (0x413a90), best first while ships are free: a
     * goal not yet met takes every free ship of the bidding squad; a goal
     * met, or defending or escorting whatever it has, is ordered. Then the
     * least of the goals started but short is let go, its ships barred
     * from it (0x414780). A goal `done` says is done gets no ships
     * (0x412300).
     * @return the goals whose committed ships are given their orders
     */
    static std::vector<size_t> walk(Scheduler &s, const std::vector<Ship> &ships,
                                    const std::function<bool(const Goal &)> &done = {});
    /**
     * A goal a walk ordered and found done then (0x4107e0 returning 2):
     * its committed ships leave their squads and their commitments, one
     * squad to be made new at the next plan (0x414ac0).
     */
    static void finished(Scheduler &s, size_t goal);
    /** Whether a goal has the ships and strength committed it wants (0x411ac0). */
    static bool met(const Scheduler &s, const std::vector<Ship> &ships, size_t goal);
};

} // namespace reluva::storm3d
