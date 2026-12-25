// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/conquest.h"
#include "engines/zero/battle/navigator.h"

#include <array>
#include <map>
#include <memory>
#include <random>
#include <vector>

namespace reluva::zero {

/** How hard a battle is, as the options have it. */
enum class Difficulty : uint8_t { kEasy, kMedium, kHard };

/** How good each team's soldiers are, 1 to 20 (0x6d8ba0). */
std::array<int, kTeams> skillsOf(const MissionSetup &setup, Difficulty difficulty, int playerTeam);

/**
 * The computer's soldiers: where they go, whom they see, and how they
 * fight (docs/engines/zero/games/swbf/systems/computer-soldiers.md).
 */
class ComputerSoldiers {
public:
    /** Everything given must outlive it. */
    ComputerSoldiers(Battle &battle, const Battlefield &field, const Conquest &conquest,
                     const std::array<int, kTeams> &skills, uint32_t seed);

    /** Tells them what has happened, and sets their controls for the battle's next update. */
    void update(float seconds, const std::vector<BattleEvent> &events, const std::vector<ConquestEvent> &news);

private:
    // One soldier's, for one life.
    struct Mind {
        explicit Mind(const Navigator &way) : navigator(way) {}

        Navigator navigator;
        int post = -1; // where they're going
        float sinceArrival = 0;
        int enemy = -1;
        gfx::Vec3 seenAt{};
        float unseen = 0;
        float look = 0;    // seconds until they look for enemies again
        gfx::Vec3 aimAt{}; // in the enemy's box, from -1 to 1
        float aimFor = 0;
        float turning = 0; // radians a second
        float lifting = 0;
        float patternFor = 0;
        float ahead = 0;
        float aside = 0;
        bool crouch = false;
        bool advance = false;
        float roll = 0;
        float throwIn = 0;
        float throwing = 0;
        bool trigger = false;

        int ride = -1;                                // the vehicle they're going to, or in
        float rideFor = 0;                            // since they chose it, or got in
        float noRide = 0;                             // seconds until they choose one again
        std::unique_ptr<Battle::Surroundings> around; // for what they drive
        bool lands = false;                           // flies to where it's going to get out there
        float landing = 0;                            // seconds since it began to
        float awayFor = 0;                            // breaks off, to come round again
        gfx::Vec3 awayWay{};
        float idle = 0; // with nobody to shoot at
        bool tapped = false;
    };

    void think(Fighter &fighter, int character, Mind &mind, float seconds);
    void chooseGoal(int character, Mind &mind);
    void lookAround(const Fighter &fighter, Mind &mind, float seconds);
    bool canSee(const Fighter &fighter, int other) const;
    bool canHurt(const Fighter &fighter, const Battle::Target &enemy) const;
    void go(Fighter &fighter, Mind &mind, float seconds, bool facing);
    void fight(Fighter &fighter, const Battle::Target &enemy, Mind &mind, float seconds);
    void moveInFight(Fighter &fighter, const Battle::Target &enemy, Mind &mind, float seconds);
    void chooseWeapon(Fighter &fighter, const Battle::Target &enemy, float far) const;
    void throwAt(Fighter &fighter, const Battle::Target &enemy, Mind &mind, float far, float seconds);
    void aim(Fighter &fighter, const gfx::Vec3 &at, Mind &mind, float seconds);
    // Vehicles and guns (computer_riders.cpp).
    bool chooseRide(const Fighter &fighter, Mind &mind);
    bool goToRide(Fighter &fighter, Mind &mind, float seconds);
    void ride(Fighter &fighter, Mind &mind, float seconds);
    void drive(Fighter &fighter, const Vehicle &in, Mind &mind, float seconds);
    void fly(Fighter &fighter, const Vehicle &in, Mind &mind, float seconds);
    void useGuns(Fighter &fighter, const Seat &seat, const Battle::Target &enemy, Mind &mind, float seconds);
    static void tap(bool &control, Mind &mind);
    void takePosture(Fighter &fighter, bool crouch) const;
    void walk(Fighter &fighter, const gfx::Vec3 &way) const;

    Battle &_battle;
    const Battlefield &_field;
    const Conquest &_conquest;
    std::array<int, kTeams> _skills;
    std::mt19937 _random;
    Battle::Surroundings _around;
    std::map<int, Mind> _minds; // by fighter
};

} // namespace reluva::zero
