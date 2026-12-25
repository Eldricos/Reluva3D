// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::paganitzu {

/** One of Paganitzu's three parts, each a game of its own with its own folder. */
struct Part {
    int number; ///< 1 to 3.
    const char *gameId;
    const char *name;
    const char *prefix; ///< Its files' name: "paga1" of paga1.007.
};

/** The part whose game id is `gameId`; null when none is. */
const Part *findPart(const std::string &gameId);

/** Reads the part's file with that extension (".007") in `dir`; false if it can't be. */
bool readPartFile(const Part &part, const std::filesystem::path &dir, const std::string &extension,
                  std::vector<uint8_t> &out);

/** A release known whole: every file the game reads, with its hash and size. */
struct Release {
    std::string version;
    GameVariant variant;
};

const std::vector<Release> &releases();

/** The parts in `dir`, in order; one whose files are no known release's is said to be unknown. */
std::vector<DetectedGame> detectGames(const std::string &engineId, const std::filesystem::path &dir);

/** The version of `gameId` in `dir`; empty when it's no known release. */
std::string installedVersion(const std::string &gameId, const std::filesystem::path &dir);

/** Checks every file of `gameId`: whole for a known release, else that it's there and reads. */
Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir);

} // namespace reluva::paganitzu
