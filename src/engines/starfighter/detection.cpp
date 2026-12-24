// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Star Wars: Starfighter, and importing it as its setup installs
// it (docs/engines/starfighter/systems/game-files.md).

#include "engines/starfighter/detection.h"

#include "common/fs.h"
#include "common/text.h"
#include "common/verify.h"
#include "engines/starfighter/formats/packfile.h"
#include "engines/starfighter/release_files.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <system_error>

namespace reluva::starfighter {

namespace {

namespace stdfs = std::filesystem;

constexpr const char *kProgram = "Game/Europa.exe";
constexpr const char *kSpeechFolder = "Game/Streams/Dialog/";

// The program, and the packfile that has the release's language.
const std::vector<GameVariant> kVariants = {
    {kGameId,
     "Star Wars: Starfighter (English)",
     "en",
     "windows",
     {{kProgram, "d0baa40fe962252f5ce03458e2e54823", 1376256},
      {"Game/english.pak", "2c8962d48523bbf5bfade2cd3bae9112", 335751},
      {"Game/resource.pak", "80eeda2bd0f1e56d37fa5913a230fd81", 200583559}}},
};

// Any release: what its program can't start without. The language's
// packfile has another name in another language.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Star Wars: Starfighter (unknown release)",
     "",
     "windows",
     {{kProgram, "", -1},
      {"Game/common.pak", "", -1},
      {"Game/resource.pak", "", -1},
      {"Game/LECCore.dll", "", -1},
      {"Game/LECGame.dll", "", -1}}},
};

// Where the CD keeps its cabinet: beside its setup, not at the top.
constexpr const char *kCabinetFolders[] = {"GAMEDATA/", ""};

/** The game's CD: a folder with its files, or an image. */
struct Cd {
    std::shared_ptr<InstallShieldCabinet> cabinet;
    stdfs::path folder;                    // the cabinet's; with no image
    std::shared_ptr<const IsoImage> image; // null for a folder
    std::string imageFolder;               // the cabinet's, on the image
};

bool holdsGame(const InstallShieldCabinet &cabinet) {
    return std::any_of(cabinet.files.begin(), cabinet.files.end(),
                       [](const InstallShieldFile &f) { return text::equalsIgnoreCase(f.path, kProgram); });
}

std::optional<Cd> cdIn(const stdfs::path &folder) {
    for (const std::string sub : kCabinetFolders) {
        const auto header = fs::findFile(folder, sub + "data1.hdr");
        Cd cd{std::make_shared<InstallShieldCabinet>(), {}, nullptr, {}};
        if (!header || readInstallShieldCabinet(*header, *cd.cabinet) || !holdsGame(*cd.cabinet))
            continue;
        cd.folder = header->parent_path();
        return cd;
    }
    return std::nullopt;
}

std::optional<Cd> cdOn(const stdfs::path &imageFile) {
    auto image = std::make_shared<IsoImage>();
    if (image->openFile(imageFile))
        return std::nullopt;
    for (const std::string sub : kCabinetFolders) {
        Cd cd{std::make_shared<InstallShieldCabinet>(), {}, image, sub};
        if (!readInstallShieldCabinet(*image, sub + "data1.hdr", *cd.cabinet) && holdsGame(*cd.cabinet))
            return cd;
    }
    return std::nullopt;
}

// The file lying beside the cabinet for its loose entry `f`; none if it isn't there.
std::optional<ImportPlan::File> looseFile(const Cd &cd, const InstallShieldFile &f) {
    if (cd.image) {
        const IsoFile *found = cd.image->find(cd.imageFolder + f.path);
        if (!found || found->size != f.size)
            return std::nullopt;
        ImportPlan::File out{cd.image->track().file, f.path, f.size};
        out.disc = cd.image->track();
        out.discSector = found->sector;
        return out;
    }
    const auto found = fs::findFile(cd.folder, f.path);
    std::error_code ec;
    if (!found || stdfs::file_size(*found, ec) != f.size || ec)
        return std::nullopt;
    return ImportPlan::File{*found, f.path, f.size};
}

// Whether the cabinet's files are those of the release known, by the MD5s
// its header gives.
bool isKnownRelease(const InstallShieldCabinet &cabinet) {
    return std::all_of(kVariants[0].files.begin(), kVariants[0].files.end(), [&](const FileSignature &sig) {
        const auto known = std::find_if(releaseFiles().begin(), releaseFiles().end(),
                                        [&](const ReleaseFile &r) { return sig.name == r.name; });
        return std::any_of(cabinet.files.begin(), cabinet.files.end(), [&](const InstallShieldFile &f) {
            std::string md5;
            for (const uint8_t byte : f.md5)
                md5 += text::format("%02x", byte);
            return text::equalsIgnoreCase(f.path, sig.name) && md5 == known->md5;
        });
    });
}

