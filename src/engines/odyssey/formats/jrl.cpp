// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/jrl.h"

#include "common/text.h"

namespace reluva::odyssey {

const JournalEntry *JournalQuest::entry(uint32_t id) const {
    for (const JournalEntry &e : entries)
        if (e.id == id)
            return &e;
    return nullptr;
}

Error Journal::read(const GFF &gff) {
    _quests.clear();
    if (gff.kind() != "JRL ")
        return Error::fail("not a JRL file but " + gff.kind());
    for (const GFFStruct &s : gff.root().getList("Categories")) {
        JournalQuest q;
        q.tag = s.getString("Tag");
        q.name = s.getLocString("Name");
        q.priority = uint32_t(s.getInt("Priority"));
        q.comment = s.getString("Comment");
        q.plotIndex = int32_t(s.getInt("PlotIndex", -1));
        q.planetID = int32_t(s.getInt("PlanetID", -1));
        for (const GFFStruct &e : s.getList("EntryList"))
            q.entries.push_back(
                {uint32_t(e.getInt("ID")), e.getInt("End") != 0, e.getLocString("Text"), e.getFloat("XP_Percentage")});
        _quests.push_back(std::move(q));
    }
    return Error::success();
}

const JournalQuest *Journal::find(std::string_view tag) const {
    const std::string wanted = text::toLower(tag);
    for (const JournalQuest &q : _quests)
        if (text::toLower(q.tag) == wanted)
            return &q;
    return nullptr;
}

} // namespace reluva::odyssey
