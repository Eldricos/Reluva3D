// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/times.h"

#include "common/text.h"
#include "engines/platformer/formats/text_file.h"

#include <charconv>
#include <iterator>

namespace reluva::platformer {

namespace {

// Each difficulty's section, by Skill.
constexpr const char *kSections[] = {"easy", "normal", "hard"};

bool parseTicks(std::string_view text, uint64_t &out) {
    const char *end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, out);
    return ec == std::errc() && ptr == end && !text.empty() && out > 0 && out <= kMostTicks;
}

} // namespace

std::string timeText(uint64_t ticks) {
    const uint64_t seconds = ticks / 60;
    return text::format("%llu:%02llu.%02llu", static_cast<unsigned long long>(seconds / 60),
                        static_cast<unsigned long long>(seconds % 60),
                        static_cast<unsigned long long>(ticks % 60 * 100 / 60));
}

std::optional<uint64_t> BestTimes::best(int skill, const std::string &file) const {
    if (skill < 0 || skill >= int(levels.size()))
        return std::nullopt;
    const auto it = levels[size_t(skill)].find(file);
    return it != levels[size_t(skill)].end() ? std::optional<uint64_t>(it->second) : std::nullopt;
}

bool BestTimes::record(int skill, const std::string &file, uint64_t ticks) {
    if (skill < 0 || skill >= int(levels.size()) || !plainFileName(file) || ticks == 0 || ticks > kMostTicks)
        return false;
    const std::optional<uint64_t> kept = best(skill, file);
    if (kept && *kept <= ticks)
        return false;
    levels[size_t(skill)][file] = ticks;
    return true;
}

BestTimes parseBestTimes(std::string_view text) {
    BestTimes out;
    std::vector<TextSection> sections;
    if (splitSections(text, sections, 1u << 20))
        return out;
    for (const TextSection &s : sections)
        for (size_t skill = 0; skill < std::size(kSections); ++skill) {
            if (s.name != kSections[skill])
                continue;
            for (const std::string &line : s.lines) {
                std::string file;
                std::string value;
                uint64_t ticks = 0;
                // Each level once: a second line for one is kept only where it's better.
                if (keyValue(line, file, value) && parseTicks(value, ticks))
                    out.record(int(skill), file, ticks);
            }
        }
    return out;
}

std::string writeBestTimes(const BestTimes &times) {
    std::string out = "# The best times of a Reluva platformer game's levels: <level file>=<ticks, 60 a second>.\n";
    for (size_t skill = 0; skill < std::size(kSections); ++skill) {
        if (times.levels[skill].empty())
            continue;
        out += text::format("[%s]\n", kSections[skill]);
        for (const auto &[file, ticks] : times.levels[skill])
            out += text::format("%s=%llu\n", file.c_str(), static_cast<unsigned long long>(ticks));
    }
    return out;
}

} // namespace reluva::platformer
