// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The journal's quests, a GFF of kind "JRL " (docs/engines/odyssey/games/
// kotor/formats/jrl.md): each quest's tag and name, and the entries it
// may be at, by their IDs.

#include "engines/odyssey/formats/gff.h"

#include "common/types.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {

/** One state a quest may be at. */
struct JournalEntry {
    uint32_t id = 0;  ///< The state scripts and lines set
    bool end = false; ///< It finishes the quest
    GFFLocString text;
    float xpPercentage = 0;
};

/** A quest. */
struct JournalQuest {
    std::string tag; ///< As scripts and lines name it
    GFFLocString name;
    uint32_t priority = 0; ///< 0 to 4
    std::string comment;   ///< The writer's note
    int32_t plotIndex = -1;
    int32_t planetID = -1; ///< -1 for none
    std::vector<JournalEntry> entries;

    /** The entry with `id`; nullptr if there's none. */
    const JournalEntry *entry(uint32_t id) const;
};

/** The journal's quests, as global.jrl gives them. */
class Journal {
public:
    /** Reads a JRL file's tree; Error, and none kept, if it isn't one. */
    Error read(const GFF &gff);

    const std::vector<JournalQuest> &quests() const { return _quests; }
    /** The quest tagged `tag`, case ignored; nullptr if there's none. */
    const JournalQuest *find(std::string_view tag) const;

private:
    std::vector<JournalQuest> _quests;
};

} // namespace reluva::odyssey
