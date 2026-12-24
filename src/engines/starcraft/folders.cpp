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
#include <system_error>

namespace reluva::starcraft {

namespace {

namespace stdfs = std::filesystem;

constexpr const char *kCdFile = "INSTALL.EXE";
/** One of the game's CDs. */
struct Cd {
    const char *setting;
    const char *folder;
    const char *imported;
    const char *label;
    const char *own; // a file of its archive that no other has
};
constexpr Cd kOriginal{"cdpath", "cd", "cd/INSTALL.EXE", "STARCRAFT", "files\\StarDat.mpq"};
constexpr Cd kExpansion{"broodwarcdpath", "cdbroodwar", "cdbroodwar/INSTALL.EXE", "BROODWAR", "rez\\gluexpcmpgn.bin"};
constexpr const char *kExpansionData = "BrooDat.mpq";
// Many programs' setups have the same name; the game's has an archive in it, from byte 0x42000 on the CD seen.
constexpr size_t kArchiveSearched = 1 << 20;
constexpr size_t kArchiveStep = 512;
constexpr const char *kNoCd = "The game reads its campaigns, music and movies from its CD, and doesn't start without "
                              "it: add it with \"Add CD...\" (the CD, a copy of it or its image).";

constexpr const char *kNoInstall =
    "The CD alone isn't enough: the game doesn't start without what its installer makes from the CD key. Install it "
    "with the CD's own installer on Windows, then add the folder it's in with \"Add Installed Game...\".";
constexpr const char *kProgram = "StarCraft.exe";
constexpr const char *kNoOriginal = "The original campaigns need StarCraft's own CD too.";
constexpr const char *kNoExpansion = "Brood War's campaigns need its own CD too.";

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

/**
 * The CDs' files in `folder`: a CD, a copy of one, or images. A file that
 * can't be told for either CD's is taken for the original's.
 */
std::vector<ImportPlan::File> cdFiles(const stdfs::path &folder) {
    std::vector<ImportPlan::File> found;
    if (const auto file = fs::findFile(folder, kCdFile)) {
        std::vector<uint8_t> start(size_t(std::min<uint64_t>(sizeOf(*file), kArchiveSearched)));
        std::ifstream in(*file, std::ios::binary);
        if (in.read(reinterpret_cast<char *>(start.data()), std::streamsize(start.size())) && hasArchive(start)) {
            MpqArchive archive;
            const bool expansion = !archive.open(*file) && archive.has(kExpansion.own);
            found.emplace_back(*file, (expansion ? kExpansion : kOriginal).imported, sizeOf(*file));
        }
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
        const bool expansion = std::string(disc.volume().c_str()) == kExpansion.label;
        ImportPlan::File out(disc.track().file, (expansion ? kExpansion : kOriginal).imported, file->size);
        out.disc = disc.track();
        out.discSector = file->sector;
        found.push_back(std::move(out));
    }
    return found;
}

/** Whether `folder` has either of the game's own CDs, a copy of it or its image. */
bool isCd(const stdfs::path &folder) {
    if (const auto file = fs::findFile(folder, kCdFile)) {
        MpqArchive archive;
        if (!archive.open(*file) && (archive.has(kOriginal.own) || archive.has(kExpansion.own)))
            return true;
    }
    for (const stdfs::path &image : discImagesIn(folder)) {
        IsoImage disc;
        if (disc.openFile(image))
            continue;
        const std::string label = disc.volume().c_str();
        if (label == kOriginal.label || label == kExpansion.label)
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

/** Whether the plan has the CD's file, or is of a game that has no use for it. */
bool hasCd(const ImportPlan &plan, const Cd &cd) {
    return has(plan, cd.imported) || (&cd == &kExpansion && has(plan, kProgram) && !has(plan, kExpansionData));
}

/** Adds the CDs' files that are in `folders` and that the plan needs; false if there are none. */
bool addCdsFrom(ImportPlan &plan, const std::vector<stdfs::path> &folders) {
    bool added = false;
    for (const stdfs::path &folder : folders)
        for (const ImportPlan::File &file : cdFiles(folder))
            if (!hasCd(plan, file.to == kExpansion.imported ? kExpansion : kOriginal)) {
                plan.files.push_back(file);
                added = true;
            }
    return added;
}

/** Says what the plan still needs, and offers to add it. */
void offerMissing(ImportPlan &plan) {
    plan.addPatchLabel.clear();
    std::erase_if(plan.notes, [](const std::string &note) { return note == kNoOriginal || note == kNoExpansion; });
    if (!has(plan, kProgram)) {
        plan.incomplete = kNoInstall;
        plan.addFolderLabel = "Add Installed Game...";
        plan.addFolderTooltip = "Copy the game from the folder its installer put it in";
        return;
    }
    // The expansion's CD, put in for an install without it.
    if (!has(plan, kExpansionData))
        std::erase_if(plan.files, [](const ImportPlan::File &file) { return file.to == kExpansion.imported; });
    const bool original = hasCd(plan, kOriginal);
    const bool expansion = hasCd(plan, kExpansion);
    const bool any = has(plan, kOriginal.imported) || has(plan, kExpansion.imported);
    plan.incomplete = any ? "" : kNoCd;
    if (any && !original)
        plan.notes.push_back(kNoOriginal);
    if (any && !expansion)
        plan.notes.push_back(kNoExpansion);
    plan.addFolderLabel = original && expansion ? "" : "Add CD...";
    plan.addFolderTooltip = "Copy what the game reads from its CD, from the CD, a copy of it or its image";
}

} // namespace

bool hasExpansion(const stdfs::path &install) {
    return fs::findFile(install, kExpansionData).has_value();
}

std::vector<stdfs::path> findCds(const stdfs::path &install, const std::map<std::string, std::string> &settings) {
    std::vector<stdfs::path> found;
    const auto add = [&](const Cd &cd) {
        const auto set = settings.find(cd.setting);
        const stdfs::path folder = install / (set != settings.end() && !set->second.empty() ? set->second : cd.folder);
        if (fs::findFile(folder, kCdFile))
            found.push_back(folder);
    };
    if (hasExpansion(install))
        add(kExpansion);
    add(kOriginal);
    return found;
}

std::string missingCd(const stdfs::path &install, const std::map<std::string, std::string> &settings) {
    if (!findCds(install, settings).empty())
        return {};
    return "The game reads its campaigns, music and movies from its CD, and doesn't start without it. Import the "
           "installed game together with the CD, a copy of it or its image.";
}

std::string missingCampaigns(const stdfs::path &install) {
    if (!hasExpansion(install))
        return {};
    const bool original = fs::findFile(install / kOriginal.folder, kCdFile).has_value();
    const bool expansion = fs::findFile(install / kExpansion.folder, kCdFile).has_value();
    if (original == expansion) // neither is missingCd's to say
        return {};
    return std::string(original ? kNoExpansion : kNoOriginal) +
           " Import the installed game again, together with both CDs, copies of them or their images.";
}

std::vector<ImportPlan> planImport(const stdfs::path &source, const DetectedGame &game, const Detect &detect) {
    const std::vector<stdfs::path> folders = foldersOf(source);
    ImportPlan plan;
    plan.game = game;
    if (!addInstall(plan, folders, detect) && std::none_of(folders.begin(), folders.end(), isCd))
        return {};
    addCdsFrom(plan, folders);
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
    } else if (hasCd(plan, kOriginal) && hasCd(plan, kExpansion)) {
        message = "the CD is being copied already";
        return false;
    } else if (!addCdsFrom(plan, folders)) {
        message = has(plan, kExpansionData) ? "not a CD the game still needs, nor a copy or an image of it"
                                            : "not StarCraft's CD, nor a copy or an image of it";
        return false;
    }
    offerMissing(plan);
    return true;
}

} // namespace reluva::starcraft
