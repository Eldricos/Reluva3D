// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Star Trek: Legacy, and importing it from an installed folder
// (docs/engines/stlegacy/systems/game-files.md).

#include "engines/stlegacy/detection.h"

#include "common/fs.h"
#include "common/iso9660.h"

#include <algorithm>
#include <system_error>

namespace reluva::stlegacy {

namespace {

const char *const kName = "Star Trek: Legacy";
const char *const kProgram = "Legacy.exe";
const char *const kNetwork = "NetworkManager.dll";
const char *const kDatabase = "db.pak";
// The setup's EnglishOnly component's one file: what tells the English edition.
const char *const kEnglish = "I AM AN ENGLISH FILE.txt";
// Microsoft's DirectX setup, which the game's setup runs once it has copied the game.
const char *const kDirectX = "DirectX";
// The DVD's Windows Installer database and the first of its two cabinets.
const char *const kDvdDatabase = "Star Trek Legacy.msi";
const char *const kDvdCabinet = "Data1.cab";

/** A release, and the version the launcher shows for it. */
struct Release {
    const char *version;
    GameVariant variant;
};

// The patches replace the program, and 1.2 the network library too; none
// changes db.pak. 1.1's and 1.2's programs have one size, so their hashes
// tell them apart. The version resource is 43.0.0.0 in all three.
const std::vector<Release> kReleases = {
    {"1.0",
     {kGameId,
      "Star Trek: Legacy (English 1.0)",
      "en",
      "windows",
      {{kProgram, "ba69137eba0564162f2423c8f58da575", 3592192},
       {kNetwork, "c18b1c707dee93163cd975c7b3e1e829", 335872},
       {kDatabase, "4cdad12df4644099dd6f3957e2ed3e66", 2586851},
       {kEnglish, "ff6da2a496bc0d5566098c06ea6929dd", 44}}}},
    {"1.1",
     {kGameId,
      "Star Trek: Legacy (English 1.1)",
      "en",
      "windows",
      {{kProgram, "b2dfae81f32f005ebdd31ec389fc3116", 3584000},
       {kNetwork, "c18b1c707dee93163cd975c7b3e1e829", 335872},
       {kDatabase, "4cdad12df4644099dd6f3957e2ed3e66", 2586851},
       {kEnglish, "ff6da2a496bc0d5566098c06ea6929dd", 44}}}},
    {"1.2",
     {kGameId,
      "Star Trek: Legacy (English 1.2)",
      "en",
      "windows",
      {{kProgram, "eb87e13e6fcba4f018afdad77a9f45d8", 3584000},
       {kNetwork, "b898dab051d2dd289cf9246946159c0a", 278528},
       {kDatabase, "4cdad12df4644099dd6f3957e2ed3e66", 2586851},
       {kEnglish, "ff6da2a496bc0d5566098c06ea6929dd", 44}}}},
};

// The same game by its files' names alone, for releases not in kReleases
// (the German edition, Direct2Drive's download, a changed file): used only
// when none of those matches, so that a known release is never offered twice.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Star Trek: Legacy (unknown release)",
     "",
     "windows",
     {{kProgram, "", -1}, {kNetwork, "", -1}, {kDatabase, "", -1}}},
};

// By Joliet's names where the image has them: "Star Trek Legacy.msi" isn't a
// legal ISO 9660 name, so a conforming disc's primary volume has another.
bool isDvdImage(const std::filesystem::path &image) {
    IsoImage disc;
    return !disc.openFile(image, IsoImage::Names::kLong) && disc.find(kDvdDatabase) && disc.find(kDvdCabinet);
}

// The DVD by its names, in any case: as a drive, a copy of its files, or a folder holding its image.
bool isDvd(const std::filesystem::path &source) {
    if (fs::findFile(source, kDvdDatabase) && fs::findFile(source, kDvdCabinet))
        return true;
    const std::vector<std::filesystem::path> images = discImagesIn(source);
    return std::any_of(images.begin(), images.end(), isDvdImage);
}

