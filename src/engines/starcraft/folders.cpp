// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/folders.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/mpq.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <optional>
#include <system_error>

namespace reluva::starcraft {

namespace {

namespace stdfs = std::filesystem;

constexpr const char *kCdFile = "INSTALL.EXE";
constexpr const char *kCdFolder = "cd";
constexpr const char *kImported = "cd/INSTALL.EXE";
// Many programs' setups have the same name; the game's has an archive in it, from byte 0x42000 on the CD seen.
constexpr size_t kArchiveSearched = 1 << 20;
constexpr size_t kArchiveStep = 512;
constexpr const char *kNoCd = "The game reads its campaigns, music and movies from its CD, and doesn't start without "
                              "it: add it with \"Add CD...\" (the CD, a copy of it or its image).";

constexpr const char *kNoInstall =
    "The CD alone isn't enough: the game doesn't start without what its installer makes from the CD key. Install it "
    "with the CD's own installer on Windows, then add the folder it's in with \"Add Installed Game...\".";
constexpr const char *kProgram = "StarCraft.exe";
constexpr const char *kCdLabel = "STARCRAFT";
// What the CD's archive installs, which another game's INSTALL.EXE hasn't.
constexpr const char *kInstalledData = "files\\StarDat.mpq";

uint64_t sizeOf(const stdfs::path &file) {
    std::error_code ec;
    const auto size = stdfs::file_size(file, ec);
    return ec ? 0 : size;
}

bool hasArchive(const std::vector<uint8_t> &start) {
    const uint8_t mark[] = {'M', 'P', 'Q', 0x1a};
    for (size_t at = 0; at + sizeof mark <= start.size(); at += kArchiveStep)
        if (std::equal(std::begin(mark), std::end(mark), start.begin() + std::ptrdiff_t(at)))
            return true;
    return false;
}

std::optional<ImportPlan::File> cdFile(const stdfs::path &folder) {
    if (const auto file = fs::findFile(folder, kCdFile)) {
        std::vector<uint8_t> start(size_t(std::min<uint64_t>(sizeOf(*file), kArchiveSearched)));
        std::ifstream in(*file, std::ios::binary);
        if (in.read(reinterpret_cast<char *>(start.data()), std::streamsize(start.size())) && hasArchive(start))
            return ImportPlan::File(*file, kImported, sizeOf(*file));
    }
    for (const stdfs::path &image : discImagesIn(folder)) {
        IsoImage disc;
        if (disc.openFile(image))
            continue;
        const IsoFile *file = disc.find(kCdFile);
        IsoTrackReader reader;
        if (!file || reader.open(disc.track()))
            continue;
        std::vector<uint8_t> start(size_t(std::min<uint64_t>(file->size, kArchiveSearched)));
        if (reader.read(file->sector, 0, start.data(), start.size()) || !hasArchive(start))
            continue;
        ImportPlan::File out(disc.track().file, kImported, file->size);
        out.disc = disc.track();
        out.discSector = file->sector;
        return out;
    }
    return std::nullopt;
}

/** Whether `folder` has the game's own CD, a copy of it or its image. */
bool isCd(const stdfs::path &folder) {
    if (const auto file = fs::findFile(folder, kCdFile)) {
        MpqArchive archive;
        if (!archive.open(*file) && archive.has(kInstalledData))
            return true;
    }
    for (const stdfs::path &image : discImagesIn(folder)) {
        IsoImage disc;
        if (!disc.openFile(image) && std::string(disc.volume().c_str()) == kCdLabel)
            return true;
    }
    return false;
}

bool has(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [&](const ImportPlan::File &file) { return fs::toLower(file.to) == fs::toLower(to); });
}

/** `source`, or the folder of a file, and the folders directly in it. */
std::vector<stdfs::path> foldersOf(const stdfs::path &source) {
    std::error_code ec;
    const stdfs::path top = stdfs::is_directory(source, ec) ? source : source.parent_path();
    std::vector<stdfs::path> folders = {top};
    for (const auto &entry : stdfs::directory_iterator(top, ec))
        if (entry.is_directory(ec))
            folders.push_back(entry.path());
    std::sort(folders.begin() + 1, folders.end());
    return folders;
}

/** Adds the game installed in one of `folders`, if there's one. */
bool addInstall(ImportPlan &plan, const std::vector<stdfs::path> &folders, const Detect &detect) {
    for (const stdfs::path &install : folders) {
        const std::vector<DetectedGame> games = detect(install);
        if (games.empty())
            continue;
        plan.game = games.front();
        addFolderToImport(plan, install, {}, {}, [](const std::string &file) {
            // An image beside the install's files is only for the CD's file.
            const std::string ending = fs::toLower(stdfs::path(file).extension().string());
            return ending != ".cue" && ending != ".bin" && ending != ".iso";
        });
        return true;
    }
    return false;
}

void addCdFrom(ImportPlan &plan, const std::vector<stdfs::path> &folders) {
    for (size_t i = 0; i < folders.size() && !has(plan, kImported); ++i)
        if (const auto file = cdFile(folders[i]))
            plan.files.push_back(*file);
}

/** Says what the plan still needs, and offers to add it. */
void offerMissing(ImportPlan &plan) {
    plan.addPatchLabel.clear();
    if (!has(plan, kProgram)) {
        plan.incomplete = kNoInstall;
        plan.addFolderLabel = "Add Installed Game...";
        plan.addFolderTooltip = "Copy the game from the folder its installer put it in";
        return;
    }
    plan.incomplete = has(plan, kImported) ? "" : kNoCd;
    plan.addFolderLabel = "Add CD...";
    plan.addFolderTooltip = "Copy what the game reads from its CD, from the CD, a copy of it or its image";
}

} // namespace

stdfs::path findCd(const stdfs::path &install, const std::map<std::string, std::string> &settings) {
    const auto set = settings.find("cdpath");
    const stdfs::path folder =
        set != settings.end() && !set->second.empty() ? install / set->second : install / kCdFolder;
    return fs::findFile(folder, kCdFile) ? folder : stdfs::path();
}

std::string missingCd(const stdfs::path &install, const std::map<std::string, std::string> &settings) {
    if (!findCd(install, settings).empty())
        return {};
    return "The game reads its campaigns, music and movies from its CD, and doesn't start without it. Import the "
           "installed game together with the CD, a copy of it or its image.";
}

std::vector<ImportPlan> planImport(const stdfs::path &source, const DetectedGame &game, const Detect &detect) {
    const std::vector<stdfs::path> folders = foldersOf(source);
    ImportPlan plan;
    plan.game = game;
    if (!addInstall(plan, folders, detect) && std::none_of(folders.begin(), folders.end(), isCd))
        return {};
    addCdFrom(plan, folders);
    offerMissing(plan);
    return {plan};
}

bool addToImport(ImportPlan &plan, const stdfs::path &source, const Detect &detect, std::string &message) {
    const std::vector<stdfs::path> folders = foldersOf(source);
    if (!has(plan, kProgram)) {
        if (!addInstall(plan, folders, detect)) {
            message = "StarCraft isn't installed there";
            return false;
        }
    } else if (has(plan, kImported)) {
        message = "the CD is being copied already";
        return false;
    } else {
        addCdFrom(plan, folders);
        if (!has(plan, kImported)) {
            message = "not StarCraft's CD, nor a copy or an image of it";
            return false;
        }
    }
    offerMissing(plan);
    return true;
}

} // namespace reluva::starcraft
