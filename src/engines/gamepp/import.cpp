// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/import.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/text.h"
#include "engines/gamepp/detection.h"
#include "engines/gamepp/patch.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <system_error>
#include <utility>

namespace reluva::gamepp {

namespace {

namespace stdfs = std::filesystem;

// What's on the CDs that setup doesn't install, besides the cut scenes:
// setup itself, and what starts it.
constexpr const char *kSetupFolder = "DIRECTX";
constexpr const char *kSetupFiles[] = {
    "autorun.exe",         "autorun.inf",         "force.ico",           "install/_inst32i.ex_",
    "install/_isdel.exe",  "install/_setup.dll",  "install/_setup.lib",  "install/linst_tm.bmp",
    "install/scrn_03.bmp", "install/scrn_04.bmp", "install/scrn_05.bmp", "install/setup.exe",
    "install/setup.ins",
};

bool isTheGames(const std::string &relative) {
    const std::string name = fs::toLower(std::string(fs::withoutIsoVersion(relative)));
    return std::none_of(std::begin(kSetupFiles), std::end(kSetupFiles), [&](const char *s) { return name == s; });
}

// Whether a CD's or an install's files are there: one of those it's known by.
template<typename Has>
bool holdsGame(const Has &has) {
    return has(kProgram) || has(kMainArchive) || has(kSpeechArchive);
}

// Adds `source`'s files the plan hasn't got, `added` of them; false if
// there's nothing of the game there.
bool addSource(ImportPlan &plan, const stdfs::path &source, size_t &added) {
    added = 0;
    const FileLookup folder = folderLookup(source);
    if (holdsGame([&](const char *name) { return folder(name).has_value(); })) {
        added = addFolderToImport(plan, source, {}, {kSetupFolder}, isTheGames);
        return true;
    }
    std::error_code ec;
    bool found = false;
    for (const stdfs::path &file :
         stdfs::is_directory(source, ec) ? discImagesIn(source) : std::vector<stdfs::path>{source}) {
        // By their long names: `Voice Lines.rpk` has another on the primary volume.
        IsoImage image;
        if (image.openFile(file, IsoImage::Names::kLong) ||
            !holdsGame([&](const char *name) { return image.find(name) != nullptr; }))
            continue;
        found = true;
        added += addImageToImport(plan, image, {}, {kSetupFolder}, isTheGames);
    }
    return found;
}

// Puts the 1.1 update's files over the plan's own.
Error addUpdate(ImportPlan &plan, const stdfs::path &file) {
    std::vector<CabinetFile> files;
    if (Error err = readUpdate(file, plan.game.language, files))
        return err;
    for (CabinetFile &f : files) {
        ImportPlan::File made(file, f.name, f.data.size());
        made.contents = std::make_shared<const std::vector<uint8_t>>(std::move(f.data));
        const auto at = std::find_if(plan.files.begin(), plan.files.end(),
                                     [&](const ImportPlan::File &p) { return text::equalsIgnoreCase(p.to, made.to); });
        if (at == plan.files.end()) {
            plan.files.push_back(std::move(made));
        } else {
            made.to = at->to;
            *at = std::move(made);
        }
    }
    return Error::success();
}

// Says which release the plan's files are and what they lack.
void describe(ImportPlan &plan, const std::string &engineId) {
    const FileLookup files = importLookup(plan);
    const std::vector<DetectedGame> found = detectGame(engineId, files);
    plan.game =
        found.empty() ? DetectedGame{engineId, kGameId, "Star Wars: Force Commander", "", "windows"} : found.front();
    const std::string how = " Add it with \"Add Other Disc...\": the CD, a copy of it, or the folder with its image.";
    plan.incomplete.clear();
    if (!files(kProgram) || !files(kMainArchive))
        plan.incomplete = "The game's program and data are on its first CD." + how;
    else if (!files(kSpeechArchive))
        plan.incomplete = "The speech and most of the cut scenes are on the game's second CD." + how;
    const std::string missing = missingMedia(files);
    plan.notes.clear();
    if (plan.incomplete.empty() && !missing.empty())
        plan.notes.push_back("Without the game's " + missing + ", which the second CD has." + how);
    const bool updated = files(kPatchArchive).has_value();
    if (updated)
        plan.notes.push_back("With the 1.1 update.");
    plan.addPatchLabel = updated || !files(kProgram) ? "" : "Add 1.1 Update...";
    plan.addPatchTooltip = "LucasArts' update, FocomUpdate1_1.exe: for playing with others who have it";
    plan.addFolderLabel = plan.incomplete.empty() && missing.empty() ? "" : "Add Other Disc...";
    plan.addFolderTooltip = "The game's other CD, a copy of it, or the folder with its image";
}

} // namespace

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    ImportPlan plan;
    size_t added = 0;
    if (!addSource(plan, source, added))
        return {};
    describe(plan, engineId);
    return {std::move(plan)};
}

bool addToImport(ImportPlan &plan, const stdfs::path &source, std::string &message) {
    size_t added = 0;
    std::error_code ec;
    if (stdfs::is_regular_file(source, ec) && text::equalsIgnoreCase(source.extension().string(), ".exe")) {
        const bool alone = plan.files.empty();
        if (Error err = addUpdate(plan, source)) {
            message = err.message;
            return false;
        }
        // For a game in the library already, they're all there is to the plan.
        if (!alone)
            describe(plan, plan.game.engineId);
        return true;
    }
    if (!addSource(plan, source, added)) {
        message = "none of Force Commander's CDs, nor a copy or an image of one";
        return false;
    }
    if (added == 0) {
        message = "everything on it is being copied already";
        return false;
    }
    describe(plan, plan.game.engineId);
    return true;
}

std::string missingContent(const stdfs::path &dir) {
    const std::string missing = missingMedia(folderLookup(dir));
    if (missing.empty())
        return {};
    const bool movies = missing.find("cut scenes") != std::string::npos;
    const bool music = missing.find("music") != std::string::npos;
    return "The game's " + missing + (movies ? " aren't" : " isn't") + " in its folder. Copy " +
           (music ? "Resource/Music" : "") + (music && movies ? " and " : "") + (movies ? "Resource/Movies" : "") +
           " from its second CD into the game's Resource folder, or import the game with that CD.";
}

} // namespace reluva::gamepp
