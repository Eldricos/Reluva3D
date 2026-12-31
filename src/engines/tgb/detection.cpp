// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/detection.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/md5.h"
#include "common/nsis.h"
#include "common/stream.h"
#include "common/zip.h"
#include "engines/tgb/majestymanor/files.h"

#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <system_error>
#include <utility>

namespace reluva::tgb {

namespace stdfs = std::filesystem;

namespace {

const char *const kGameId = "majestymanor";
const char *const kUnknown = "G.H.O.S.T. Hunters: The Haunting of Majesty Manor (unknown release)";
const char *const kProgram = "GHOST Hunters.exe";
const char *const kFirstScript = "main.cs"; // text, which the program runs as it starts
const char *const kGameScript = "ghost_hunter/main.cs.dso";
const char *const kInstaller = "setup.exe";

bool holdsGame(const stdfs::path &dir) {
    return fs::findFile(dir, kProgram) && fs::findFile(dir, kGameScript);
}

/** Adds the installer's files that the plan hasn't got, if they are the game's. */
void addInstaller(ImportPlan &plan, const stdfs::path &from, const std::shared_ptr<const NSISInstaller> &installer) {
    std::set<std::string> held;
    for (const NSISFile &f : installer->files())
        held.insert(fs::toLower(f.path));
    if (!held.count(fs::toLower(kProgram)) || !held.count(kGameScript))
        return;
    std::set<std::string> planned;
    for (const ImportPlan::File &f : plan.files)
        planned.insert(fs::toLower(f.to));
    for (const NSISFile &f : installer->files()) {
        if (!takenByImport(f.path) || !planned.insert(fs::toLower(f.path)).second)
            continue;
        ImportPlan::File file(from, f.path, f.packedSize); // it doesn't say the size unpacked
        file.installer = installer;
        file.installerFile = f;
        plan.files.push_back(std::move(file));
    }
}

/** Looks for a file among those the plan would import. */
FileLookup planLookup(const ImportPlan &plan) {
    return [&plan](const std::string &name) -> std::optional<FoundFile> {
        const auto file = std::find_if(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) {
            return fs::toLower(f.to) == fs::toLower(name);
        });
        if (file == plan.files.end())
            return std::nullopt;
        if (!file->installer)
            return folderLookup(file->from.parent_path())(file->from.filename().string());
        const auto bytes = std::make_shared<std::vector<uint8_t>>();
        if (file->installer->extract(file->installerFile, *bytes))
            return std::nullopt;
        return FoundFile{bytes->size(), [bytes]() -> std::optional<std::string> {
                             Md5 md5;
                             md5.update(bytes->data(), size_t(std::min<uint64_t>(bytes->size(), kDetectionHashBytes)));
                             return md5.hexDigest();
                         }};
    };
}

FileTest sameAs(const KnownFile &known) {
    return [known](const stdfs::path &file) -> std::string {
        std::vector<uint8_t> bytes;
        if (!readFile(file, bytes))
            return "can't be read";
        if (bytes.size() != known.size)
            return std::to_string(bytes.size()) + " bytes, not " + std::to_string(known.size);
        return crc32(bytes.data(), bytes.size()) == known.crc ? std::string() : "its contents aren't the game's";
    };
}

} // namespace

const std::vector<GameVariant> &variants() {
    static const std::vector<GameVariant> kVariants = {
        {kGameId,
         "G.H.O.S.T. Hunters: The Haunting of Majesty Manor (English)",
         "en",
         "windows",
         {{kProgram, "7ea94be3666c5b3138bf010fe3546773", 3207168},
          {kGameScript, "07dbc8fa08a3032ea6ee0e93a5d0ac78", 536}}},
    };
    return kVariants;
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, variants(), dir);
    if (found.empty() && holdsGame(dir))
        found.push_back({engineId, kGameId, kUnknown, "", "windows"});
    return found;
}

bool takenByImport(const std::string &relative) {
    const std::string path = fs::toLower(relative);
    return path.starts_with("common/") || path.starts_with("ghost_hunter/") || path == fs::toLower(kProgram) ||
           path == kFirstScript;
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    std::error_code ec;
    const stdfs::path folder = stdfs::is_directory(source, ec) ? source : source.parent_path();
    ImportPlan plan;
    if (holdsGame(folder))
        addFolderToImport(plan, folder, {}, {}, takenByImport);
    if (const auto file = fs::findFile(folder, kInstaller)) {
        const auto installer = std::make_shared<NSISInstaller>();
        if (!installer->open(*file))
            addInstaller(plan, *file, installer);
    }
    for (const stdfs::path &image : discImagesIn(folder)) {
        IsoImage disc;
        if (disc.openFile(image))
            continue;
        const IsoFile *file = disc.find(kInstaller);
        const auto installer = std::make_shared<NSISInstaller>();
        if (file && !installer->open(disc.track(), *file))
            addInstaller(plan, disc.track().file, installer);
    }
    if (plan.files.empty())
        return {};

    plan.addPatchLabel.clear(); // no patch or expansion is known
    plan.addFolderLabel.clear();
    plan.game = {engineId, kGameId, kUnknown, "", "windows"};
    size_t missing = 0;
    if (const std::vector<DetectedGame> found = detectFromTable(engineId, variants(), planLookup(plan));
        !found.empty()) {
        plan.game = found.front();
        missing = expectFiles(plan, majestymanor::files());
    }
    plan.notes.push_back("The game's files, " + std::to_string(plan.files.size()));
    if (missing)
        plan.notes.push_back(std::to_string(missing) +
                             " of the game's files are missing: import it from its CD instead");
    return {plan};
}

size_t expectFiles(ImportPlan &plan, std::span<const KnownFile> release) {
    std::map<std::string, const KnownFile *> known;
    for (const KnownFile &file : release)
        known.emplace(fs::toLower(file.path), &file);
    for (ImportPlan::File &file : plan.files) {
        const auto found = known.find(fs::toLower(file.to));
        if (found == known.end())
            continue;
        if (file.installer) {
            file.size = found->second->size;
            file.crc = found->second->crc;
        }
        known.erase(found);
    }
    return known.size();
}

std::vector<FileCheck> releaseFileChecks(std::span<const KnownFile> release) {
    std::vector<FileCheck> checks;
    checks.reserve(release.size());
    for (const KnownFile &file : release)
        checks.push_back({file.path, sameAs(file)});
    return checks;
}

Error verifyGameFiles(const stdfs::path &dir) {
    if (!detectFromTable("", variants(), dir).empty())
        return verifyFiles(dir, releaseFileChecks(majestymanor::files()));
    return verifyFiles(dir, {{kProgram, {}}, {kFirstScript, {}}, {kGameScript, {}}});
}

} // namespace reluva::tgb
