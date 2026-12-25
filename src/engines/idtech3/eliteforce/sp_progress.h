// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/cvars.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::idtech3::eliteforce {

/**
 * How far the player has come in single player, read from the game's own
 * memory and settings for the achievements
 * (docs/engines/idtech3/games/stvef/systems/achievements.md).
 */
class SpProgress {
public:
    /** What it's read from, of the level running. */
    struct Source {
        std::string map; ///< Its name, in lower case.
        /** A number in the player's own record (the client), at an offset. */
        std::function<int32_t(int32_t offset)> player;
        const CvarStore *cvars = nullptr;
        bool expansion = false; ///< The Expansion Pack's game code is running.
        bool credits = false;   ///< The closing credits were asked for.
    };

    /** Every fact's name. */
    static const std::vector<std::string> &facts();
    /** A fact's value now; none if it means nothing on this level. */
    static std::optional<int64_t> fact(const Source &source, std::string_view name);
};

/**
 * The settings that change the game's rules and that no menu has, put back
 * to what the game starts with, and its cheats turned off: before a level
 * of a fair session starts.
 * @param underway The game goes on, from a saved game or the level before:
 *        what saved games keep is left as it is.
 */
void keepRulesFair(CvarStore &cvars, bool underway);

} // namespace reluva::idtech3::eliteforce
