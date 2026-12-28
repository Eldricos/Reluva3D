// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/campaign.h"

#include <cctype>
#include <cstdlib>

namespace reluva::newworlds {

namespace {

bool sameName(std::string_view a, std::string_view b) {
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

// The text's lines, each with its own line ending.
std::vector<std::string_view> splitLines(std::string_view text) {
    std::vector<std::string_view> lines;
    while (!text.empty()) {
        const size_t end = text.find('\n');
        const size_t n = end == std::string_view::npos ? text.size() : end + 1;
        lines.push_back(text.substr(0, n));
        text.remove_prefix(n);
    }
    return lines;
}

// The value after the line's "=" (the exe's second strtok token, atoi'd).
int lineValue(std::string_view line) {
    const size_t eq = line.find('=');
    if (eq == std::string_view::npos)
        return 0;
    return std::atoi(std::string(line.substr(eq + 1)).c_str());
}

} // namespace

const char *progressKey(int alignment) {
    static constexpr const char *kKeys[] = {"FedLevel", "KliLevel", "RomLevel", "TauLevel", "MetLevel", "HubLevel"};
    return alignment >= 0 && alignment < 6 ? kKeys[alignment] : nullptr;
}

int sideAlignment(char side) {
    switch (std::toupper(static_cast<unsigned char>(side))) {
    case 'F':
        return 0;
    case 'K':
        return 1;
    case 'R':
        return 2;
    default:
        return -1;
    }
}

int levelNumber(const std::vector<Level> &levels, std::string_view shortName) {
    int number = 0;
    for (const Level &l : levels) {
        if (l.commentedOut)
            continue;
        ++number;
        if (sameName(l.shortName, shortName))
            return number;
    }
    return 0;
}

GameResolution parseResolution(std::string_view gameIni) {
    GameResolution r;
    bool inSection = false;
    for (std::string_view line : splitLines(gameIni)) {
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.front())))
            line.remove_prefix(1);
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back())))
            line.remove_suffix(1);
        if (!line.empty() && line.front() == '[') {
            inSection = sameName(line, "[STNW]");
            continue;
        }
        const size_t eq = line.find('=');
        if (!inSection || eq == std::string_view::npos)
            continue;
        std::string_view key = line.substr(0, eq);
        while (!key.empty() && std::isspace(static_cast<unsigned char>(key.back())))
            key.remove_suffix(1);
        const int value = lineValue(line);
        // (Within reason: the exe takes any number.)
        if (value < 320 || value > 8192)
            continue;
        if (sameName(key, "GAMEXRES"))
            r.width = value;
        else if (sameName(key, "GAMEYRES"))
            r.height = value;
    }
    return r;
}

CampaignProgress parseProgress(std::string_view gameIni) {
    CampaignProgress p;
    p.read = true;
    std::array<bool, 6> seen{};
    for (std::string_view line : splitLines(gameIni))
        for (int a = 0; a < 6; ++a)
            if (!seen[size_t(a)] && line.find(progressKey(a)) != std::string_view::npos) {
                p.reached[size_t(a)] = lineValue(line);
                seen[size_t(a)] = true;
            }
    return p;
}

std::string recordProgress(std::string_view gameIni, int alignment, int number) {
    const char *key = progressKey(alignment);
    if (!key || number <= 0)
        return std::string(gameIni);
    std::vector<std::string_view> lines = splitLines(gameIni);
    // The file's own line ending, for a line written new.
    const std::string_view eol = gameIni.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";
    std::string out;
    bool found = false;
    for (std::string_view line : lines) {
        if (!found && line.find(key) != std::string_view::npos) {
            found = true;
            if (lineValue(line) < number) {
                const size_t body = line.find_last_not_of("\r\n");
                const std::string_view ending = body == std::string_view::npos ? line : line.substr(body + 1);
                out += std::string(key) + "=" + std::to_string(number) + std::string(ending.empty() ? eol : ending);
                continue;
            }
        }
        out += line;
    }
    if (!found) {
        const std::string added = std::string(key) + "=" + std::to_string(number) + std::string(eol);
        std::string with;
        bool placed = false;
        for (std::string_view line : splitLines(out)) {
            with += line;
            if (!placed && line.find("[STNW]") != std::string_view::npos) {
                if (line.back() != '\n')
                    with += eol;
                with += added;
                placed = true;
            }
        }
        if (!placed) {
            if (!with.empty() && with.back() != '\n')
                with += eol;
            with += "[STNW]" + std::string(eol) + added;
        }
        out = std::move(with);
    }
    return out;
}

bool levelReached(const CampaignProgress &progress, const std::vector<Level> &levels, std::string_view shortName,
                  char side) {
    if (!progress.read || shortName.empty())
        return true;
    const char first = char(std::toupper(static_cast<unsigned char>(shortName[0])));
    if (first == 'C')
        return true;
    if (first != 'F' && first != 'K' && first != 'R' && first != 'J')
        return true; // the ECTS, test and demo levels aren't in the campaign
    const int alignment = sideAlignment(side);
    const int number = levelNumber(levels, shortName);
    if (alignment < 0 || number == 0)
        return true;
    return number <= progress.reached[size_t(alignment)];
}

} // namespace reluva::newworlds
