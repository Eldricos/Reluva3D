// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Finding SimFarm, importing it and checking its files
// (docs/engines/simfarm/systems/game-files.md).

#include "engines/simfarm/detection.h"

#include "audio/midi_file.h"
#include "audio/wav.h"
#include "common/bytes.h"
#include "common/fs.h"
#include "common/iso9660.h"
#include "common/ne.h"
#include "common/stream.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace reluva::simfarm {

namespace {

constexpr const char *kEngineId = "simfarm";
constexpr const char *kArchive = "MEGADATA.EEA";
constexpr const char *kArchiveIndex = "MEGADATA.IDX";
constexpr const char *kCdFolder = "SIMFARM"; // where the CD has the game, unpacked
constexpr const char *kCdManual = "SIMFARM.MVB";

const std::vector<GameVariant> kVariants = {
    {kGameId,
     "SimFarm (1.0c)",
     "en",
     "windows",
     {{kProgram, "0e6bae940e65644520a8aabbd66c2ca5", 2039872},
      {kArchive, "ca446e10edeab5d8ae0f7f20b68b27c3", 388200},
      {kArchiveIndex, "855fdf058778baac1089510b1ef2b21f", 1340}}},
};

// Releases not listed yet, by their files alone; used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "SimFarm (unknown release)",
     "",
     "windows",
     {{kProgram, "", -1}, {kArchive, "", -1}, {kArchiveIndex, "", -1}}},
};

// The files an install has once each, beside the ones above.
constexpr std::array kOtherFiles = {"SCHEDUAL.HIS", "WSIMFARM.HLP"};
constexpr const char *kReadme = "README.WRI";

constexpr int kScenarios = 8;
constexpr uint64_t kScenarioSize = 139072; // in 1.0c
constexpr uint64_t kCropSize = 5890;
constexpr std::array kCrops = {"ALMONDS",  "APPLES",   "BARLEY",  "CARROTS", "CORN",     "COTTON",
                               "GLADIOLU", "GRAPES",   "LETTUCE", "OATS",    "ONIONS",   "ORANGES",
                               "PEANUTS",  "POTATOES", "RICE",    "SORGHUM", "SOYBEANS", "STRAWBER",
                               "SUGAR",    "SUNFLOWE", "SWEET",   "TOBACCO", "TOMATOES", "WHEAT"};
constexpr std::array kEffects = {"BIRD1",    "BIRD2",    "BOOS",     "BULLDOZE", "CHEERS", "CLICK", "COMPBEEP",
                                 "COW1",     "COW2",     "EXPLODE2", "FLOOD2",   "HORSE1", "PIG",   "PLANE",
                                 "PLOPITEM", "PLOPTOOL", "ROOSTER",  "SHEEP1",   "SHEEP2", "SMACK", "SWARM",
                                 "THUNDER",  "TORNADO2", "UHOH",     "WIND"};
constexpr std::array kSongs = {"ALIEN", "AMAIN", "CARNIVAL", "COWMAN", "DFARM", "FFARM", "GENFARM", "RODEO"};

std::vector<DetectedGame> detectIn(const FileLookup &files) {
    std::vector<DetectedGame> found = detectFromTable(kEngineId, kVariants, files);
    return found.empty() ? detectFromTable(kEngineId, kFallback, files) : found;
}

// Whether a file is the game's own, by its path in the game's folder: those
// the program reads, the crops and saved games a player has added, and what
// there is to read. The CD's folder also has the manual's viewer and locked
// pictures, its registration and two DOS tools, which aren't.
bool isTheGames(const std::string &relative) {
    const std::string name = text::toUpper(fs::withoutIsoVersion(relative));
    for (const char *ending : {".CRP", ".SSM", ".SFM", ".WAV", ".MID"})
        if (name.ends_with(ending))
            return true;
    return name == kProgram || name == kArchive || name == kArchiveIndex || name == kReadme || name == kCdManual ||
           std::ranges::find(kOtherFiles, std::string_view(name)) != kOtherFiles.end();
}

// `found` as the plan for the game in the folder that `files` looks in.
ImportPlan planFor(DetectedGame found, const FileLookup &files) {
    ImportPlan plan;
    plan.game = std::move(found);
    plan.addPatchLabel.clear();
    plan.addFolderLabel.clear();
    if (files(kCdManual))
        plan.notes = {"The whole game, from its CD.",
                      "The CD's User's Manual comes with it, without most of its pictures: only "
                      "its own viewer can open those."};
    else
        plan.notes = {"The installed game, with any crops and saved games added to it."};
    return plan;
}

