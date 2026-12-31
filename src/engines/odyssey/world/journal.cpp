// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The journal's quests' states (docs/engines/odyssey/games/kotor/systems/
// journal.md).

#include "engines/odyssey/world/world.h"

#include "common/text.h"

#include <algorithm>
#include <string>

namespace reluva::odyssey {

uint32_t World::journalState(const std::string &quest) const {
    const auto it = _journal.find(text::toLower(quest));
    return it == _journal.end() ? 0 : it->second;
}

// A lower state is refused unless asked for (published: nwscript.nss on
// AddJournalQuestEntry's bAllowOverrideHigher); the same one changes
// nothing (guessed).
bool World::setJournalState(const std::string &quest, uint32_t state, bool allowLower) {
    if (quest.empty())
        return false;
    const std::string tag = text::toLower(quest);
    const auto it = _journal.find(tag);
    const uint32_t now = it == _journal.end() ? 0 : it->second;
    if (state == now || (state < now && !allowLower))
        return false;
    if (it == _journal.end())
        _journalOrder.push_back(tag);
    _journal[tag] = state;
    _log.push_back("journal: " + tag + " at " + std::to_string(state));
    return true;
}

void World::removeJournalState(const std::string &quest) {
    const std::string tag = text::toLower(quest);
    if (!_journal.erase(tag))
        return;
    _journalOrder.erase(std::remove(_journalOrder.begin(), _journalOrder.end(), tag), _journalOrder.end());
    _log.push_back("journal: " + tag + " taken out");
}

} // namespace reluva::odyssey
