// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/detection.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/stream.h"

#include <algorithm>
#include <memory>
#include <system_error>

namespace reluva::phoenixvr {

namespace stdfs = std::filesystem;

namespace {

const char *const kGameId = "shmummy";
const char *const kProgram = "game.exe";
const char *const kScript = "Script.lst";
// The CD keeps the game in a folder of its own, beside its installer.
const char *const kCdFolder = "The Mystery of the Mummy";
// A movie, read from the CD's folder unless the install is Full (0x42b400, 0x408b05).
const char *const kCredits = "credits.4xm";

bool isGameFolder(const stdfs::path &dir) {
    return fs::findFile(dir, kProgram) && fs::findFile(dir, kScript);
}

bool endsWith(std::string_view s, std::string_view end) {
    return s.size() >= end.size() && s.substr(s.size() - end.size()) == end;
}

/** The folder holding the game: `source` itself, or one directly in it (the CD's). */
std::optional<stdfs::path> findGameFolder(const stdfs::path &source) {
    if (isGameFolder(source))
        return source;
    if (const auto cd = fs::findDirectory(source, kCdFolder); cd && isGameFolder(*cd))
        return cd;
    std::error_code ec;
    for (const stdfs::directory_entry &e : stdfs::directory_iterator(source, ec))
        if (e.is_directory(ec) && isGameFolder(e.path()))
            return e.path();
    return std::nullopt;
}

/** The game's folder on a disc's image, '/' at its end ("" for the root); nullopt if it isn't there. */
std::optional<std::string> findGameFolder(const IsoImage &image) {
    for (const IsoFile &f : image.files()) {
        const std::string lower = fs::toLower(f.path);
        if (lower != "game.exe" && !endsWith(lower, "/game.exe"))
            continue;
        const std::string folder = f.path.substr(0, f.path.size() - 8);
        if (std::count(folder.begin(), folder.end(), '/') <= 1 && image.find(folder + kScript))
            return folder;
    }
    return std::nullopt;
}

DetectedGame gameIn(const std::string &engineId, const stdfs::path &dir) {
    if (std::vector<DetectedGame> found = detectGame(engineId, dir); !found.empty())
        return found.front();
    return {engineId, kGameId, "Sherlock Holmes: The Mystery of the Mummy (unknown release)", "en", "windows"};
}

// The kind of install sh.ini names (0x4087b7): 2 for Full; nullopt without one, as the CD's folder.
std::optional<std::string> installKind(const stdfs::path &dir) {
    const std::optional<stdfs::path> ini = fs::findFile(dir, "sh.ini");
    std::vector<uint8_t> data;
    if (!ini || !readFile(*ini, data))
        return std::nullopt;
    const std::string text(data.begin(), data.end());
    size_t at = 0;
    while (at < text.size()) {
        const size_t end = std::min(text.find('\n', at), text.size());
        std::string line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (fs::toLower(line).rfind("install=", 0) == 0)
            return line.substr(8);
    }
    return std::nullopt;
}

void noteImport(ImportPlan &plan, size_t skipped) {
    plan.notes.push_back("The game's folder, " + std::to_string(plan.files.size()) + " files");
    if (skipped)
        plan.notes.push_back(std::to_string(skipped) +
                             " files left behind: the CD's leftovers its installer doesn't copy");
    plan.addPatchLabel.clear(); // the game had no patches
    plan.addFolderLabel.clear();
}

bool planHas(const ImportPlan &plan, const std::string &to) {
    const std::string lower = fs::toLower(to);
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [&](const ImportPlan::File &f) { return fs::toLower(f.to) == lower; });
}

} // namespace

const std::vector<GameVariant> &variants() {
    // The CD's game folder and an install from it hold the same two files.
    static const std::vector<GameVariant> kVariants = {
        {kGameId,
         "Sherlock Holmes: The Mystery of the Mummy (English)",
         "en",
         "windows",
         {{kProgram, "e99735a43d0e92588ed89f6f8f8bb4c8", 622592}, {kScript, "b5c2c9005c90a53c6efee063820f2152", 796}}},
    };
    return kVariants;
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, variants(), dir);
    if (found.empty() && isGameFolder(dir))
        found.push_back(
            {engineId, kGameId, "Sherlock Holmes: The Mystery of the Mummy (unknown release)", "en", "windows"});
    return found;
}

