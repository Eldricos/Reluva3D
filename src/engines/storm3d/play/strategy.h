// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/storm3d/formats/config_file.h"

#include <cstddef>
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
        int period = 100;               // recompute_strategy_period: the updates between its plans
        bool read = false;              // a file was read: without one, its player does nothing (0x418f2e)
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
    enum class Kind { kAttackBase, kAttack, kDefend, kExplore, kResource };
    /** A goal at a cell, its raw priority, and what it wants committed. */
    struct Goal {
        Kind kind = Kind::kExplore;
        int x = 0;
        int z = 0;
        double priority = 0;
        double needed = 0; // strength: the spread threat there times max_matching_force_ratio
        int ships = 0;     // and ships at least
    };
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
    static std::vector<Goal> goalsOf(const std::vector<Cell> &cells, int across, int down, const Personality &p);

    /** A ship to send: where it is (x and z), and its strength, its maxHealth times attackPower. */
    struct Ship {
        float x = 0;
        float z = 0;
        double strength = 0;
    };
    /**
     * Each ship's goal (into `goals`), or none: matches of every ship and
     * goal, the goal's priority and the ship's distance to its cell's
     * middle, x and z added, times distance_from_goal_match_modifier, best
     * first (0x410640); each ship committed to its best goal while one
     * wants more, until the goal has its ships and strength; then those
     * committed to goals that didn't get enough, taken back.
     */
    static std::vector<std::optional<size_t>> assign(const std::vector<Ship> &ships, const std::vector<Goal> &goals,
                                                     const Personality &p);
};

} // namespace reluva::storm3d
