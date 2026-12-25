// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/age/game/record.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::age {

/** How the race being driven stands, after a step of it. */
struct RaceStanding {
    RaceKind kind = RaceKind::kBlitz;
    bool stunt = false; ///< Cruise's stunt, not the cruise.
    bool london = false;
    bool professional = false;
    int weather = 0;       ///< RaceSettings::weather.
    float traffic = 0;     ///< Its density.
    int opponents = 0;     ///< How many started.
    std::string car;       ///< The player's, by its base name.
    bool finished = false; ///< Finished, passed or done, in a way the record takes (or a stunt's own conditions).
    int place = 0;
    float timeLeft = -1;   ///< Seconds; negative without a limit, or past it.
    int touches = 0;       ///< CityLife::carTouches().
    float damage = 0;      ///< 0..1.
    int putBack = 0;       ///< Times the car was put back on the road.
    float speed = 0;       ///< Metres a second.
    bool airborne = false; ///< Upright and moving, with no wheel on the ground.
    bool grounded = true;  ///< A wheel on the ground.
    int chasing = 0;       ///< Police cars after the player.
    bool busted = false;
    bool wrecked = false;
    float shortOf = 0; ///< Metres to the end of the stunt's pier.
};

/**
 * What the achievements are judged by: the driver's record, and the race
 * being driven (docs/engines/age/games/mm2/systems/achievements.md).
 */
class DriverProgress {
public:
    /** The facts it answers for. */
    static std::vector<std::string> facts();
    /** A car's number as `race.car` has it, 0 for one the game doesn't have. */
    static int carNumber(const std::string &base);

    /** Counts what's done in the record; call it when the record changes. */
    void setRecord(const PlayerRecord &record, const RaceCount &raceCount);
    /** A race at its start line. */
    void start();
    /** The race moved on by `dt` seconds. */
    void step(const RaceStanding &now, float dt);

    /** A fact's value; nothing for a race's before the first is driven. */
    std::optional<int64_t> fact(const std::string &name) const;

private:
    enum Chase : uint8_t { kNoChase, kChased, kLostThem, kCaught };

    struct CityRecord {
        std::array<int, 3> won{}; // Blitz, Circuit and Checkpoint races, at either level
        int professional = 0;     // all three kinds', at Professional
        int lessons = 0;
        bool final = false;
    };

    std::optional<int64_t> recordFact(const std::string &name) const;

    std::array<CityRecord, 2> _cities{}; // San Francisco, London
    int _cars = 0;                       // unlocked
    int _paintJobs = 0;

    bool _driven = false; // _now is a race's
    RaceStanding _now;
    float _topSpeed = 0;
    float _airFor = 0; // seconds off the ground, this jump
    float _longestJump = 0;
    Chase _chase = kNoChase;
    int _chaseCars = 0; // the most after the player at once, this chase
    int _chasePutBack = 0;
};

} // namespace reluva::age
