// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/detection.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/verify.h"

#include <cstdint>
#include <system_error>
#include <vector>

namespace reluva::cluemd {

namespace {

constexpr const char *kEngineId = "cluemd";
constexpr const char *kBoard = "BOARD.EGA";

// Known by the program alone, so that a copy with a damaged picture is still
// this release, and Verify Game Files can say which picture it is.
const std::vector<GameVariant> kVariants = {
    {kGameId,
     "Clue: Master Detective (English)",
     "en",
     "dos",
     {{kProgram, "107f2c9268d5b45244c058d1a76d6804", 76532}, {kBoard, "", -1}}},
};

// Releases not listed yet, by their files alone; used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kGameId, "Clue: Master Detective (unknown release)", "", "dos", {{kProgram, "", -1}, {kBoard, "", -1}}},
};

struct GameFile {
    const char *name;
    const char *md5; // of the whole file, in the known release
    uint64_t size;   // in the known release
    uint64_t least;  // bytes the game can't do without, in any release
};

// The screens are compressed, so their size says nothing of another release's.
constexpr GameFile kFiles[] = {
    {kProgram, "0a7845d0f6edd72c4225b6da60808ecc", 76532, 0},
    {"TITLE.EGA", "8dcbee0fb85b814589bf9c8580fd3e97", 14299, 1},
    {"ALIVE.EGA", "1127fed6a10552fd9455dd496fa9e2c3", 17978, 1},
    {"DEAD.EGA", "e12ec6b4a9481d877c9d5309a953b789", 18346, 1},
    {kBoard, "a63f1ecba3dbcb91db2242fe87783584", 20202, 1},
    {"CARDS.EGA", "b3ea93dbabc7f9777fb9c5bd793b8524", 34720, 34720},   // read whole (0152:1f24)
    {"SPRITES.EGA", "411dff45e819c2bca5852d6373f66e5d", 46592, 46592}, // read whole (0152:16ab)
    {"CHARSET", "6320dfc527c3f86cefd4a170265e31e8", 1016, 1016},       // the game asks for 1,024 (0ca8:149b)
};

std::string testKnown(const GameFile &file, const std::filesystem::path &path) {
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(path, ec);
    if (ec)
        return "can't be read";
    if (size != file.size)
        return std::to_string(size) + " bytes, not " + std::to_string(file.size);
    return fs::md5File(path, 0) == file.md5 ? std::string() : "its contents aren't the game's";
}

std::string testLength(const GameFile &file, const std::filesystem::path &path) {
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(path, ec);
    if (ec)
        return "can't be read";
    if (size < file.least)
        return std::to_string(size) + " bytes, fewer than the " + std::to_string(file.least) + " the game needs";
    return {};
}

// A DOS program as long as its header says: the bytes in the last of its
// 512-byte pages (0 for a whole one) at 2, and how many pages at 4.
std::string testProgram(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes))
        return "can't be read";
    if (bytes.size() < 28 || bytes[0] != 'M' || bytes[1] != 'Z')
        return "isn't a DOS program";
    const size_t last = bytes[2] | bytes[3] << 8;
    const size_t pages = bytes[4] | bytes[5] << 8;
    if (pages == 0 || bytes.size() < pages * 512 - (last ? 512 - last % 512 : 0))
        return "is cut short";
    return {};
}

} // namespace

bool isKnownRelease(const std::filesystem::path &dir) {
    return !detectFromTable(kEngineId, kVariants, dir).empty();
}

std::vector<DetectedGame> detectGame(const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(kEngineId, kVariants, dir);
    return found.empty() ? detectFromTable(kEngineId, kFallback, dir) : found;
}

Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) {
    if (gameId != kGameId)
        return Error::fail("No game of this engine has the id '" + gameId + "'");
    const bool known = isKnownRelease(dir);
    std::vector<FileCheck> checks;
    for (const GameFile &file : kFiles)
        checks.push_back({file.name, [&file, known](const std::filesystem::path &path) {
                              if (known)
                                  return testKnown(file, path);
                              return file.name == std::string(kProgram) ? testProgram(path) : testLength(file, path);
                          }});
    return verifyFiles(dir, checks);
}

} // namespace reluva::cluemd
