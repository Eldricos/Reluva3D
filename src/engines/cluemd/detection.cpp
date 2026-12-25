// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/detection.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/verify.h"
#include "engines/cluemd/formats/pictures.h"
#include "engines/cluemd/formats/program_data.h"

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

// Another release's files are read as the game would.
///@{
template<Display Shown>
Error testProgram(const std::vector<uint8_t> &bytes) {
    ProgramData program;
    return readProgramData(bytes, Shown, program);
}

template<Display Shown>
Error testScreen(const std::vector<uint8_t> &bytes) {
    Surface screen;
    return readScreen(bytes, Shown, screen);
}

template<Error (*Read)(const std::vector<uint8_t> &, Display, std::vector<Surface> &), Display Shown>
Error testPictures(const std::vector<uint8_t> &bytes) {
    std::vector<Surface> pictures;
    return Read(bytes, Shown, pictures);
}

Error testFont(const std::vector<uint8_t> &bytes) {
    std::vector<Surface> letters;
    return readFont(bytes, letters);
}
///@}

struct GameFile {
    const char *name;
    const char *md5; // of the whole file, in the known release
    uint64_t size;   // in the known release
    Error (*test)(const std::vector<uint8_t> &bytes);
};

constexpr GameFile kFiles[] = {
    {kProgram, "0a7845d0f6edd72c4225b6da60808ecc", 76532, testProgram<Display::kEga>},
    {"TITLE.EGA", "8dcbee0fb85b814589bf9c8580fd3e97", 14299, testScreen<Display::kEga>},
    {"ALIVE.EGA", "1127fed6a10552fd9455dd496fa9e2c3", 17978, testScreen<Display::kEga>},
    {"DEAD.EGA", "e12ec6b4a9481d877c9d5309a953b789", 18346, testScreen<Display::kEga>},
    {kBoard, "a63f1ecba3dbcb91db2242fe87783584", 20202, testScreen<Display::kEga>},
    {"CARDS.EGA", "b3ea93dbabc7f9777fb9c5bd793b8524", 34720, testPictures<readCards, Display::kEga>},
    {"SPRITES.EGA", "411dff45e819c2bca5852d6373f66e5d", 46592, testPictures<readFigures, Display::kEga>},
    {"CHARSET", "6320dfc527c3f86cefd4a170265e31e8", 1016, testFont},
    {kCgaProgram, "a3e7b85622d6395c5f5bcad3d29b76c2", 72056, testProgram<Display::kCga>},
    {"TITLE.CGA", "dc95be7b855603ff92a5490b36a95e0a", 16000, testScreen<Display::kCga>},
    {"ALIVE.CGA", "9e90e781e79a9242dc550e535ef28bc3", 16000, testScreen<Display::kCga>},
    {"DEAD.CGA", "5f7e3bde2cf4887326ba78ff77b4f592", 16000, testScreen<Display::kCga>},
    {"BOARD.CGA", "4cf48d2b2718f027dcd62d6150fba645", 16000, testScreen<Display::kCga>},
    {"CARDS.CGA", "39c75ba87e9446cb5e33866fd4a5d10b", 17360, testPictures<readCards, Display::kCga>},
    {"SPRITES.CGA", "e14f4c1cdcfc851b99a159c14cc417fa", 46592, testPictures<readFigures, Display::kCga>},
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

std::string testUnknown(const GameFile &file, const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes))
        return "can't be read";
    return file.test(bytes).message;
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
                              return known ? testKnown(file, path) : testUnknown(file, path);
                          }});
    return verifyFiles(dir, checks);
}

} // namespace reluva::cluemd