bool skippedByImport(const std::string &relative) {
    const std::string path = fs::toLower(relative);
    // The save slots and the picture shown while loading are the game's to write.
    if (path.rfind("data/slot", 0) == 0 || path == "data/loadback.tga")
        return true;
    for (const char *ext : {".bak", ".rar", ".psd", ".dsp", ".dsw", ".ncb", ".opt"})
        if (endsWith(path, ext))
            return true;
    return false;
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    ImportPlan plan;
    size_t skipped = 0;
    bool needsCd = false;
    if (const std::optional<stdfs::path> dir = findGameFolder(source)) {
        plan.game = gameIn(engineId, *dir);
        needsCd = !missingParts(*dir).empty();
        std::error_code ec;
        for (auto it = stdfs::recursive_directory_iterator(*dir, ec);
             !ec && it != stdfs::recursive_directory_iterator(); it.increment(ec)) {
            if (!it->is_regular_file(ec))
                continue;
            const std::string to = it->path().lexically_relative(*dir).generic_string();
            if (skippedByImport(to)) {
                skipped++;
                continue;
            }
            plan.files.emplace_back(it->path(), to, it->file_size(ec));
        }
    } else {
        for (const stdfs::path &file : discImagesIn(source)) {
            auto image = std::make_shared<IsoImage>();
            if (image->openFile(file))
                continue;
            const std::optional<std::string> folder = findGameFolder(*image);
            if (!folder)
                continue;
            plan.game = {engineId, kGameId, "Sherlock Holmes: The Mystery of the Mummy (English)", "en", "windows"};
            for (const IsoFile &f : image->files()) {
                if (f.path.rfind(*folder, 0) != 0)
                    continue;
                const std::string to = f.path.substr(folder->size());
                if (skippedByImport(to)) {
                    skipped++;
                    continue;
                }
                ImportPlan::File out{image->track().file, to, f.size};
                out.disc = image->track();
                out.discSector = f.sector;
                plan.files.push_back(std::move(out));
            }
            break;
        }
    }
    if (plan.files.empty())
        return {};
    noteImport(plan, skipped);
    if (needsCd) {
        plan.incomplete = "This install left the game's movies and sounds on its CD: add the CD to import it.";
        plan.addFolderLabel = "Add CD...";
        plan.addFolderTooltip = "The game's CD (or a copy of it, or its image), for what the install left on it";
    }
    return {plan};
}

std::string missingParts(const stdfs::path &dir) {
    const std::optional<std::string> kind = installKind(dir);
    if (!kind || *kind == "2" || fs::findFile(dir, kCredits))
        return {};
    return "This install of The Mystery of the Mummy reads its movies and sounds from its CD as it runs, and they "
           "aren't in this folder.";
}

bool addToImport(const std::string &engineId, ImportPlan &plan, const stdfs::path &source, std::string &message) {
    const std::vector<ImportPlan> cd = planImport(engineId, source);
    if (cd.empty() || !cd.front().incomplete.empty()) {
        message = "not The Mystery of the Mummy's CD, nor a copy of it or its image";
        return false;
    }
    // The install's own files kept, as the installer may have written them; the rest from the CD.
    size_t added = 0;
    for (const ImportPlan::File &f : cd.front().files)
        if (!planHas(plan, f.to)) {
            plan.files.push_back(f);
            added++;
        }
    if (added == 0) {
        message = "its files are being copied already";
        return false;
    }
    plan.notes.push_back("The CD's files the install left on it, " + std::to_string(added) +
                         (added == 1 ? " file" : " files"));
    plan.incomplete.clear();
    plan.addFolderLabel.clear();
    return true;
}

} // namespace reluva::phoenixvr
