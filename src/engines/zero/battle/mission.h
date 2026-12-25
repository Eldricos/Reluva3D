// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero {

/** The teams there can be: 0 is nobody's, 1 and 2 fight, and the rest are locals'. */
constexpr size_t kTeams = 8;

/** Whose army a team is, by its number in the program (0x4fd340). */
enum class Side : uint8_t { kNone, kAlliance, kEmpire, kRepublic, kCis, kLocals };
constexpr size_t kSides = 6;

/** How a team takes another. */
enum class Relation : int8_t { kEnemy = -1, kNeutral = 0, kFriend = 1 };

/** What a side is given for a battle by a planet it holds in Galactic Conquest; a bit each (0x731a84). */
enum class Bonus : uint8_t {
    kRegeneration = 0x01,
    kSensorJam = 0x04,
    kHero = 0x08,
    kReinforcements = 0x10,
    kSabotage = 0x20,
    kSneakAttack = 0x40,
    kTraining = 0x80,
};
constexpr size_t kBonusBits = 8;

/** The bonus the scripts of the menus and missions name so, in any letters; none for others. */
std::optional<Bonus> bonusNamed(const std::string &name);

/** Music for a part of a battle, or a voice for a moment of it. */
struct BattleCue {
    std::string sound;
    /** From this many reinforcements down; a fraction of the first number where `isFraction`. */
    float reinforcements = 0;
    bool isFraction = false;
    int stage = 0; ///< Music's: a battle only goes on to later ones.
};

/** What a mission's script says of a team. */
struct TeamSetup {
    /** A class of soldiers, and how many the computer has of them at once. */
    struct UnitClass {
        std::string name;
        int most = 0;
        bool isHero = false; ///< Which no player can choose.
    };
    /** What's lost a second while the posts held are worth no more than `value`. */
    struct Bleed {
        int value = 0;
        float rate = 0;
    };

    std::string name; ///< "Republic", which names its side too.
    std::string icon;
    Side side = Side::kNone;
    std::vector<UnitClass> classes;
    std::string hero;       ///< Its class; it only comes by bringHero().
    uint8_t bonuses = 0;    ///< Bits of Bonus.
    int units = 0;          ///< On the map at once.
    int reinforcements = 0; ///< To begin with, those on the map among them.
    float aggressiveness = 1;
    std::vector<Bleed> bleeds;
    std::array<Relation, kTeams> relations{}; ///< Itself with it.

    bool has(Bonus bonus) const { return (bonuses & uint8_t(bonus)) != 0; }
    void give(Bonus bonus) { bonuses |= uint8_t(bonus); }
    /** Has the hero among its soldiers, in the place of one of the first class (0x4fd9a0). */
    void bringHero();

    std::vector<BattleCue> music;
    std::string victoryMusic;
    std::string defeatMusic;
    std::string outOfBoundsVoice;
    std::array<std::string, kTeams> bleedingVoices; ///< What it hears when each team loses reinforcements.
    std::array<BattleCue, kTeams> lowVoices;        ///< And when each has few left.
    std::array<std::array<std::string, kBonusBits>, kTeams> bonusVoices; ///< And of each team's bonuses, by bit.
    std::vector<std::pair<std::string, std::string>> objectives;         ///< Colours, and texts' keys.
};

/** Where a camera looks from before the player is on the map. */
struct CameraShot {
    std::array<float, 4> turn{1, 0, 0, 0}; ///< A quaternion, w first.
    std::array<float, 3> place{};
};

/** What a mission's script sets up (docs/engines/zero/games/swbf/systems/battles.md). */
struct MissionSetup {
    std::array<TeamSetup, kTeams> teams;
    int attacker = 0;
    bool historical = false; ///< Whether the locals of the map's time have their vehicles.
    /** How high flyers may go on this map, the computer's and the player's, and how low. */
    ///@{
    float maxFlyHeight = 1e6f;
    float maxPlayerFlyHeight = 1e6f;
    float minFlyHeight = -1e6f;
    ///@}
    std::string birds; ///< The texture of the birds that fly by; empty for none.
    float birdSize = 1;
    float birdsLowest = -1e6f; ///< No flock flies lower.
    float spawnPeriod = 15;    ///< Seconds between waves of soldiers,
    float spawnStep = 0.5f;    ///< and between the parts of one.
    float vehicleReach = 45;   ///< How far the computer's soldiers go for a vehicle, in metres (0x4ab7e0).
    bool staysInGuns = false;  ///< Whether those at guns stay there with nobody about.
    float attackerSnipeRange = 140;
    float defenderSnipeRange = 140;
    std::vector<std::string> deathRegions;
    /** Added to how good each side is at each difficulty: easy, medium, hard. */
    ///@{
    std::array<int, 3> playerSkill{};
    std::array<int, 3> enemySkill{};
    ///@}
    std::vector<CameraShot> cameras;
    std::map<std::string, std::string> sounds; ///< For the screens in a battle, by what for.
    /** What it reads: a file, and after a ";" what of it. */
    std::vector<std::string> files;
    std::vector<std::pair<std::string, std::string>> streams; ///< Files and streams in them.
};

/** The side of a name; kNone for any other. */
Side sideOf(const std::string &name);

} // namespace reluva::zero
