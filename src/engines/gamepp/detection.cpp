// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Star Wars: Force Commander
// (docs/engines/gamepp/systems/game-files.md).

#include "engines/gamepp/detection.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <system_error>

namespace reluva::gamepp {

namespace {

constexpr const char *kProgram = "Resource/focom.exe";
constexpr const char *kMainArchive = "Resource/forcecommand/forcecommand.rpk";
constexpr const char *kSpeechArchive = "Resource/forcecommand/Voice Lines.rpk";

// The speech is on the second CD alone and in every install, so needing it
// keeps the first CD, which has the rest, from being taken for an install.
const std::vector<GameVariant> kVariants = {
    {kGameId,
     "Star Wars: Force Commander (English 1.0)",
     "en",
     "windows",
     {{kProgram, "9b2a4331f62687dbf928753deba74367", 4943872},
      {kMainArchive, "f604893b36bd49e7bce880eee348ae96", 274353056},
      {kSpeechArchive, "0a648849afffcfd9085d4b9901e6fd67", 192701100}}},
};

// The same game by its files' names alone, for releases not in kVariants
// (1.1, other languages): used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Star Wars: Force Commander (unknown release)",
     "",
     "windows",
     {{kProgram, "", -1}, {kMainArchive, "", -1}, {kSpeechArchive, "", -1}}},
};

// What an archive starts and ends with (docs/engines/gamepp/formats/rpk.md).
constexpr char kArchiveMark[16] = "Ronin PakFile\r\n";
constexpr uint64_t kArchiveHeader = sizeof(kArchiveMark) + 4;

// An archive by its two ends: its mark at both, and as long as its header
// says at least. One cut short, as by a bad copy, lacks the last.
std::string archiveProblem(const std::filesystem::path &file) {
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(file, ec);
    std::ifstream in(file, std::ios::binary);
    std::array<uint8_t, kArchiveHeader> head{};
    if (ec || !in.read(reinterpret_cast<char *>(head.data()), std::streamsize(head.size())))
        return "too short to be one of the game's archives";
    if (std::memcmp(head.data(), kArchiveMark, sizeof(kArchiveMark)) != 0)
        return "isn't one of the game's archives";
    const uint64_t files =
        uint64_t(head[16]) | uint64_t(head[17]) << 8 | uint64_t(head[18]) << 16 | uint64_t(head[19]) << 24;
    char tail[sizeof(kArchiveMark)] = {};
    if (size < kArchiveHeader + files + sizeof(tail) || !in.seekg(-std::streamoff(sizeof(tail)), std::ios::end) ||
        !in.read(tail, sizeof(tail)) || std::memcmp(tail, kArchiveMark, sizeof(tail)) != 0)
        return "is cut short";
    return {};
}

} // namespace

std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, dir);
    return found.empty() ? detectFromTable(engineId, kFallback, dir) : found;
}

bool knownRelease(const std::filesystem::path &dir) {
    return !detectFromTable("", kVariants, dir).empty();
}

std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir) {
    std::vector<FileCheck> checks = releaseChecks(kVariants, kFallback, kGameId, dir);
    for (const char *archive : {kMainArchive, kSpeechArchive})
        checks.push_back({archive, archiveProblem});
    return checks;
}

} // namespace reluva::gamepp
