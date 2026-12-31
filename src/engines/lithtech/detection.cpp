// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Mini Golf Master 2, and importing it from its CD, an image
// of the CD, or an install
// (docs/engines/lithtech/games/mgm2/formats/files.md).

#include "engines/lithtech/detection.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/md5.h"
#include "common/zip.h"
#include "engines/lithtech/formats/rez_archive.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

namespace reluva::lithtech {

namespace {

namespace stdfs = std::filesystem;

// By the engine, the game's own code and its data. Not MiniGolf.exe, the
// game's launcher, which Reluva doesn't run. The archive's size is enough:
// a hash would unpack all of it from the installer.
const std::vector<GameVariant> kVariants = {
    {kMgm2Id,
     "Mini Golf Master 2 (English)",
     "en",
     "windows",
     {{"client.exe", "dfabc77366e5e64e5ba78764118233d2", 766006},
      {"cshell.dll", "b8ca1b50820c4f96ff68c26541090134", 897080},
      {"object.lto", "3d34a060f4a3da9f05def1fa86189bc9", 876600},
      {"MINIGOLF.REZ", "", 106481553}}},
};

// The same game by its files' names alone, for releases not in kVariants:
// used only when nothing there matches. The archive's name tells it from
// other LithTech games, whose programs have the same names.
const std::vector<GameVariant> kFallback = {
    {kMgm2Id,
     "Mini Golf Master 2 (unknown release)",
     "",
     "windows",
     {{"client.exe", "", -1}, {"cshell.dll", "", -1}, {"object.lto", "", -1}, {"MINIGOLF.REZ", "", -1}}},
};

struct GameFile {
    const char *name;
    bool needed;     // to play; the others are taken when they're there
    const char *md5; // of the whole file, in the English release
    int64_t size;
};

// The files an import has. Left behind are the publisher's link and icon,
// a second build of the MP3 decoder, and the server for network games.
constexpr GameFile kGameFiles[] = {
    {"client.exe", true, "db7d4a28c174b3d0b5a402a21cae04d5", 766006},
    {"cshell.dll", true, "5d577c438b4ca2c83b27a3ffd38c4ed1", 897080},
    {"object.lto", true, "2f13122ea1421094e6459e20fe7615b9", 876600},
    {"MINIGOLF.REZ", true, "0950cb70bd665f8d8af6de9f7eec88c4", 106481553},
    {"default.cfg", true, "", -1}, // the player may have changed it
    {"d3d.ren", true, "4fb4796119954945e7e85459bc57b3f3", 344064},
    {"mss32.dll", true, "30873a23430e136247fe3a0f84d9f7b8", 347648},
    {"MP3DEC.ASI", true, "b8d561d6c3ddab14f93e29501fe20385", 126464},
    {"CRes.dll", true, "3806763de57a5c2a785fd40ecf14e192", 73728},
    {"SRes.dll", true, "88f450d24a79f858be8ecc7046dd3713", 45056},
    {"DE_Msg.dll", true, "839aaae3963e4f2429253bd752bb8e26", 45056},
    {"Soft.ren", false, "75d50c99778a2a5153091b353ac3b6dd", 282694},
    {"CDAudio.dll", false, "a8984564e4d23a8df8b9f443d8f3a7c6", 102400},
    {"ima.dll", false, "2272779f7680e019d0e031f3e1ace5e0", 122880},
    {"MiniGolf.exe", false, "4fc82b5c84d8ffb2b78a62ae567223c5", 3002368},
    {"icon.ico", false, "86723073beed4a247896f35965e1b07b", 5694},
    {"ReadMe.txt", false, "", -1},
    {"Help.txt", false, "", -1},
};
constexpr const char *kManual = "instructions.htm"; // beside Game, in assets, in an install

constexpr const char *kInstaller = "setup.exe";

uint64_t sizeOf(const stdfs::path &file) {
    std::error_code ec;
    const auto n = stdfs::file_size(file, ec);
    return ec ? 0 : uint64_t(n);
}

std::vector<DetectedGame> detectIn(const std::string &engineId, const FileLookup &files) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, files);
    return found.empty() ? detectFromTable(engineId, kFallback, files) : found;
}

// Detection's view of the installer, whose files have no folders.
FileLookup installerLookup(std::shared_ptr<const ZipArchive> zip) {
    return [zip = std::move(zip)](const std::string &name) -> std::optional<FoundFile> {
        const ZipArchive::Entry *entry = zip->entry(name);
        if (!entry)
            return std::nullopt;
        return FoundFile{entry->size, [zip, entry]() -> std::optional<std::string> {
                             std::vector<uint8_t> bytes;
                             if (zip->read(*entry, bytes))
                                 return std::nullopt;
                             Md5 md5;
                             md5.update(bytes.data(), size_t(std::min<uint64_t>(bytes.size(), kDetectionHashBytes)));
                             return md5.hexDigest();
                         }};
    };
}