FileTest sizeTest(uint64_t size) {
    return [size](const std::filesystem::path &file) -> std::string {
        std::error_code ec;
        const uint64_t actual = std::filesystem::file_size(file, ec);
        if (ec)
            return "can't be read";
        return actual == size ? "" : "is " + std::to_string(actual) + " bytes, not " + std::to_string(size);
    };
}

std::string testProgram(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    NeImage image;
    if (!readFile(file, bytes) || parseNe(bytes, image))
        return "isn't a Windows 3.1 program";
    // Resources past the end are left out as it's read, so only its code and data tell.
    return std::ranges::all_of(image.segments,
                               [&](const NeImage::Segment &s) { return uint64_t(s.offset) + s.size <= bytes.size(); })
               ? ""
               : "is cut short";
}

// The index's last entry is where the archive ends (docs/engines/simfarm/formats/megadata.md).
std::string testArchiveIndex(const std::filesystem::path &file) {
    constexpr size_t kEntrySize = 20;
    std::vector<uint8_t> bytes;
    if (!readFile(file, bytes) || bytes.empty() || bytes.size() % kEntrySize)
        return "isn't the archive's index";
    const auto archive = fs::findFile(file.parent_path(), kArchive);
    std::error_code ec;
    if (archive && readLE32(&bytes[bytes.size() - 4]) != std::filesystem::file_size(*archive, ec))
        return std::string("doesn't match ") + kArchive;
    return {};
}

std::string testEffect(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    audio::Sound sound;
    if (!readFile(file, bytes) || audio::decodeWav(bytes, sound))
        return "isn't a sound";
    // Six of the game's have more after the length they give, but none less.
    return readLE32(&bytes[4]) + uint64_t(8) > bytes.size() ? "is cut short" : "";
}

std::string testSong(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    audio::MidiFile song;
    return !readFile(file, bytes) || audio::readMidi(bytes, song) ? "isn't a MIDI file, or is damaged" : "";
}

} // namespace

std::vector<DetectedGame> detectGame(const std::filesystem::path &dir) {
    return detectIn(folderLookup(dir));
}

bool isKnownRelease(const std::filesystem::path &dir) {
    return !detectFromTable(kEngineId, kVariants, dir).empty();
}

std::vector<ImportPlan> planImport(const std::filesystem::path &source) {
    std::vector<std::filesystem::path> folders = {source};
    if (const auto onCd = fs::findDirectory(source, kCdFolder))
        folders.push_back(*onCd);
    for (const std::filesystem::path &folder : folders) {
        const FileLookup files = folderLookup(folder);
        if (std::vector<DetectedGame> found = detectIn(files); !found.empty()) {
            ImportPlan plan = planFor(std::move(found[0]), files);
            addFolderToImport(plan, folder, {}, {}, isTheGames);
            return {std::move(plan)};
        }
    }
    for (const std::filesystem::path &file : discImagesIn(source)) {
        const auto image = std::make_shared<IsoImage>();
        if (image->openFile(file))
            continue;
        const FileLookup files = discLookup(image, kCdFolder);
        if (std::vector<DetectedGame> found = detectIn(files); !found.empty()) {
            ImportPlan plan = planFor(std::move(found[0]), files);
            addDiscFolderToImport(plan, *image, kCdFolder, {}, isTheGames);
            return {std::move(plan)};
        }
    }
    return {};
}

std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir) {
    std::vector<FileCheck> checks = releaseChecks(kVariants, kFallback, kGameId, dir);
    // Another release's files are known by their names only: what they are is checked instead.
    for (FileCheck &check : checks) {
        if (check.test)
            continue;
        if (check.name == kProgram)
            check.test = testProgram;
        else if (check.name == kArchiveIndex)
            check.test = testArchiveIndex;
    }
    for (const char *name : kOtherFiles)
        checks.push_back({name, {}});
    const FileTest scenario = isKnownRelease(dir) ? sizeTest(kScenarioSize) : FileTest();
    for (int i = 0; i < kScenarios; ++i)
        checks.push_back({"SCEN" + std::to_string(i) + ".SSM", scenario});
    for (const char *name : kCrops)
        checks.push_back({std::string("CROPS/") + name + ".CRP", sizeTest(kCropSize)});
    for (const char *name : kEffects)
        checks.push_back({std::string("SOUND/") + name + ".WAV", testEffect});
    for (const char *name : kSongs)
        checks.push_back({std::string("SOUND/") + name + ".MID", testSong});
    return checks;
}

} // namespace reluva::simfarm
