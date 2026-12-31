// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/detection.h"

#include "common/fs.h"

#include <algorithm>
#include <iterator>

namespace reluva::lithtech {

const std::vector<GameVariant> &variants() {
    // Every LithTech game may have a Lithtech.exe and a Game.rez; an
    // archive's start holds when it was made, so it tells the release.
    static const std::vector<GameVariant> kVariants = {
        {"mj2",
         "Mysterious Journey II (English, 1.01)",
         "en",
         "windows",
         {{"Lithtech.exe", "7de058f4ddccd4ee9dce8912acf68733", 1892352},
          {"Game.rez", "70e0128a9a6312fb9b8a0bd6b4c17d77", 896853540},
          {"Lang.rez", "3b91b7ca4439cc1197d03849673cf332", 358275275},
          {"Worlds.rez", "c92f9e8488617f67883ea6a0f268166a", 1275241904}}},
    };
    return kVariants;
}

std::vector<DetectedGame> detectGames(const std::string &engineId, const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, variants(), dir);
    // MJ2.exe only starts Lithtech.exe, but no other game has one.
    const char *const files[] = {"MJ2.exe", "Lithtech.exe", "Game.rez", "Worlds.rez"};
    if (found.empty() && std::all_of(std::begin(files), std::end(files),
                                     [&](const char *file) { return fs::findFile(dir, file).has_value(); }))
        found.push_back({engineId, "mj2", "Mysterious Journey II (unknown release)", "", "windows"});
    return found;
}

} // namespace reluva::lithtech