// The import of `game`, each file found by `find`, with what it lacks said.
ImportPlan makePlan(DetectedGame game,
                    const std::function<std::optional<ImportPlan::File>(const std::string &name)> &find) {
    ImportPlan plan;
    plan.game = std::move(game);
    std::string missing;
    for (const GameFile &wanted : kGameFiles) {
        if (auto file = find(wanted.name))
            plan.files.push_back(std::move(*file));
        else if (wanted.needed)
            missing += (missing.empty() ? "" : ", ") + std::string(wanted.name);
    }
    if (auto file = find(kManual))
        plan.files.push_back(std::move(*file));
    if (missing.empty()) {
        plan.notes.push_back("Everything the game needs: it won't ask for its CD.");
    } else {
        plan.notes.push_back("Not here: " + missing + ".");
        plan.incomplete = "Import Mini Golf Master 2 from its CD instead: this copy lacks " + missing + ".";
    }
    plan.addPatchLabel.clear(); // no patch or expansion for the game is known
    plan.addFolderLabel.clear();
    return plan;
}

std::vector<ImportPlan> planInstall(const std::string &engineId, const stdfs::path &source) {
    const stdfs::path folder = gameFolder(source);
    const std::vector<DetectedGame> found = detectIn(engineId, folderLookup(folder));
    if (found.empty())
        return {};
    return {makePlan(found[0], [&](const std::string &name) -> std::optional<ImportPlan::File> {
        auto path = fs::findFile(folder, name);
        if (!path && name == kManual)
            path = fs::findFile(folder.parent_path(), "assets/" + name);
        if (!path)
            return std::nullopt;
        return ImportPlan::File{*path, name, sizeOf(*path)};
    })};
}

std::vector<ImportPlan> planInstaller(const std::string &engineId, const stdfs::path &from,
                                      const std::shared_ptr<const ZipArchive> &zip) {
    const std::vector<DetectedGame> found = detectIn(engineId, installerLookup(zip));
    if (found.empty())
        return {};
    return {makePlan(found[0], [&](const std::string &name) -> std::optional<ImportPlan::File> {
        const ZipArchive::Entry *entry = zip->entry(name);
        if (!entry)
            return std::nullopt;
        ImportPlan::File file{from, name, entry->size};
        file.zip = zip;
        file.zipEntry = *entry;
        return file;
    })};
}

std::vector<ImportPlan> planImage(const std::string &engineId, const stdfs::path &file) {
    IsoImage image;
    if (image.openFile(file))
        return {};
    const IsoFile *installer = image.find(kInstaller);
    auto zip = std::make_shared<ZipArchive>();
    if (!installer || zip->open(image, *installer))
        return {};
    return planInstaller(engineId, file, zip);
}

FileTest wholeFileTest(int64_t size, const std::string &md5) {
    return [size, md5](const stdfs::path &file) -> std::string {
        if (const uint64_t found = sizeOf(file); found != uint64_t(size))
            return std::to_string(found) + " bytes, not the " + std::to_string(size) + " of the English release";
        return fs::md5File(file, uint64_t(size)) == md5 ? std::string() : "its contents aren't the English release's";
    };
}

} // namespace

stdfs::path gameFolder(const stdfs::path &dir) {
    if (!fs::findFile(dir, "client.exe"))
        if (const auto program = fs::findFile(dir, "Game/client.exe"))
            return program->parent_path();
    return dir;
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    return detectIn(engineId, folderLookup(gameFolder(dir)));
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    std::error_code ec;
    if (!stdfs::is_directory(source, ec)) {
        std::vector<ImportPlan> plans = planImage(engineId, source);
        return plans.empty() ? planImport(engineId, source.parent_path()) : plans;
    }
    if (std::vector<ImportPlan> plans = planInstall(engineId, source); !plans.empty())
        return plans;
    if (const auto installer = fs::findFile(source, kInstaller)) {
        auto zip = std::make_shared<ZipArchive>();
        if (!zip->open(*installer))
            if (std::vector<ImportPlan> plans = planInstaller(engineId, *installer, zip); !plans.empty())
                return plans;
    }
    for (const stdfs::path &file : discImagesIn(source))
        if (std::vector<ImportPlan> plans = planImage(engineId, file); !plans.empty())
            return plans;
    return {};
}

std::vector<FileCheck> gameFileChecks(const stdfs::path &dir) {
    // The release is told by the archive's size as well as the programs, so
    // it's still told when one of the programs is damaged.
    const auto archive = fs::findFile(dir, "MINIGOLF.REZ");
    const bool known = archive && sizeOf(*archive) == uint64_t(kVariants[0].files[3].size);
    std::vector<FileCheck> checks;
    for (const GameFile &file : kGameFiles) {
        // Files the game plays without are checked only when they're there.
        if (!file.needed && !fs::findFile(dir, file.name))
            continue;
        FileCheck check{file.name, nullptr};
        if (known && file.size >= 0)
            check.test = wholeFileTest(file.size, file.md5);
        else if (std::string_view(file.name) == "MINIGOLF.REZ")
            check.test = opensTest<RezArchive>();
        checks.push_back(std::move(check));
    }
    return checks;
}

} // namespace reluva::lithtech
