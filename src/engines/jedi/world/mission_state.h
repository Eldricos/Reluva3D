// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/belongings.h"
#include "engines/jedi/world/cheats.h"
#include "engines/jedi/world/fixed_math.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace reluva::jedi {

/** How many clock ticks there are to a second. */
constexpr int kClockRate = 145;

/** What the player and the level's machinery both use and change. */
struct MissionState {
    static constexpr size_t kGoals = 10;

    int object = -1; // the player's, in Scene::objects
    Fixed feet = 0;  // the player's height: the object's is behind it in a jump or on a step
    int yaw = 0;
    Fixed nod = 0;           // of the head, down, with each step
    Vector3 velocity;        // the player's, a second, for what leads them
    bool wallsMoved = false; // in the player's sector, since they last moved
    bool dead = false;
    uint32_t leftAloneAt = 0; // when dead, the clock at which enemies stop attacking
    bool complete = false;

    Belongings carried;
    std::optional<Belongings> taken; // from the player as the mission started
    int nextWeapon = -1;             // to take in hand, if any

    /** What the player has on now. */
    struct Worn {
        bool headlight = false;
        bool goggles = false;
        bool mask = false;
        bool cleats = false;
    };
    Worn worn;
    /** What keeps the player from harm. */
    enum class Protection {
        kNone,
        kItem,  // for a while, against what's shot or goes off
        kCheat, // against everything
    };
    Protection protection = Protection::kNone;
    Cheats cheats;
    /** How much of each colour the screen flashes, up to 17: when hurt, when the shields are, and for what's found. */
    ///@{
    Fixed red = 0;
    Fixed green = 0;
    Fixed blue = 0;
    ///@}
    /** Which goals are met, by the numbers their machines and items have in the .gol. */
    ///@{
    std::array<bool, kGoals> triggerGoals{};
    std::array<bool, kGoals> itemGoals{};
    ///@}
    int secrets = 0; // in the level
    int secretsFound = 0;

    /** How many hundredths of the secrets are found: none if there are none (0x2d99f). */
    int secretsPercent() const {
        return secrets == 0 ? 0 : multiply(divide(fromWhole(secretsFound), fromWhole(secrets)), fromWhole(100)) >> 16;
    }
};

/** What a mission's music goes by. */
enum class MissionMood { kStalk, kFight };

/** What a mission asks of whoever runs it; all of it can be left out. */
class MissionHost {
public:
    virtual ~MissionHost() = default;

    /** @param sound A .voc's name. @return Its number, for stopSound; 0 for none. */
    virtual int playSound(const std::string &) { return 0; }
    /** The same, on and on till it's stopped. */
    virtual int playLoop(const std::string &) { return 0; }
    /** The same for one that's heard from a place, once or until it's stopped. */
    virtual int playSoundAt(const std::string &, const Vector3 &, bool /*loops*/) { return 0; }
    virtual void stopSound(int) {}
    /** Moves one of those that are heard from a place. @param part How much of its loudness is left, up to kOne. */
    virtual void moveSound(int, const Vector3 &, Fixed /*part*/) {}
    /** @param number A message's, in TEXT.MSG. */
    virtual void showMessage(int) {}
    /** The mission has become a fight, or is calm again, as it starts. */
    virtual void setMood(MissionMood) {}
};

} // namespace reluva::jedi
