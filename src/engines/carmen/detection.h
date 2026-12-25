// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "engines/carmen/formats/program.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::carmen {

constexpr const char *kGameId = "carmentime";
constexpr const char *kTitle = "Where in Time is Carmen Sandiego?";
constexpr const char *kProgram = "CARMEN.EXE";

/** A file the game comes with, by its name, size and MD5s. */
struct ReleaseFile {
    std::string name;
    int64_t size = 0;
    std::string startMd5; // of the start, as detection takes it (kDetectionHashBytes)
    std::string md5;      // of it all
};

/** One release of the game: the files it's known by, all of which it needs, and where its program holds its data. */
struct Release {
    std::string version;
    std::string language; // "en"
    std::vector<ReleaseFile> files;
    ProgramLayout program;
};

/** The releases Reluva knows. */
const std::vector<Release> &releases();

/** The release in `dir` whose every file is there, or null. */
const Release *findRelease(const std::vector<Release> &releases, const std::filesystem::path &dir);

/** The game found in `dir`, if it's one of the releases. */
std::vector<DetectedGame> detectIn(const std::vector<Release> &releases, const std::filesystem::path &dir);

/**
 * Checks that every file of the release that `dir` comes closest to is
 * there and whole, to its last byte. Names each that isn't.
 */
Error verify(const std::vector<Release> &releases, const std::filesystem::path &dir);

} // namespace reluva::carmen
