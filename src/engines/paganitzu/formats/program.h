// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/formats/messages.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::paganitzu {

/** The texts that a part's game program holds itself, rather than the file of messages. */
enum class ProgramText {
    kTrapSpiders, ///< Part 1's, as the next is, and kHairGrows.
    kUseBoulders,
    kDoorShut,
    kHairGrows,
    kAmulets, ///< Part 2's, as the dream's four and kAmuletDrawing are.
    kDreamt,
    kDreamtOf,
    kOnlyADream,
    kAwake,
    kAmuletDrawing, ///< What BASIC's DRAW is given for each on the panel; it has no place.
    kPaused,
    kBonusPoints,
    kFile, ///< Written before a saved game's number, and kUsed after it: neither has a place.
    kUsed,
    kCount,
};

/**
 * Those texts, read from the player's own copy of the program, PAGA<n>.002
 * (docs/engines/paganitzu/formats/programs.md).
 */
class ProgramTexts {
public:
    /** Fails, leaving every text empty, unless the program is one whose texts are where they're known to be. */
    Error read(int part, std::span<const uint8_t> file);
    /** Empty for one that the part hasn't. */
    std::span<const MessageLine> text(ProgramText which) const { return _texts.at(size_t(which)); }

private:
    std::array<std::vector<MessageLine>, size_t(ProgramText::kCount)> _texts;
};

/** The same of the title program, PAGA<n>.001: what's in none of its messages. */
struct TitleTexts {
    std::string pressEnter;
    std::string yourScore;                  ///< Before the score itself.
    std::array<std::string, 5> bestPlayers; ///< The names on the table of high scores before anyone has played.

    /** Fails, leaving every text empty, unless the program is one whose texts are where they're known to be. */
    Error read(int part, std::span<const uint8_t> file);
};

} // namespace reluva::paganitzu