ImportPlan planFor(const std::string &engineId, const GameVariant &variant) {
    ImportPlan plan;
    plan.game = {engineId, variant.gameId, variant.description, variant.language, variant.platform};
    // One CD, no expansion, and no official patch known.
    plan.addPatchLabel.clear();
    plan.addFolderLabel.clear();
    return plan;
}

ImportPlan planFromCd(const std::string &engineId, const Cd &cd) {
    const InstallShieldCabinet &cabinet = *cd.cabinet;
    ImportPlan plan = planFor(engineId, isKnownRelease(cabinet) ? kVariants[0] : kFallback[0]);
    plan.cabinet = cd.cabinet;
    size_t missing = 0;
    for (const InstallShieldGroup &group : cabinet.groups) {
        // Setup's own files are in groups named "<Support>..." and the like;
        // the rest is installed as the header names it.
        if (group.name.starts_with('<'))
            continue;
        for (size_t i = group.first; i <= group.last && i < cabinet.files.size(); ++i) {
            const InstallShieldFile &f = cabinet.files[i];
            if (f.path.empty())
                continue;
            if (cabinet.files[f.data].loose) {
                if (auto file = looseFile(cd, f))
                    plan.files.push_back(std::move(*file));
                else
                    ++missing;
            } else if (cabinet.reachable(i)) {
                plan.files.push_back({cd.image ? cd.image->track().file : cabinet.header, f.path, f.size, {}, i});
            } else {
                ++missing;
            }
        }
    }
    if (missing) {
        plan.incomplete = std::to_string(missing) + " of the game's files aren't in this copy of the CD: import from "
                                                    "the CD itself, or a whole copy or image of it.";
        plan.notes.push_back(plan.incomplete);
    } else {
        plan.notes.push_back("The game's CD: everything the game needs.");
    }
    return plan;
}

std::vector<DetectedGame> known(const std::string &engineId, const stdfs::path &dir) {
    return detectFromTable(engineId, kVariants, dir);
}

std::optional<ImportPlan> planFromInstall(const std::string &engineId, const stdfs::path &dir) {
    if (detectFromTable(engineId, kFallback, dir).empty())
        return std::nullopt;
    ImportPlan plan = planFor(engineId, known(engineId, dir).empty() ? kFallback[0] : kVariants[0]);
    addFolderToImport(plan, dir);
    plan.notes.push_back("The game as its setup installed it.");
    return plan;
}

std::string wrongFile(const ReleaseFile &release, const stdfs::path &file) {
    std::error_code ec;
    const uint64_t size = stdfs::file_size(file, ec);
    if (ec)
        return "can't be read";
    if (size != release.size)
        return std::to_string(size) + " bytes, not " + std::to_string(release.size);
    if (fs::md5File(file, size) != release.md5)
        return "its contents aren't the release's";
    return {};
}

} // namespace

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found = known(engineId, dir);
    return found.empty() ? detectFromTable(engineId, kFallback, dir) : found;
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    std::error_code ec;
    if (!stdfs::is_directory(source, ec)) {
        if (const auto cd = cdOn(source))
            return {planFromCd(engineId, *cd)};
        return {};
    }
    std::vector<stdfs::path> folders = {source};
    for (const auto &entry : stdfs::directory_iterator(source, ec))
        if (std::error_code notFolder; entry.is_directory(notFolder))
            folders.push_back(entry.path());
    std::stable_sort(folders.begin() + 1, folders.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    // A CD comes before an install, which its player may have changed.
    for (const stdfs::path &folder : folders)
        if (const auto cd = cdIn(folder))
            return {planFromCd(engineId, *cd)};
    for (const stdfs::path &image : discImagesIn(source))
        if (const auto cd = cdOn(image))
            return {planFromCd(engineId, *cd)};
    for (const stdfs::path &folder : folders)
        if (auto plan = planFromInstall(engineId, folder))
            return {std::move(*plan)};
    return {};
}

Error verifyGame(const stdfs::path &dir) {
    std::vector<FileCheck> checks;
    if (known("", dir).empty()) {
        checks = releaseChecks(kFallback, kGameId, dir);
        for (FileCheck &pak : filesIn(dir, "Game", {".pak"}, opensTest<Packfile>()))
            checks.push_back(std::move(pak));
        return verifyFiles(dir, checks);
    }
    for (const ReleaseFile &file : releaseFiles())
        checks.push_back({file.name, [&file](const stdfs::path &path) { return wrongFile(file, path); }});
    // The game plays DEFAULT.MP3 for speech it can't find.
    checks.push_back({std::string(kSpeechFolder) + "DEFAULT.MP3", [&dir](const stdfs::path &) -> std::string {
                          const size_t found = filesIn(dir, kSpeechFolder, {".mp3"}, {}).size();
                          if (found >= kSpeechFiles)
                              return {};
                          return std::to_string(kSpeechFiles - found) + " of the " + std::to_string(kSpeechFiles) +
                                 " speech files beside it are missing";
                      }});
    return verifyFiles(dir, checks);
}

} // namespace reluva::starfighter
