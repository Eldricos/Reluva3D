// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <map>

namespace reluva::clue {

/**
 * How far each saved case was played on, in a file beside the saves of a fair session. A game lost shows the
 * case file's cards, and every suggestion tells something, so going back to an earlier save would give the
 * answer away.
 */
class CaseJournal {
public:
    /** Reads the file; one that isn't there, or a damaged line, is a case not known. */
    explicit CaseJournal(std::filesystem::path file);

    /** Whether the case, by its deal's seed, is in it: only those saved are. */
    bool has(uint32_t seed) const { return _played.count(seed) != 0; }
    /** Whether a save of the case is where it was last left: CaseRecord::played as the save has it. */
    bool isLatest(uint32_t seed, int played) const;
    /** The case has been played as far as this: written at once, if it's further than before. */
    Error note(uint32_t seed, int played);

private:
    std::filesystem::path _file;
    std::map<uint32_t, int> _played;
};

} // namespace reluva::clue
