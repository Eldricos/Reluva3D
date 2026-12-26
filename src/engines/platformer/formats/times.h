// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace reluva::platformer {

/** The longest time kept, in ticks: a hundred hours. */
constexpr uint64_t kMostTicks = uint64_t(100) * 60 * 60 * 60;

/** A time in the game's ticks (60 a second) as the game shows it: "1:23.45", the hundredths rounded down. */
std::string timeText(uint64_t ticks);

/**
 * The best time each level has been finished in, in ticks, for each
 * difficulty: what times.txt in the game's save folder keeps
 * (docs/engines/platformer/formats/times.md).
 */
struct BestTimes {
    std::array<std::map<std::string, uint64_t>, 3> levels; // by Skill, then the level's file

    /** The best time kept for a level at a difficulty; none when it has none. */
    std::optional<uint64_t> best(int skill, const std::string &file) const;
    /**
     * Keeps a time the level was finished in, where it beats the one kept,
     * or there's none. A level whose file isn't a plain file name, a time of
     * 0 or over kMostTicks, or a difficulty there isn't, is passed over.
     * @return Whether it's kept: a new best.
     */
    bool record(int skill, const std::string &file, uint64_t ticks);

    /** Equal when every time is. */
    bool operator==(const BestTimes &) const = default;
};

/** The best times in a times.txt; a line or a section that can't be read is left out, a file that can't, whole. */
BestTimes parseBestTimes(std::string_view text);

/** The best times as parseBestTimes reads them back. */
std::string writeBestTimes(const BestTimes &times);

} // namespace reluva::platformer
