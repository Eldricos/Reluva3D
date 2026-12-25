// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising the engine's games, and checking their files.

#include "engines/agi/detection.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/verify.h"
#include "engines/agi/formats/logic.h"
#include "engines/agi/formats/resources.h"

#include <algorithm>
#include <map>
#include <span>

namespace reluva::agi {

namespace {

// What Mixed-Up Mother Goose calls itself, for its saved games' names: its
// first script's first message, which that script gives the interpreter.
constexpr const char *kMotherGooseName = "MG";

// The interpreter's own files aren't among them: Reluva doesn't use them.
std::vector<GameVariant> variants() {
    GameVariant motherGoose{kMotherGooseId, "Mixed-Up Mother Goose (English, DOS, AGI 2.915)", "en", "dos", {}};
    for (const ReleaseFile &file : motherGooseFiles())
        motherGoose.files.push_back({file.name, file.startMD5, file.size});
    return {motherGoose};
}

bool callsItselfMotherGoose(const std::filesystem::path &dir) {
    Resources resources;
    std::span<const uint8_t> bytes;
    Logic logic;
    if (resources.open(dir) || resources.find(ResourceType::kLogic, 0, bytes) || parseLogic(bytes, logic))
        return false;
    return !logic.messages.empty() && logic.messages[0] == kMotherGooseName;
}

bool isTheReleases(const ReleaseFile &file, const std::filesystem::path &dir) {
    const auto path = fs::findFile(dir, file.name);
    return path && fs::md5File(*path, 0) == file.md5;
}

// Each place in a volume that the directories in `dir` name, with what's there.
std::map<int, std::vector<std::pair<ResourceType, ResourcePlace>>> placesByVolume(const std::filesystem::path &dir) {
    std::map<int, std::vector<std::pair<ResourceType, ResourcePlace>>> found;
    for (const ResourceType type : kResourceTypes) {
        std::vector<uint8_t> directory;
        const auto path = fs::findFile(dir, directoryName(type));
        if (!path || !readFile(*path, directory))
            continue;
        for (const ResourcePlace &place : parseDirectory(directory))
            found[place.volume].emplace_back(type, place);
    }
    return found;
}

FileTest volumeTest(std::vector<std::pair<ResourceType, ResourcePlace>> places) {
    return [places = std::move(places)](const std::filesystem::path &file) -> std::string {
        std::vector<uint8_t> volume;
        if (!readFile(file, volume))
            return "can't be read";
        for (const auto &[type, place] : places) {
            std::span<const uint8_t> resource;
            if (const Error err = findResource(volume, place, resource))
                return std::string(resourceTypeName(type)) + " " + std::to_string(place.number) + " " + err.message;
        }
        return {};
    };
}

} // namespace

const std::vector<ReleaseFile> &motherGooseFiles() {
    static const std::vector<ReleaseFile> kFiles = {
        {"logdir", 606, "e524655abf9b96a3b179ffcd1d0f79af", "e524655abf9b96a3b179ffcd1d0f79af"},
        {"picdir", 603, "53811d8c315c37d79edc4fa3e92a76f3", "53811d8c315c37d79edc4fa3e92a76f3"},
        {"viewdir", 603, "4d04f8e065f1d4974d717df6bc28cb6f", "4d04f8e065f1d4974d717df6bc28cb6f"},
        {"snddir", 198, "ead21b3422a366903ef11ccc63f9df30", "ead21b3422a366903ef11ccc63f9df30"},
        {"vol.0", 34929, "24afc76b9134fe29b3dacfdf3aa118ef", "6d01f4da718e0fd1906097768f80cea6"},
        {"vol.1", 47397, "5c258217e02b837fad1df6b6c044596c", "ff6f42a7861bb00d645e367190f43db6"},
        {"vol.2", 317869, "6807b87923f595c46ab4c2b626b07cd5", "0d619d450a90fbc085878d6f680cd151"},
        {"object", 8, "79f88f36a3c37f8241ca31b4bccb3ccc", "79f88f36a3c37f8241ca31b4bccb3ccc"},
        {"words.tok", 235, "17b9f2c7ea19173d0df7802c8b6ea9c8", "17b9f2c7ea19173d0df7802c8b6ea9c8"},
    };
    return kFiles;
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, variants(), dir);
    if (found.empty() && callsItselfMotherGoose(dir)) {
        // The game's files don't tell which computer they're for; the DOS interpreter's own do.
        const char *platform = fs::findFile(dir, "agidata.ovl") ? "dos" : "";
        found.push_back({engineId, kMotherGooseId, "Mixed-Up Mother Goose (unknown release)", "", platform});
    }
    return found;
}

Error verifyGame(const std::vector<ReleaseFile> &release, const std::filesystem::path &dir) {
    const auto matching = std::ranges::count_if(release, [&](const ReleaseFile &f) { return isTheReleases(f, dir); });
    const bool listed = size_t(matching) * 2 > release.size();

    std::vector<FileCheck> checks;
    if (listed) {
        for (const ReleaseFile &file : release)
            checks.push_back({file.name, [md5 = file.md5](const std::filesystem::path &path) -> std::string {
                                  return fs::md5File(path, 0) == md5 ? "" : "isn't as the game's disks have it";
                              }});
        return verifyFiles(dir, checks);
    }
    for (const ResourceType type : kResourceTypes)
        checks.push_back({directoryName(type), {}});
    checks.push_back({"object", {}});
    checks.push_back({"words.tok", {}});
    for (auto &[volume, places] : placesByVolume(dir))
        checks.push_back({volumeName(volume), volumeTest(std::move(places))});
    return verifyFiles(dir, checks);
}

} // namespace reluva::agi