// The installed game in `install`, found there as `game`, as the whole of `plan`.
void planInstall(ImportPlan &plan, const DetectedGame &game, const std::filesystem::path &install) {
    plan.game = game;
    plan.files.clear();
    addFolderToImport(plan, install, {}, {kDirectX});
    // Said whether or not the folder has one, so that a copy Reluva made
    // gets the same plan as the install it came from.
    plan.notes = {"The installed game's folder, copied whole but for a DirectX folder, if there is one: Microsoft's "
                  "DirectX setup, which the game's own setup runs. Reluva stands in for DirectX, so the game doesn't "
                  "need it."};
    if (game.description == kFallback.front().description)
        plan.notes.push_back("Its files aren't those of a release Reluva knows (English 1.0, 1.1 or 1.2, told by "
                             "Legacy.exe, NetworkManager.dll, db.pak and I AM AN ENGLISH FILE.txt): another edition, "
                             "or files changed since. It's imported as an unknown release.");
    plan.incomplete.clear();
    // No patch can be added yet: the official ones are packed in a way Reluva doesn't read.
    plan.addPatchLabel.clear();
    plan.addFolderLabel.clear();
}

} // namespace

const std::vector<GameVariant> &variants() {
    static const std::vector<GameVariant> kVariants = [] {
        std::vector<GameVariant> out;
        for (const Release &release : kReleases)
            out.push_back(release.variant);
        return out;
    }();
    return kVariants;
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const FileLookup &files) {
    std::vector<DetectedGame> found = detectFromTable(engineId, variants(), files);
    return found.empty() ? detectFromTable(engineId, kFallback, files) : found;
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir) {
    return detectGame(engineId, folderLookup(dir));
}

std::string knownVersion(const FileLookup &files) {
    for (const Release &release : kReleases)
        if (!detectFromTable(kGameId, {release.variant}, files).empty())
            return release.version;
    return {};
}

GameTitleInfo gameTitle(const FileLookup &files) {
    const std::string version = knownVersion(files);
    return {kName, "", version, version.empty() ? "" : "English"};
}

std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir) {
    return releaseChecks(variants(), kFallback, kGameId, dir);
}

std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source) {
    ImportPlan plan;
    if (const std::vector<DetectedGame> found = detectGame(engineId, source); !found.empty()) {
        planInstall(plan, found.front(), source);
        return {plan};
    }
    if (!isDvd(source))
        return {};
    plan.game = {engineId, kGameId, kName, "", "windows"};
    plan.notes = {"This is the game's DVD. Its files are packed in its setup's cabinets, which Reluva can't read "
                  "yet: install the game with the DVD's own setup, then add its folder (the one with Legacy.exe). "
                  "Reluva doesn't install it from the DVD."};
    plan.incomplete = "Add the installed game's folder (the one with Legacy.exe) to import it.";
    plan.addPatchLabel.clear();
    plan.addFolderLabel = "Add Installed Game...";
    plan.addFolderTooltip = "Copy the folder the game was installed to from its DVD (the one with Legacy.exe)";
    return {plan};
}

bool addToImport(const std::string &engineId, ImportPlan &plan, const std::filesystem::path &source,
                 std::string &message) {
    std::error_code ec;
    if (!std::filesystem::is_directory(source, ec)) {
        message = "Reluva can't apply the game's patches yet: patch the installed game on Windows first, then "
                  "import it";
        return false;
    }
    if (!plan.files.empty()) {
        message = "the installed game is being copied already";
        return false;
    }
    const std::vector<DetectedGame> found = detectGame(engineId, source);
    if (found.empty()) {
        message = "not Star Trek: Legacy's installed folder (the one with Legacy.exe)";
        return false;
    }
    planInstall(plan, found.front(), source);
    return true;
}

} // namespace reluva::stlegacy
