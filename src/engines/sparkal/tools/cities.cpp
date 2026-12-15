// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Sparkal commands for SimCity 2000's cities
// (docs/engines/sparkal/games/streets/formats/sc2.md).

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/sparkal/formats/sc2.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using reluva::sparkal::kCityTiles;
using reluva::sparkal::Sc2City;

void printCity(const Sc2City &city) {
    std::printf("name: %s\n", city.name().c_str());
    for (const sparkal::Sc2Chunk &c : city.chunks())
        std::printf("  %s %6zu bytes\n", c.id.c_str(), c.data.size());
    int lo = 31;
    int hi = 0;
    int wet = 0;
    std::set<int> buildings;
    for (int r = 0; r < kCityTiles; r++)
        for (int c = 0; c < kCityTiles; c++) {
            lo = std::min(lo, city.altitude(r, c));
            hi = std::max(hi, city.altitude(r, c));
            wet += city.water(r, c);
            buildings.insert(city.building(r, c));
        }
    std::printf("altitude %d to %d; %d tiles of water; %zu kinds of building\n", lo, hi, wet, buildings.size());
    for (size_t i = 0; i < city.labels().size(); i++)
        if (!city.labels()[i].empty())
            std::printf("  label %3zu: %s\n", i, city.labels()[i].c_str());
}

// A city's chunks, labels and grids in brief; for a folder, each city in
// it in a line, and whether it reads.
int cmdCity(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool sparkal city <file.sc2 | folder>\n");
        return 2;
    }
    const std::filesystem::path path = argv[2];
    std::error_code ec;
    if (!std::filesystem::is_directory(path, ec)) {
        Sc2City city;
        if (Error e = city.open(path)) {
            std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
            return 1;
        }
        printCity(city);
        return 0;
    }
    std::vector<std::string> files;
    for (const std::string &rel : fs::listFiles(path))
        if (fs::toLower(std::filesystem::path(rel).extension().string()) == ".sc2")
            files.push_back(rel);
    int failed = 0;
    for (const std::string &rel : files) {
        Sc2City city;
        if (Error e = city.open(path / rel)) {
            std::printf("%-24s %s\n", rel.c_str(), e.message.c_str());
            failed++;
            continue;
        }
        const size_t used = size_t(
            std::count_if(city.labels().begin(), city.labels().end(), [](const std::string &l) { return !l.empty(); }));
        std::printf("%-24s %-24s %3zu labels\n", rel.c_str(), city.name().c_str(), used);
    }
    std::printf("%zu cities, %d not read\n", files.size(), failed);
    return failed ? 1 : 0;
}

const Commands kCommands("sparkal",
                         {
                             {"city", "<file.sc2 | folder>",
                              "a city's chunks, labels and grids in brief; for a folder, every city in it", cmdCity},
                         });

} // namespace
