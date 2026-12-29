// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "engines/age/own_text.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::age {

/**
 * The game's strings: mmlang.dll's string tables (its only resources),
 * by id. See docs/engines/age/games/mm2/formats/mmlang.md. And Reluva's
 * own lines, as a translation's reluva.txt puts them.
 */
class GameStrings {
public:
    /**
     * Reads mmlang.dll's tables, and reluva.txt's lines where a
     * translation gives one. Fails if there's no mmlang.dll, or it isn't a
     * Windows DLL.
     */
    Error load(const SearchSet &files);
    /** Whether load() found any strings. */
    bool loaded() const { return !_strings.empty(); }
    /** The string, or `fallback` if there's none. */
    std::string get(uint32_t id, const std::string &fallback = {}) const;
    /** A line of Reluva's own as the translation has it (else its English), with `args` put in. */
    std::string say(OwnLine line, const std::vector<std::string> &args = {}) const;
    /** A line of reluva.txt by its English, for those named at run time (the help viewer's): as the translation has it, else the English. */
    std::string own(std::string_view english) const;

private:
    std::map<uint32_t, std::string> _strings;
    std::map<std::string, std::string, std::less<>> _own; // by its English
};

namespace strings {
/**
 * The Crash Course lessons' names, one after another from these, in the
 * order of `race/<city>/crash<n>data.csv`: London's, then San Francisco's.
 */
constexpr uint32_t kLondonLessons = 532;
constexpr uint32_t kSfLessons = 545;
constexpr uint32_t kLessonCount = 13;
} // namespace strings

} // namespace reluva::age
