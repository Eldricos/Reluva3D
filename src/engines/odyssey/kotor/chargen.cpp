// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/kotor/chargen.h"

#include "common/fs.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::odyssey::kotor {

namespace {

int number(std::string_view cell, int otherwise = 0) {
    if (cell.empty() || cell == "****")
        return otherwise;
    return std::atoi(std::string(cell).c_str());
}

constexpr std::array<std::string_view, kAbilities> kAbilityColumns = {"str", "dex", "con", "wis", "int", "cha"};

} // namespace

Error creationClasses(const TwoDA &classes, const TwoDA &skills, std::vector<CreationClass> &out) {
    out.clear();
    if (skills.rows() != size_t(kSkills))
        return Error::fail("skills.2da has " + std::to_string(skills.rows()) + " rows, not 8");
    // The three the manual names for a new character; the program's own
    // choice of them isn't traced (inferred).
    for (size_t row = 0; row < 3; ++row) {
        if (row >= classes.rows())
            return Error::fail("classes.2da has no row " + std::to_string(row));
        CreationClass c;
        c.row = int(row);
        c.label = std::string(classes.cell(row, "label"));
        c.name = uint32_t(number(classes.cell(row, "name"), -1));
        c.description = uint32_t(number(classes.cell(row, "description"), -1));
        c.hitDie = number(classes.cell(row, "hitdie"));
        c.skillPointBase = number(classes.cell(row, "skillpointbase"));
        for (int a = 0; a < kAbilities; ++a)
            c.recommended[size_t(a)] = number(classes.cell(row, kAbilityColumns[size_t(a)]), AbilityPoints::kLowest);
        c.skillsTable = fs::toLower(classes.cell(row, "skillstable"));
        if (skills.columnIndex(c.skillsTable + "_class") < 0)
            return Error::fail("skills.2da has no " + c.skillsTable + "_class column");
        std::vector<std::pair<int, int>> order; // (place, skill)
        for (int s = 0; s < kSkills; ++s) {
            c.classSkills[size_t(s)] = number(skills.cell(size_t(s), c.skillsTable + "_class")) == 1;
            const std::string_view place = skills.cell(size_t(s), c.skillsTable + "_reco");
            if (!place.empty() && place != "****")
                order.emplace_back(number(place), s);
        }
        std::stable_sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        for (const auto &[place, skill] : order)
            c.recommendedSkills.push_back(skill);
        out.push_back(std::move(c));
    }
    return Error::success();
}

int abilityModifier(int score) {
    // Rounded down, also below 10: 9 gives -1.
    const int d = score - 10;
    return d >= 0 ? d / 2 : -((1 - d) / 2);
}

int raiseCost(int score) {
    if (score > 15)
        return 3;
    return score > 13 ? 2 : 1;
}

AbilityPoints::AbilityPoints() {
    _scores.fill(kLowest);
}

uint32_t AbilityPoints::raise(Ability a) {
    int &s = _scores[size_t(a)];
    if (s >= kHighest)
        return kAboveEighteenString;
    // Short of points it does nothing, and says nothing (0x6f2f5e).
    if (_remaining < raiseCost(s))
        return 0;
    _remaining -= raiseCost(s);
    ++s;
    return 0;
}

uint32_t AbilityPoints::lower(Ability a) {
    int &s = _scores[size_t(a)];
    if (s <= kLowest)
        return kBelowEightString;
    --s;
    _remaining += raiseCost(s);
    return 0;
}

void AbilityPoints::recommend(const CreationClass &c) {
    _scores.fill(kLowest);
    _remaining = kPoints;
    for (int a = 0; a < kAbilities; ++a)
        while (_scores[size_t(a)] < std::clamp(c.recommended[size_t(a)], kLowest, kHighest) &&
               _remaining >= raiseCost(_scores[size_t(a)]))
            raise(Ability(a));
}

int creationSkillPoints(const CreationClass &c, int intelligence) {
    // d20's rule for a first level, at the class's base and the
    // intelligence's modifier, at least 1 (guessed).
    return std::max(1, c.skillPointBase + abilityModifier(intelligence));
}

SkillPoints::SkillPoints(const CreationClass &c, int intelligence)
    : _class(&c), _points(creationSkillPoints(c, intelligence)), _remaining(_points) {
}

int SkillPoints::cost(int skill) const {
    return _class->classSkills[size_t(skill)] ? 1 : 2;
}

int SkillPoints::highest(int skill) const {
    return _class->classSkills[size_t(skill)] ? 4 : 2;
}

bool SkillPoints::raise(int skill) {
    if (skill < 0 || skill >= kSkills || _ranks[size_t(skill)] >= highest(skill) || _remaining < cost(skill))
        return false;
    _remaining -= cost(skill);
    ++_ranks[size_t(skill)];
    return true;
}

bool SkillPoints::lower(int skill) {
    if (skill < 0 || skill >= kSkills || _ranks[size_t(skill)] <= 0)
        return false;
    _remaining += cost(skill);
    --_ranks[size_t(skill)];
    return true;
}

void SkillPoints::recommend() {
    _ranks.fill(0);
    _remaining = _points;
    for (const int skill : _class->recommendedSkills)
        while (raise(skill)) {}
}

} // namespace reluva::odyssey::kotor
