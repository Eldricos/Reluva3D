// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Character creation's rules: the classes a new character can take, the
// abilities bought with points, and the skills
// (docs/engines/odyssey/games/kotor/systems/chargen.md).

#include "common/types.h"
#include "engines/odyssey/formats/two_da.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::odyssey::kotor {

/** The abilities, in classes.2da's and the scripts' order. */
enum class Ability { kStr, kDex, kCon, kWis, kInt, kCha };
constexpr int kAbilities = 6;

/** The abilities as the ability screen lists them, top to bottom (0x6f1d63). */
constexpr std::array<Ability, kAbilities> kScreenAbilities = {Ability::kStr, Ability::kDex, Ability::kCon,
                                                              Ability::kInt, Ability::kWis, Ability::kCha};

constexpr int kSkills = 8; // skills.2da's rows

/** A class a new character can take, from its classes.2da row. */
struct CreationClass {
    int row = 0;
    std::string label;
    uint32_t name = 0xffffffff;        // dialog.tlk
    uint32_t description = 0xffffffff; // dialog.tlk
    int hitDie = 0;
    int skillPointBase = 0;
    std::array<int, kAbilities> recommended{}; // by Ability
    std::string skillsTable;                   // its skills.2da columns' prefix, lower case
    std::array<bool, kSkills> classSkills{};
    std::vector<int> recommendedSkills; // skills.2da rows, first first
};

/**
 * Soldier, Scout and Scoundrel, classes.2da's rows 0 to 2, with their
 * class skills from `skills`.
 */
Error creationClasses(const TwoDA &classes, const TwoDA &skills, std::vector<CreationClass> &out);

/** An ability's modifier: half its difference from 10, rounded down. */
int abilityModifier(int score);

/** The points raising a score from `score` costs at creation: 1 to 13, 2 at 14 and 15, 3 above (0x6f14b0). */
int raiseCost(int score);

/** dialog.tlk's complaints at the ability screen's limits. */
constexpr uint32_t kBelowEightString = 42180;
constexpr uint32_t kAboveEighteenString = 42181;

/** The ability screen's scores and points. */
class AbilityPoints {
public:
    static constexpr int kPoints = 30; // a new character's (0x643e79)
    static constexpr int kLowest = 8;
    static constexpr int kHighest = 18;

    AbilityPoints();

    int score(Ability a) const { return _scores[size_t(a)]; }
    int remaining() const { return _remaining; }

    /** Raises `a` by one, or returns the complaint's strref and leaves it, or 0 when there aren't the points. */
    uint32_t raise(Ability a);

    /** Lowers `a` by one, giving back what raising it to there cost, or returns the complaint's strref. */
    uint32_t lower(Ability a);

    /** The class's recommended scores, and the points they leave. */
    void recommend(const CreationClass &c);

private:
    std::array<int, kAbilities> _scores{};
    int _remaining = kPoints;
};

/** The skill points a new character of `c` has with intelligence `intelligence` (guessed, chargen.md). */
int creationSkillPoints(const CreationClass &c, int intelligence);

/** The skill screen's ranks and points. */
class SkillPoints {
public:
    SkillPoints(const CreationClass &c, int intelligence);

    int rank(int skill) const { return _ranks[size_t(skill)]; }
    int remaining() const { return _remaining; }

    /** A rank's cost in points: 1 for a class skill, 2 for another (guessed). */
    int cost(int skill) const;

    /** The most ranks a skill can have at creation: 4 for a class skill, 2 for another (guessed). */
    int highest(int skill) const;

    /** Adds a rank, if there are the points and room. */
    bool raise(int skill);

    /** Takes one away, giving back its cost. */
    bool lower(int skill);

    /** Spends the points on the class's recommended skills, in their order, as far as they go (guessed). */
    void recommend();

private:
    const CreationClass *_class;
    std::array<int, kSkills> _ranks{};
    int _points = 0;
    int _remaining = 0;
};

} // namespace reluva::odyssey::kotor
