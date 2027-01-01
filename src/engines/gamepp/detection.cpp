// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Star Wars: Force Commander
// (docs/engines/gamepp/systems/game-files.md).

#include "engines/gamepp/detection.h"

#include "common/fs.h"
#include "engines/gamepp/formats/rpk.h"

#include <algorithm>
#include <iterator>

namespace reluva::gamepp {

namespace {

// The speech is on the second CD alone and in every install, so needing it
// keeps the first CD, which has the rest, from being taken for an install.
// 1.1 is 1.0 with the update's program and its archive.
const std::vector<GameVariant> kVariants = {
    {kGameId,
     "Star Wars: Force Commander (English 1.1)",
     "en",
     "windows",
     {{kProgram, "e971e8f8d2d46dd830cbaf5d90467a74", 4943872},
      {kMainArchive, "f604893b36bd49e7bce880eee348ae96", 274353056},
      {kSpeechArchive, "0a648849afffcfd9085d4b9901e6fd67", 192701100},
      {kPatchArchive, "91a27fbf275b4a5f61189d203ba267aa", 11436847}}},
    {kGameId,
     "Star Wars: Force Commander (English 1.0)",
     "en",
     "windows",
     {{kProgram, "9b2a4331f62687dbf928753deba74367", 4943872},
      {kMainArchive, "f604893b36bd49e7bce880eee348ae96", 274353056},
      {kSpeechArchive, "0a648849afffcfd9085d4b9901e6fd67", 192701100}}},
};

// The same game by its files' names alone, for releases not in kVariants
// (other languages): used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Star Wars: Force Commander (unknown release)",
     "",
     "windows",
     {{kProgram, "", -1}, {kMainArchive, "", -1}, {kSpeechArchive, "", -1}}},
};

// The cut scenes on the second CD, all of the game's; the first has four of them.
constexpr const char *kMovies[] = {"cutscene01a", "cutscene01b", "cutscene02", "cutscene03", "cutscene04", "cutscene05",
                                   "cutscene06",  "cutscene07",  "cutscene08", "cutscene09", "cutscene10", "cutscene11",
                                   "cutscene12",  "cutscene13",  "cutscene14", "faraway",    "open_tm",    "ronin"};

// The main menu's music, for all of it: setup takes the folder or leaves it.
constexpr const char *kMenuMusic = "Resource/Music/1202 - MasterScreen.imu";

} // namespace

std::vector<DetectedGame> detectGame(const std::string &engineId, const FileLookup &files) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, files);
    return found.empty() ? detectFromTable(engineId, kFallback, files) : found;
}

std::string knownVersion(const std::filesystem::path &dir) {
    const std::vector<DetectedGame> found = detectFromTable("", kVariants, dir);
    if (found.empty())
        return {};
    return found.front().description.find("1.1") != std::string::npos ? "1.1" : "1.0";
}

std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir) {
    std::vector<FileCheck> checks = releaseChecks(kVariants, kFallback, kGameId, dir);
    for (const char *archive : {kMainArchive, kSpeechArchive})
        checks.push_back({archive, opensTest<RpkArchive>()});
    if (fs::findFile(dir, kPatchArchive))
        checks.push_back({kPatchArchive, opensTest<RpkArchive>()});
    return checks;
}

std::string missingMedia(const FileLookup &files) {
    const bool music = files(kMenuMusic).has_value();
    const bool movies = std::all_of(std::begin(kMovies), std::end(kMovies), [&](const char *name) {
        return files(std::string("Resource/Movies/") + name + ".znm").has_value();
    });
    return music ? (movies ? "" : "cut scenes") : (movies ? "music" : "music and cut scenes");
}

} // namespace reluva::gamepp
