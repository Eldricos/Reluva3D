// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// odyssey.unit.chargen: character creation's rules, with tables of the
// game's shape written here, as docs/engines/odyssey/games/kotor/systems/
// chargen.md says the game's are.

#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/kotor/chargen.h"
#include "engines/odyssey/kotor/names.h"

#include "tests/support/test.h"

#include <cstring>
#include <filesystem>
#include <random>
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
                             "  label name description hitdie skillstable skillpointbase str dex con wis int cha "
                             "featstable featgain\n"
                             "0 Soldier 134 1308 10 SOL 2 16 14 14 12 10 10 SOL SOL\n"
                             "1 Scout 133 1307 8 SCT 6 12 16 12 12 14 10 SCT SCT\n"
                             "2 Scoundrel 135 1309 6 SCD 8 10 16 10 12 14 14 SCD SCD\n";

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
    // Described by dialog.tlk's 222 to 227, Wisdom before Intelligence.
    CHECK(abilityDescription(Ability::kStr) == 222 && abilityDescription(Ability::kWis) == 225 &&
          abilityDescription(Ability::kInt) == 226 && abilityDescription(Ability::kCha) == 227);
    // A Soldier's body is the large, a Scoundrel's the small, a Scout's the middling.
    CHECK(std::string(appearanceColumn(0)) == "appearance_l" &&
          std::string(appearanceColumn(1)) == "appearancenumber" && std::string(appearanceColumn(2)) == "appearance_s");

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

// A row with no name, one granted, one above level 1, one needing
// another, two to choose, one never the class's and one granted later.
const char *const kFeats = "2DA V2.0\n\n"
                           "  label name description icon mincharlevel prereqfeat1 prereqfeat2 sol_list sol_granted "
                           "sol_recom\n"
                           "0 **** **** **** **** **** **** **** **** **** ****\n"
                           "1 POWER_ATTACK 178 1 ip_pa **** **** **** 3 1 ****\n"
                           "2 IMPROVED_POWER_ATTACK 167 2 ip_ipa 4 1 **** 1 -1 ****\n"
                           "3 ARMOUR_PROF_HEAVY 153 3 ip_ah **** 4 **** 1 -1 2\n"
                           "4 ARMOUR_PROF_MEDIUM 152 4 ip_am **** **** **** 1 -1 1\n"
                           "5 GEAR_HEAD 161 5 ip_gh **** **** **** 0 -1 ****\n"
                           "6 JEDI_DEFENSE 156 6 ip_jd **** **** **** 4 -1 ****\n"
                           "7 IMPLANT_LEVEL_2 165 7 ip_i2 **** **** **** 3 4 ****\n";

const char *const kFeatGain = "2DA V2.0\n\n"
                              "  label sol_reg sol_bon\n"
                              "0 1 1 1\n"
                              "1 2 1 0\n";

void testFeats() {
    using namespace kotor;
    std::vector<CreationClass> classes;
    CHECK(!creationClasses(table(kClasses), table(kSkills), classes));
    std::vector<CreationFeat> feats;
    int choices = 0;
    CHECK(!creationFeats(table(kFeats), table(kFeatGain), classes[0], feats, choices));
    CHECK(choices == 2 && feats.size() == 4);
    CHECK(feats[0].row == 1 && feats[0].granted && feats[0].name == 178 && feats[0].icon == "ip_pa");
    CHECK(feats[1].row == 3 && !feats[1].granted && feats[1].prerequisites[0] == 4 && feats[1].recommended == 2);
    CHECK(feats[2].row == 4 && feats[3].row == 5 && feats[3].recommended == 0);
    // Scout's columns aren't in the table.
    CHECK(creationFeats(table(kFeats), table(kFeatGain), classes[1], feats, choices));

    CHECK(!creationFeats(table(kFeats), table(kFeatGain), classes[0], feats, choices));
    FeatChoice f(feats, choices);
    CHECK(f.has(1) && !f.chosen(1) && !f.shown(3) && f.shown(4) && !f.shown(2) && f.remaining() == 2);
    CHECK(!f.choose(3) && !f.choose(1) && !f.choose(6));
    CHECK(f.choose(4) && f.shown(3) && f.choose(3) && f.remaining() == 0 && !f.canChoose(5));
    // Heavy armour needs medium, so medium stays while heavy is chosen.
    CHECK(!f.unchoose(4) && f.unchoose(3) && f.unchoose(4) && !f.unchoose(1) && f.remaining() == 2);
    f.recommend();
    CHECK(f.had() == std::vector<int>({1, 4, 3}) && f.remaining() == 0);
}

