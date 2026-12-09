// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::sfc {

/** One side of a mission as its script describes it to the mission matcher. */
struct MissionTeamSpec {
    std::string name;   ///< the script's own ("Player Team", "Enemy Team")
    uint32_t races = 0; ///< a bit an empire it may be (bit 0 the Federation... 7 the Mirak)
    std::string title;  ///< the mission's title as this side sees it; "Mystery?" for sides no one plays
    /** A bit an empire this side has a briefing for. */
    uint32_t briefings = 0;
};

/**
 * What a mission script (`Assets/Scripts/*.scr`, a DLL) tells the game
 * about its mission, as its `MissionSpecEntry` export returns it: the
 * mission matcher's view of it. docs/engines/sfc/games/sfc2/formats/scr.md.
 */
struct MissionSpec {
    std::string script;  ///< the name it gives itself ("Uni_X3M1ATemple")
    std::string summary; ///< its briefing's summary, or a multiplayer mission's rules
    /** 0 a Dynaverse mission, 1 a story's, 2 a tutorial, 4 a skirmish, 5 multiplayer, 8 a playback. */
    uint32_t kind = 0;
    uint32_t location = 0; ///< the first of its location's three words: 0 or 1, use not traced
    uint32_t politics = 0; ///< the second: whose hex it may be in, as bits
    /**
     * The third: the hex's terrain (0x1 to 0x20), base (0x40 to 0x400)
     * and planet (0x800 to 0x4000) it may be in, as bits.
     */
    uint32_t hex = 0;
    std::vector<MissionTeamSpec> teams;
};

/**
 * Loads a mission script into an emulated process of its own and calls its
 * `MissionSpecEntry`, as the game does when a campaign begins, then reads
 * the spec it returns.
 * @param name The script's file name, for its module.
 */
Error readMissionSpec(const std::string &name, const std::vector<uint8_t> &script, MissionSpec &out);

/** The names of an empire's bits in a race mask, by the game's order ("Federation, ISC"). */
std::string raceNames(uint32_t races);

/** A location's hex bits in words ("homeworld; any terrain"). */
std::string hexNames(uint32_t hex);

/**
 * What a script's characters say, from the text in its file: lines that
 * start with whose they are ("Science Officer: ..."), in the file's order.
 */
std::vector<std::string> scriptLines(const std::vector<uint8_t> &script);

/**
 * The scripts a script names among `known` (other than itself): a story
 * mission names those that may follow it.
 */
std::vector<std::string> namedScripts(const std::vector<uint8_t> &script, const std::string &self,
                                      const std::vector<std::string> &known);

} // namespace reluva::sfc
