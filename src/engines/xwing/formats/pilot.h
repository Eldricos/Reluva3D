// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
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

} // namespace reluva::xwing
