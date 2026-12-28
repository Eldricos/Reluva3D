// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// odyssey.unit.chargen: character creation's rules, with tables of the
// game's shape written here, as docs/engines/odyssey/games/kotor/systems/
// chargen.md says the game's are.

#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/kotor/chargen.h"

#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::odyssey {

namespace {

TwoDA table(const std::string &text) {
    TwoDA t;
    CHECK(!t.parse(std::vector<uint8_t>(text.begin(), text.end())));
    return t;
}

const char *const kClasses = "2DA V2.0\n\n"
                             "  label name description hitdie skillstable skillpointbase str dex con wis int cha\n"
                             "0 Soldier 134 1308 10 SOL 2 16 14 14 12 10 10\n"
                             "1 Scout 133 1307 8 SCT 6 12 16 12 12 14 10\n"
                             "2 Scoundrel 135 1309 6 SCD 8 10 16 10 12 14 14\n";

const char *const kSkills = "2DA V2.0\n\n"
                            "  label sol_class sol_reco sct_class sct_reco scd_class scd_reco\n"
                            "0 ComputerUse 0 6 1 1 0 7\n"
                            "1 Demolitions 1 3 1 2 1 2\n"
                            "2 Stealth 0 7 0 7 1 1\n"
                            "3 Awareness 1 2 1 4 1 4\n"
                            "4 Persuade 0 **** 0 **** 1 8\n"
                            "5 Repair 0 4 1 3 0 6\n"
                            "6 Security 0 5 0 6 1 3\n"
                            "7 TreatInjury 1 1 1 5 0 5\n";

void testClasses() {
    using namespace kotor;
    std::vector<CreationClass> classes;
    CHECK(!creationClasses(table(kClasses), table(kSkills), classes));
    CHECK(classes.size() == 3 && classes[0].label == "Soldier" && classes[2].label == "Scoundrel");
    CHECK(classes[1].skillPointBase == 6 && classes[1].hitDie == 8 && classes[1].name == 133);
    CHECK(classes[0].recommended[size_t(Ability::kStr)] == 16 && classes[0].recommended[size_t(Ability::kInt)] == 10);
    CHECK(classes[0].classSkills[1] && classes[0].classSkills[7] && !classes[0].classSkills[0]);
    // Treat Injury first, then Awareness, Demolitions, ...; Persuade's **** leaves it out.
    CHECK(classes[0].recommendedSkills == std::vector<int>({7, 3, 1, 5, 6, 0, 2}));
    CHECK(creationClasses(table(kClasses), table("2DA V2.0\n\n  label\n0 X\n"), classes));
}

void testAbilities() {
    using namespace kotor;
    CHECK(abilityModifier(10) == 0 && abilityModifier(11) == 0 && abilityModifier(18) == 4);
    CHECK(abilityModifier(9) == -1 && abilityModifier(8) == -1 && abilityModifier(7) == -2);
    CHECK(raiseCost(8) == 1 && raiseCost(13) == 1 && raiseCost(14) == 2 && raiseCost(15) == 2 && raiseCost(16) == 3);

    AbilityPoints p;
    CHECK(p.remaining() == 30 && p.score(Ability::kCha) == 8);
    CHECK(p.lower(Ability::kStr) == kBelowEightString && p.score(Ability::kStr) == 8);
    // 8 to 18 costs 6 + 4 + 6 = 16, and lowering gives each back.
    for (int i = 0; i < 10; ++i)
        CHECK(p.raise(Ability::kStr) == 0);
    CHECK(p.score(Ability::kStr) == 18 && p.remaining() == 14);
    CHECK(p.raise(Ability::kStr) == kAboveEighteenString && p.remaining() == 14);
    CHECK(p.lower(Ability::kStr) == 0 && p.score(Ability::kStr) == 17 && p.remaining() == 17);
    // Short of points, nothing changes.
    for (int i = 0; i < 9; ++i)
        p.raise(Ability::kDex);
    CHECK(p.score(Ability::kDex) == 17 && p.remaining() == 4);
    CHECK(p.raise(Ability::kDex) == 0 && p.score(Ability::kDex) == 18 && p.remaining() == 1);
    for (int i = 0; i < 6; ++i)
        p.raise(Ability::kCon);
    CHECK(p.score(Ability::kCon) == 9 && p.remaining() == 0);

    // Each class's recommended scores cost the 30 exactly.
    std::vector<CreationClass> classes;
    CHECK(!creationClasses(table(kClasses), table(kSkills), classes));
    for (const CreationClass &c : classes) {
        p.recommend(c);
        CHECK(p.remaining() == 0);
        for (int a = 0; a < kAbilities; ++a)
            CHECK(p.score(Ability(a)) == c.recommended[size_t(a)]);
    }
}

void testSkills() {
    using namespace kotor;
    std::vector<CreationClass> classes;
    CHECK(!creationClasses(table(kClasses), table(kSkills), classes));
    const CreationClass &soldier = classes[0];
    CHECK(creationSkillPoints(soldier, 10) == 2 && creationSkillPoints(soldier, 6) == 1);
    CHECK(creationSkillPoints(classes[2], 14) == 10);

    SkillPoints s(classes[2], 14);
    CHECK(s.remaining() == 10 && s.cost(2) == 1 && s.cost(0) == 2 && s.highest(2) == 4 && s.highest(0) == 2);
    CHECK(s.raise(0) && s.raise(0) && !s.raise(0) && s.remaining() == 6);
    CHECK(s.lower(0) && s.remaining() == 8 && !s.lower(7) && !s.raise(-1));
    s.recommend();
    // Stealth, Demolitions, then Security as far as 10 points go.
    CHECK(s.rank(2) == 4 && s.rank(1) == 4 && s.rank(6) == 2 && s.remaining() == 0);
}

} // namespace

} // namespace reluva::odyssey

static const reluva::test::Suite
    kSuite("odyssey.unit.chargen",
           {
               {"classes", [](const std::filesystem::path &) { reluva::odyssey::testClasses(); }},
               {"abilities", [](const std::filesystem::path &) { reluva::odyssey::testAbilities(); }},
               {"skills", [](const std::filesystem::path &) { reluva::odyssey::testSkills(); }},
           });
