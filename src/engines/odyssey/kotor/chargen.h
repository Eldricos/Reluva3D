// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Character creation's rules: the classes a new character can take, the
// abilities bought with points, the skills, and the feats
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
    std::string featsTable;             // its feat.2da columns' prefix, lower case
    std::string featGain;               // its featgain.2da columns' prefix, lower case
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

/**
 * The portraits.2da column giving a class's appearance.2da row: the large
 * body for a Soldier (class 0), the small for a Scoundrel (2), and else
 * the middling (0x6d7462).
 */
constexpr const char *appearanceColumn(int classRow) {
    return classRow == 0 ? "appearance_l" : classRow == 2 ? "appearance_s" : "appearancenumber";
}

/**
 * dialog.tlk's description of an ability, as the ability screen shows
 * it: 222 to 227, Strength's to Charisma's (0x6f24d6 to 0x6f2925).
 */
constexpr uint32_t abilityDescription(Ability a) {
    return 222 + uint32_t(a);
}

/** dialog.tlk's labels for a skill of the class's and another (0x6ef5f6). */
constexpr uint32_t kClassSkillString = 38152;
constexpr uint32_t kCrossClassSkillString = 38153;

/**
 * dialog.tlk's complaints at the skill screen's limits: the most ranks
 * of a class skill and another, `<CUSTOM0>` the most (0x6f119a); too few
 * points (0x6f114d); and the question OK asks with points left (0x6f12ac).
 */
constexpr uint32_t kClassSkillLimitString = 42178;
constexpr uint32_t kCrossClassSkillLimitString = 42179;
constexpr uint32_t kSkillPointsString = 42464;
constexpr uint32_t kUnspentSkillPointsString = 41815;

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

/** A feat a new character of a class may have, from its feat.2da row. */
struct CreationFeat {
    int row = 0;
    uint32_t name = 0xffffffff;        // dialog.tlk
    uint32_t description = 0xffffffff; // dialog.tlk
    std::string icon;
    bool granted = false;               ///< Given at level 1, not chosen
    std::array<int, 2> prerequisites{}; ///< feat.2da rows, -1 for none
    int recommended = 0;                ///< Its place among the class's recommended feats, from 1; 0 for none
};

/**
 * The feats of class `c` at level 1, in feat.2da's order: its `_list`
 * column 3 with `_granted` 1 given, 0 and 1 chosen, the others left out
 * (0x5bcdfb to 0x5bce95), and none whose mincharlevel is above 1; and how
 * many it chooses, featgain.2da's level 1 `_reg` and `_bon` together
 * (read at 0x5bcab0; their use at creation inferred).
 */
Error creationFeats(const TwoDA &feats, const TwoDA &featGain, const CreationClass &c, std::vector<CreationFeat> &out,
                    int &choices);

/** The feat screen's choices. */
class FeatChoice {
public:
    FeatChoice(std::vector<CreationFeat> feats, int choices);

    const std::vector<CreationFeat> &feats() const { return _feats; }
    int remaining() const { return _choices - int(_chosen.size()); }

    /** Whether the character has feat.2da row `row`, granted or chosen. */
    bool has(int row) const;
    bool chosen(int row) const;

    /** Whether it can be chosen now: not had, its prerequisites had, and a choice left. */
    bool canChoose(int row) const;

    /** Whether it's shown: had, or its prerequisites had (guessed). */
    bool shown(int row) const;

    bool choose(int row);

    /** Takes back a choice, unless another chosen feat needs it. */
    bool unchoose(int row);

    /** The class's recommended feats, first first, as far as the choices go (guessed). */
    void recommend();

    /** The feats had, granted then chosen, as feat.2da rows. */
    std::vector<int> had() const;

private:
    const CreationFeat *find(int row) const;

    std::vector<CreationFeat> _feats;
    int _choices = 0;
    std::vector<int> _chosen;
};

} // namespace reluva::odyssey::kotor