// An LTR file of 28 letters whose rows each let one letter follow: a to
// start, b after a, c after a then b; e in the middle and n at the end
// after any pair, or none where `ends` is false.
std::vector<uint8_t> letterFile(bool ends) {
    const size_t n = 28;
    std::vector<float> v(3 * n + 3 * n * n + 3 * n * n * n, 0.0f);
    // A running total that reaches 1 at `letter`.
    auto only = [&](size_t at, size_t letter) {
        for (size_t i = letter; i < n; ++i)
            v[at + i] = 1.0f;
    };
    only(0, 0);
    only(3 * n + (0 * 3 + 0) * n, 1);
    const size_t triple = 3 * n + 3 * n * n;
    only(triple + ((0 * n + 1) * 3 + 0) * n, 2);
    for (size_t a = 0; a < n; ++a)
        for (size_t b = 0; b < n; ++b) {
            only(triple + ((a * n + b) * 3 + 1) * n, 4);
            if (ends)
                only(triple + ((a * n + b) * 3 + 2) * n, 13);
        }
    std::vector<uint8_t> bytes{'L', 'T', 'R', ' ', 'V', '1', '.', '0', uint8_t(n)};
    bytes.resize(9 + 4 * v.size());
    std::memcpy(bytes.data() + 9, v.data(), 4 * v.size());
    return bytes;
}

void testNames() {
    using Place = LetterTable::Place;
    LetterTable t;
    CHECK(t.read({'L', 'T', 'R', ' ', 'V', '2', '.', '0', 1}));
    std::vector<uint8_t> bytes = letterFile(true);
    CHECK(t.read(std::vector<uint8_t>(bytes.begin(), bytes.end() - 1)));
    CHECK(!t.read(bytes) && t.letters() == 28);
    CHECK(t.single(Place::kStart)[0] == 1.0f && t.after(0, Place::kStart)[0] == 0.0f &&
          t.after(0, Place::kStart)[1] == 1.0f && t.after(0, 1, Place::kStart)[2] == 1.0f &&
          t.after(5, 7, Place::kEnd)[12] == 0.0f && t.after(5, 7, Place::kEnd)[13] == 1.0f);

    std::mt19937 random(7);
    for (int i = 0; i < 50; ++i) {
        const std::string name = kotor::makeName(t, random, {"abcn"});
        // A draw of 0 to 11 ends it by the twelfth letter, and the filter
        // keeps out the shortest.
        CHECK(name.size() >= 5 && name.size() <= 12 && name.compare(0, 3, "Abc") == 0 && name.back() == 'n');
        CHECK(name.find_first_not_of('e', 3) == name.size() - 1);
    }
    for (int i = 0; i < 20; ++i)
        CHECK(kotor::makeName(t, random, {}, 5).size() <= 5);
    // Names that can't end come to nothing.
    CHECK(!t.read(letterFile(false)) && kotor::makeName(t, random, {}).empty());
}

} // namespace

} // namespace reluva::odyssey

static const reluva::test::Suite
    kSuite("odyssey.unit.chargen",
           {
               {"classes", [](const std::filesystem::path &) { reluva::odyssey::testClasses(); }},
               {"abilities", [](const std::filesystem::path &) { reluva::odyssey::testAbilities(); }},
               {"skills", [](const std::filesystem::path &) { reluva::odyssey::testSkills(); }},
               {"feats", [](const std::filesystem::path &) { reluva::odyssey::testFeats(); }},
               {"names", [](const std::filesystem::path &) { reluva::odyssey::testNames(); }},
           });
