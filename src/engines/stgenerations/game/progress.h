// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::stgenerations {

class Campaign;
class Mission;
class SpaceCombat;

/** The parts of a game that achievements are judged by. */
struct Progress {
    const Campaign &campaign;
    /** The away mission being played and its folder, once it has started; or null. */
    const Mission *mission = nullptr;
    std::string folder;
    /** The space combat being fought, or null. */
    const SpaceCombat *combat = nullptr;
};

/**
 * What achievements are judged by: what each fact is and where it comes from is in
 * docs/engines/stgenerations/systems/achievements.md.
 */
///@{
std::vector<std::string> progressFacts();
/** Nothing for a fact of a mission or a combat that isn't being played. */
std::optional<int64_t> progressFact(const Progress &progress, const std::string &name);
///@}

} // namespace reluva::stgenerations
