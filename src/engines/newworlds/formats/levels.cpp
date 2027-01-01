// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/bytes.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace reluva::newworlds {

namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
        s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
        s.remove_suffix(1);
    return s;
}

using bytes::sameName;

// "F1,2,Power Corrupts" -> a level; false if the line isn't one.
bool parseLine(std::string_view line, Level &out) {
    const size_t a = line.find(',');
    const size_t b = a == std::string_view::npos ? a : line.find(',', a + 1);
    if (b == std::string_view::npos)
        return false;
    const std::string_view name = trim(line.substr(0, a));
    const std::string_view players = trim(line.substr(a + 1, b - a - 1));
    if (name.empty() || players.empty())
        return false;
    int n = 0;
    for (char c : players) {
        if (!std::isdigit(static_cast<unsigned char>(c)))
            return false;
        n = n * 10 + (c - '0');
        if (n > 999) // (no mission has more than 6)
            return false;
    }
    out = Level{std::string(name), n, std::string(trim(line.substr(b + 1))), false};
    return true;
}

} // namespace

Error parseLevelList(std::string_view text, std::vector<Level> &out, std::vector<std::string> *skipped) {
    out.clear();
    size_t lineNo = 0;
    while (!text.empty()) {
        ++lineNo;
        const size_t end = text.find('\n');
        std::string_view line = trim(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
        if (line.empty())
            continue;
        Level level;
        if (line.substr(0, 2) == "//") {
            if (parseLine(trim(line.substr(2)), level)) {
                level.commentedOut = true;
                out.push_back(std::move(level));
            }
            continue;
        }
        if (!parseLine(line, level)) {
            const std::string why = "level.dat line " + std::to_string(lineNo) + " isn't \"name,players,title\"";
            if (!skipped)
                return Error::fail(why);
            skipped->push_back(why);
            continue;
        }
        out.push_back(std::move(level));
    }
    // A line commented out where the mission has a listed one too is the
    // older line (the release's "// J1,6,Defiant" over "J1,3,Into the
    // Arena"): only the listed one stands. (C9-C11 have only theirs.)
    out.erase(std::remove_if(out.begin(), out.end(),
                             [&](const Level &l) {
                                 return l.commentedOut && std::any_of(out.begin(), out.end(), [&](const Level &o) {
                                            return !o.commentedOut && sameName(o.shortName, l.shortName);
                                        });
                             }),
              out.end());
    return Error::success();
}

const Level *levelForMap(const std::vector<Level> &levels, std::string_view mapName) {
    std::string_view stem = mapName;
    if (const size_t slash = stem.find_last_of("/\\"); slash != std::string_view::npos)
        stem.remove_prefix(slash + 1);
    if (const size_t dot = stem.rfind('.'); dot != std::string_view::npos)
        stem = stem.substr(0, dot);
    for (bool commented : {false, true})
        for (const Level &l : levels)
            if (l.commentedOut == commented && sameName(l.shortName, stem))
                return &l;
    return nullptr;
}

namespace {

char upper(char c) {
    return char(std::toupper(static_cast<unsigned char>(c)));
}

bool isJoint(std::string_view shortName) {
    return shortName.size() > 1 && upper(shortName[0]) == 'J';
}

// The mission's number as two digits ("F1" -> "01"); empty if it has none.
std::string twoDigits(std::string_view shortName) {
    std::string_view digits = shortName.substr(std::min<size_t>(1, shortName.size()));
    if (digits.empty() || digits.size() > 2)
        return {};
    for (char c : digits)
        if (!std::isdigit(static_cast<unsigned char>(c)))
            return {};
    return digits.size() == 1 ? "0" + std::string(digits) : std::string(digits);
}

const char *sidePrefix(char side) {
    switch (upper(side)) {
    case 'F':
        return "fed";
    case 'K':
        return "klg";
    case 'R':
        return "rom";
    default:
        return nullptr;
    }
}

} // namespace

bool isCampaignFinale(std::string_view shortName) {
    // The game's campaign table ends every race's run at J9, "The Lost
    // Tribes" (after F14, K14 and R14): winning it plays the race's movie
    // (docs/engines/newworlds/formats/media.md#movies).
    return shortName == "J9";
}

std::string nextLevel(std::string_view shortName, char side) {
    // STNW.exe's table (0x659f60), by the side's alignment: the next level
    // for the Federation, the Klingons and the Romulans ("" none).
    struct Row {
        const char *level;
        const char *next[3];
    };
    static constexpr Row kFlow[] = {
        {"F1", {"F2", "", ""}},     {"K1", {"", "K2", ""}},
        {"R1", {"", "", "R2"}},     {"F2", {"F3", "", ""}},
        {"K2", {"", "J1", ""}},     {"R2", {"", "", "J1"}},
        {"F3", {"J1", "", ""}},     {"J1", {"J2", "J2", "J2"}},
        {"J2", {"J3", "J3", "J3"}}, {"J3", {"J4", "K7", "J4"}},
        {"K7", {"", "J4", ""}},     {"J4", {"F8", "K8", "R8"}},
        {"F8", {"J6", "", ""}},     {"K8", {"", "J6", ""}},
        {"R8", {"", "", "R9"}},     {"R9", {"", "", "J6"}},
        {"J6", {"J7", "J7", "J7"}}, {"J7", {"F12", "K12", "R12"}},
        {"F12", {"J8", "", ""}},    {"K12", {"", "J8", ""}},
        {"R12", {"", "", "J8"}},    {"J8", {"F14", "K14", "R14"}},
        {"F14", {"J9", "", ""}},    {"K14", {"", "J9", ""}},
        {"R14", {"", "", "J9"}},    {"Test", {"Test", "Test", "Test"}},
        {"E1", {"E1", "E1", "E1"}}, {"E2", {"E2", "E2", "E2"}},
        {"E3", {"E3", "E3", "E3"}}, {"C4", {"C5", "", ""}},
        {"C5", {"C6", "", ""}},     {"C6", {"C7", "", ""}},
        {"C7", {"C8", "", ""}},
    };
    const int alignment = side == 'F' ? 0 : side == 'K' ? 1 : side == 'R' ? 2 : -1;
    if (alignment < 0)
        return {};
    for (const Row &r : kFlow)
        if (sameName(shortName, r.level))
            return r.next[alignment];
    return {};
}

std::vector<char> missionSides(std::string_view shortName) {
    if (isJoint(shortName))
        return {'F', 'K', 'R'};
    // The bonus missions: C9 the Federation's, C10 the Klingons', C11 the
    // Romulans' (level.dat's titles say so).
    if (sameName(shortName, "C10"))
        return {'K'};
    if (sameName(shortName, "C11"))
        return {'R'};
    if (!shortName.empty() && (upper(shortName[0]) == 'K' || upper(shortName[0]) == 'R') &&
        !twoDigits(shortName).empty())
        return {upper(shortName[0])};
    return {'F'};
}

std::string missionTableName(std::string_view shortName, char side) {
    const std::string folder = "str/eng/miss/";
    if (sameName(shortName, "test"))
        return folder + "tst.stb";
    const std::string number = twoDigits(shortName);
    if (number.empty())
        return {};
    const char *prefix = sidePrefix(side);
    switch (upper(shortName[0])) {
    case 'F':
    case 'K':
    case 'R':
        prefix = sidePrefix(shortName[0]);
        return folder + prefix + number + ".stb";
    case 'J':
        return prefix ? folder + "jnt" + number + prefix + ".stb" : std::string();
    case 'C':
        return folder + "cvr03.stb";
    default:
        return {};
    }
}

std::vector<std::string> missionMapNames(std::string_view shortName) {
    std::string lower;
    for (char c : shortName)
        lower += char(std::tolower(static_cast<unsigned char>(c)));
    std::vector<std::string> names = {"map/" + lower + ".gmf"};
    if (lower.size() > 2 && lower.compare(lower.size() - 2, 2, "14") == 0)
        names.push_back("map/" + lower.substr(0, lower.size() - 2) + "12.gmf");
    // The training and bonus missions have no map of their own name; the
    // executable registers each mission with its map (docs/engines/newworlds/formats/exe-tables.md#missions):
    // the training missions on coverd3, C9 on demo1, C10 on coverd1, C11
    // on f1. The recordings' guesses follow as fallbacks (docs/engines/newworlds/research/play-c9.md, c10).
    if (lower == "c1" || (lower.size() == 2 && lower[0] == 'c' && lower[1] >= '4' && lower[1] <= '8'))
        names = {"map/coverd3.gmf"};
    else if (lower == "c9")
        names = {"map/demo1.gmf", "map/f3.gmf", "map/j3.gmf"};
    else if (lower == "c10")
        names = {"map/coverd1.gmf", "map/f2.gmf"};
    else if (lower == "c11")
        names = {"map/f1.gmf"};
    return names;
}

bool isMissionClip(std::string_view stem, std::string_view shortName, char side) {
    std::string prefix(shortName);
    if (isJoint(shortName))
        prefix += side;
    if (stem.size() < prefix.size() + 3 || stem.size() > prefix.size() + 4 ||
        !sameName(stem.substr(0, prefix.size()), prefix))
        return false;
    for (size_t i = prefix.size(); i < prefix.size() + 3; ++i)
        if (!std::isdigit(static_cast<unsigned char>(stem[i])))
            return false;
    return stem.size() == prefix.size() + 3 || std::isalpha(static_cast<unsigned char>(stem.back()));
}

std::string planetTheme(std::string_view archiveName) {
    static constexpr std::pair<const char *, const char *> kThemes[] = {
        {"alpwrld.cat", "AlpineStart"}, {"deswrld.cat", "DesertStart"}, {"icewrld.cat", "IceStart"},
        {"vlcwrld.cat", "LavaStart"},   {"redwrld.cat", "MarsStart"},   {"alnwrld.cat", "MountainStart"}};
    for (const auto &[archive, theme] : kThemes)
        if (sameName(archiveName, archive))
            return theme;
    return {};
}

std::vector<BriefingPage> briefingPages(const StringTable &table) {
    std::vector<BriefingPage> pages;
    for (const StringTable::String &s : table.strings()) {
        const size_t close = s.text.size() > 1 && s.text[0] == '~' ? s.text.find('~', 1) : std::string::npos;
        if (close != std::string::npos) {
            std::string heading = s.text.substr(1, close - 1);
            std::replace(heading.begin(), heading.end(), '\t', ' ');
            pages.push_back({std::move(heading), s.text.substr(close + 1), s.id});
            continue;
        }
        if (pages.empty() || !pages.back().heading.empty())
            pages.push_back({{}, {}, s.id});
        BriefingPage &page = pages.back();
        page.text += (page.text.empty() ? "" : "\n") + s.text;
    }
    return pages;
}

} // namespace reluva::newworlds
