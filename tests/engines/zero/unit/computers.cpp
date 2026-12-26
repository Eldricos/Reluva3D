// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: how the computer's soldiers find their way.

#include "engines/zero/battle/computer_soldiers.h"
#include "engines/zero/battle/navigator.h"
#include "engines/zero/battle/vectors.h"

#include "tests/support/test.h"

#include <random>
#include <utility>

using namespace reluva;
using namespace reluva::zero;

namespace {

// Whether someone walking as told gets there within the time.
bool arrives(const Battlefield &field, const gfx::Vec3 &from, const gfx::Vec3 &to, float seconds) {
    constexpr float kStep = 1.0f / 30;
    std::mt19937 random(1);
    SoldierClass type;
    Soldier soldier(type, from, 0);
    Navigator navigator(field);
    navigator.setGoal(to);
    for (float t = 0; t < seconds; t += kStep) {
        const Heading heading = navigator.update(kStep, soldier.place(), random);
        Controls controls;
        controls.forward = heading.way[2];
        controls.strafe = -heading.way[0]; // it faces along z
        controls.jump = heading.jump;
        soldier.update(kStep, controls, field.world());
        if (length(minus(soldier.place(), to)) < 3)
            return true;
    }
    return false;
}

Battlefield makeField(float wallTo, const std::vector<WorldBarrier> &barriers) {
    CollisionWorld world;
    world.addFace({{-100, 0, -100}, {-100, 0, 100}, {100, 0, 100}, {100, 0, -100}}, Stops::kAll, -1);
    world.addFace({{-wallTo, 0, 20}, {-wallTo, 10, 20}, {8, 10, 20}, {8, 0, 20}}, Stops::kAll, 1);
    world.finish();
    World map;
    map.barriers = barriers;
    Battlefield out;
    out.take(std::move(world), std::move(map), {}, {});
    return out;
}

void testRound(const std::filesystem::path &) {
    const Battlefield field = makeField(100, {});
    CHECK(arrives(field, {30, 0, 0}, {30, 0, 50}, 10)); // straight
    CHECK(arrives(field, {5, 0, 0}, {5, 0, 50}, 20));   // round the wall's end
    Navigator navigator(field);
    CHECK(navigator.isOpen({0, 0, 0}, {0, 0, 1}, 5));
    CHECK(!navigator.isOpen({0, 0, 18}, {0, 0, 1}, 5)); // the wall
    CHECK(!navigator.isOpen({0, 0, 98}, {0, 0, 1}, 5)); // the edge
}

void testBarrier(const std::filesystem::path &) {
    const gfx::Mat4 place{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 40, 0, 40, 1};
    const Battlefield field = makeField(100, {{"soldiers", place, {5, 0, 2}, 1}, {"tanks", place, {50, 0, 30}, 8}});
    const Navigator navigator(field);
    CHECK(!navigator.isOpen({40, 0, 36}, {0, 0, 1}, 4));
    CHECK(navigator.isOpen({50, 0, 36}, {0, 0, 1}, 4));
    CHECK(navigator.isOpen({40, 0, 40}, {0, 0, 1}, 4)); // out of it
    CHECK(arrives(field, {39, 0, 25}, {39, 0, 60}, 20));
}

void testDeadEnd(const std::filesystem::path &) {
    const auto at = [](float x, float z) { return gfx::Mat4{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, 0, z, 1}; };
    const Battlefield field = makeField(
        100,
        {{"end", at(40, 60), {12, 0, 1}, 1}, {"side", at(28, 50), {1, 0, 11}, 1}, {"side", at(52, 50), {1, 0, 11}, 1}});
    CHECK(arrives(field, {39, 0, 45}, {39, 0, 80}, 40));
}

// A ridge too steep to walk up, but low enough to look like a way.
void testSteep(const std::filesystem::path &) {
    CollisionWorld world;
    world.addFace({{-100, 0, -100}, {-100, 0, 100}, {100, 0, 100}, {100, 0, -100}}, Stops::kAll, -1);
    world.addFace({{-8, 0, 20}, {-8, 5.4f, 26}, {8, 5.4f, 26}, {8, 0, 20}}, Stops::kAll, 1);
    world.addFace({{-8, 5.4f, 26}, {-8, 0, 32}, {8, 0, 32}, {8, 5.4f, 26}}, Stops::kAll, 1);
    // Walls from its ends, so that feeling along it leads nowhere.
    world.addFace({{8, 0, 2}, {8, 10, 2}, {8, 10, 32}, {8, 0, 32}}, Stops::kAll, 2);
    world.addFace({{-8, 0, 2}, {-8, 10, 2}, {-8, 10, 32}, {-8, 0, 32}}, Stops::kAll, 3);
    world.finish();
    Battlefield field;
    field.take(std::move(world), {}, {}, {});
    CHECK(arrives(field, {0, 0, 15}, {0, 0, 50}, 60));
}

void testSkills(const std::filesystem::path &) {
    MissionSetup setup;
    setup.teams[3].relations[1] = Relation::kFriend;
    setup.enemySkill[2] = 9;
    setup.playerSkill[0] = -8;
    const auto hard = skillsOf(setup, Difficulty::kHard, 1);
    CHECK(hard[1] == 4 && hard[2] == 20 && hard[3] == 4);
    const auto easy = skillsOf(setup, Difficulty::kEasy, 1);
    CHECK(easy[1] == 1 && easy[2] == 4);
}

const test::Suite kSuite("zero.unit.computers", {
                                                    {"round", testRound},
                                                    {"barrier", testBarrier},
                                                    {"dead-end", testDeadEnd},
                                                    {"steep", testSteep},
                                                    {"skills", testSkills},
                                                });

} // namespace
