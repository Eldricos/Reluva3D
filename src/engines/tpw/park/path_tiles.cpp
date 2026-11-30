// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Each texture's sides and notches as the game lays it unturned, by the
// prebuilt park's save: docs/engines/tpw/games/simcoaster/systems/paths.md.

#include "engines/tpw/park/path_tiles.h"

#include <array>
#include <sstream>

namespace reluva::tpw {

namespace {

constexpr uint8_t kSides = kPathN | kPathE | kPathS | kPathW;

// A texture's sides its path runs out of, and its corners notched with
// grass, by its number in the table; 16 to 18 and 21 aren't path's.
struct Pattern {
    bool path;
    uint8_t sides;
    uint8_t notches;
};
constexpr std::array<Pattern, 22> kPatterns{{
    {true, 0, 0},                                          // 0 squ1
    {true, kPathS, 0},                                     // 1 end1
    {true, kPathN | kPathS, 0},                            // 2 str1
    {true, kPathE | kPathS, kPathSE},                      // 3 cnr2
    {true, kPathN | kPathE | kPathS, kPathNE | kPathSE},   // 4 tju1
    {true, kSides, kPathNW | kPathNE | kPathSE | kPathSW}, // 5 xrd1
    {true, kSides, kPathNW | kPathNE},                     // 6 tju2
    {true, kPathN | kPathE | kPathS, kPathNE},             // 7 tju3
    {true, kSides, kPathSW | kPathSE | kPathNE},           // 8 xrd2
    {true, kPathE | kPathS, 0},                            // 9 cnr1
    {true, kPathN | kPathE | kPathS, 0},                   // 10 edg1
    {true, kSides, kPathNW},                               // 11 icn1
    {true, kSides, kPathSE | kPathNW},                     // 12 icn2
    {true, kSides, 0},                                     // 13 ctr1
    {false, 0, 0},                                         // 14 ctr1 again, "a dummy texture"
    {true, kPathN | kPathW | kPathS, kPathNW},             // 15 tju4
    {false, 0, 0},                                         // 16 baseblue
    {false, 0, 0},                                         // 17 grnarrow
    {false, 0, 0},                                         // 18 redarrow
    {true, kPathN | kPathS, 0},                            // 19 str2
    {true, kPathN | kPathE | kPathS, 0},                   // 20 edg2
    {false, 0, 0},                                         // 21 dark
}};

// Turned a quarter clockwise: north to east and on round; the corners too.
uint8_t turned(uint8_t bits) {
    const uint8_t sides = bits & kSides;
    const uint8_t corners = bits >> 4;
    return uint8_t((((sides << 1) | (sides >> 3)) & kSides) | ((((corners << 1) | (corners >> 3)) & 0xF) << 4));
}

} // namespace

// Sections by a name alone on its line; '#' starts a comment.
std::vector<std::string> readPathTextures(const std::string &table) {
    std::vector<std::string> names;
    std::istringstream lines(table);
    std::string line;
    bool inPaths = false;
    while (std::getline(lines, line)) {
        if (const size_t hash = line.find('#'); hash != std::string::npos)
            line.erase(hash);
        std::istringstream words(line);
        std::string first;
        std::string second;
        if (!(words >> first))
            continue;
        if (!(words >> second)) {
            inPaths = first == "PathTex";
            continue;
        }
        if (!inPaths || first.find_first_not_of("0123456789") != std::string::npos)
            continue;
        const size_t number = std::stoul(first);
        if (const size_t dot = second.rfind('.'); dot != std::string::npos)
            second.erase(dot);
        if (names.size() <= number)
            names.resize(number + 1);
        names[number] = second;
    }
    return names;
}

bool isPathTile(size_t texture) {
    return texture < kPatterns.size() && kPatterns[texture].path;
}

namespace {

// Every texture and turn that fits.
std::vector<PathTile> fitting(uint8_t neighbours) {
    const uint8_t sides = neighbours & kSides;
    uint8_t notches = 0;
    const std::array<std::array<uint8_t, 3>, 4> corners{{
        {kPathNE, kPathN, kPathE},
        {kPathSE, kPathS, kPathE},
        {kPathSW, kPathS, kPathW},
        {kPathNW, kPathN, kPathW},
    }};
    for (const auto &[corner, a, b] : corners)
        if ((sides & a) && (sides & b) && !(neighbours & corner))
            notches |= corner;
    std::vector<PathTile> fits;
    for (size_t t = 0; t < kPatterns.size(); ++t) {
        if (!kPatterns[t].path)
            continue;
        uint8_t s = kPatterns[t].sides;
        uint8_t n = kPatterns[t].notches;
        for (int turns = 0; turns < 4; ++turns) {
            if (s == sides && n == notches)
                fits.push_back({t, turns});
            s = turned(s);
            n = turned(n);
        }
    }
    return fits;
}

} // namespace

// A texture whose turns all fit (the square, the crossroads) is taken
// unturned.
PathTile pathTileFor(uint8_t neighbours, uint32_t roll) {
    std::vector<PathTile> fits;
    for (const PathTile &f : fitting(neighbours))
        if (fits.empty() || fits.back().texture != f.texture)
            fits.push_back(f);
    return fits.empty() ? PathTile{} : fits[roll % fits.size()];
}

bool pathTileFits(uint8_t neighbours, const PathTile &tile) {
    for (const PathTile &f : fitting(neighbours))
        if (f.texture == tile.texture && f.turns == tile.turns)
            return true;
    return false;
}

} // namespace reluva::tpw
