// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::xwing {

// The campaign's missions, numbered from 0 as MISSIONS/MISSION.LST has them.
constexpr int kCampaignMissions = 53;

/**
 * The mission a pilot's campaign stands at: the first not won, or
 * kCampaignMissions with all won; `pilot` is a .PLT file
 * (docs/engines/xwing/games/xwa/formats/pilot.md).
 */
Error campaignMission(const std::vector<uint8_t> &pilot, int &out);

/**
 * Has a pilot's campaign stand at `mission`: those before it won, it and
 * those after never flown. Medals and rank stay as they were.
 */
Error setCampaignMission(std::vector<uint8_t> &pilot, int mission);

/** How a pilot stands,: what the game keeps of its flights. */
struct PilotStanding {
    /** How a mission of the campaign has gone. */
    struct Record {
        int flown = 0;
        int won = 0;
        int lost = 0;
        int bestScore = 0;
        /** In seconds. */
        int bestTime = 0;
        /** 1 the best, 5 the least, 6 for a mission lost; 0 for none. */
        int bestAward = 0;
    };
    std::string name;
    int score = 0;
    /** All flights, of every kind. */
    int flights = 0;
    /** From 0, a target drone; a new pilot's is 2. */
    int rating = 0;
    /** What the last flights earned towards the next rating. */
    int ratingPoints = 0;
    /** From 0, a recruit, to 8, a general. */
    int rank = 0;
    /** The Kalidor Crescent's class: 0 for none, to 6. */
    int crescent = 0;
    std::array<Record, kCampaignMissions> campaign;
};

/** Reads how a pilot stands. */
Error pilotStanding(const std::vector<uint8_t> &pilot, PilotStanding &out);

} // namespace reluva::xwing
