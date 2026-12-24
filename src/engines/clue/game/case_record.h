// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <iosfwd>
#include <set>

namespace reluva::clue {

/**
 * What the person at this machine has done in a game since the deal, for its achievements: the rules keep only
 * what they still need. Saved with the game.
 */
struct CaseRecord {
    /** False in a game from a save that didn't have the record: its counts began part way. */
    bool whole = true;
    /** Turns ended, suggestions and accusations: whatever tells the player something new. */
    int played = 0;
    /** Suggestions answered, or that nobody could. */
    int suggestions = 0;
    /** Those of them naming two or more of the player's own cards. */
    int bluffs = 0;
    /** Those made at a turn's start, in a room the player had been brought to. */
    int summoned = 0;
    /** Those right in all three. */
    int right = 0;
    /** The rooms suggested in and those whose secret passage was taken, a bit each. */
    ///@{
    unsigned rooms = 0;
    unsigned passages = 0;
    ///@}
    /** The things in the rooms that have reacted, by their placement in the level. */
    std::set<size_t> touched;

    /** Writes it as text, and reads it back; load() is false if it's damaged. */
    ///@{
    void save(std::ostream &out) const;
    bool load(std::istream &in);
    ///@}
};

} // namespace reluva::clue
