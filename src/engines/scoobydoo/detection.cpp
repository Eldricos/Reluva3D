// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Jinx at the Sphinx, and importing it from its CD, an image
// of the CD, or an install
// (docs/engines/scoobydoo/games/jinx/systems/game-files.md).

#include "engines/scoobydoo/detection.h"

#include "common/fs.h"
#include "common/import_source.h"
#include "common/text.h"
#include "engines/scoobydoo/formats/mmfw.h"

#include <algorithm>
#include <optional>

namespace reluva::scoobydoo {

namespace {

namespace stdfs = std::filesystem;

// By the program and its scripts, the same on the CD and in an install.
const std::vector<GameVariant> kVariants = {
    {kJinxId,
     "Scooby-Doo! Jinx at the Sphinx (English)",
     "en",
     "windows",
     {{"Scooby.exe", "2df7a8e242d525e589abbd2372a80824", 847872},
      {"Mummy.mms", "17d996eb0ed078a90ce9ab76357e81b9", 887171}}},
};

// The same game by its files' names alone, for releases not in kVariants:
// used only when nothing there matches. Mummy.mms, the game's working
// name, tells it from the series' other games, whose programs may also
// be Scooby.exe.
const std::vector<GameVariant> kFallback = {
    {kJinxId,
     "Scooby-Doo! Jinx at the Sphinx (unknown release)",
     "",
     "windows",
     {{"Scooby.exe", "", -1}, {"Mummy.mms", "", -1}}},
};

// What the installer copies from the CD's Jinx folder that the game reads.
// The wallpapers beside them are for the desktop.
const char *const kGameFiles[] = {"Scooby.exe", "Mummy.mms", "HD.MMP", "HD.MMA", "Mummy_HD.MMF"};

// What the game reads from the CD's root. The program's string table also
// names Mummy.MMQ, which this CD hasn't: taken if a release has it.
const char *const kCdFiles[] = {"Mummy.MMP",    "Mummy.MMA",   "Mummy.MMQ",   "Mummy.MMF", "Mummy_01.MMF",
                                "Mummy_02.MMF", "TLClogo.AVI", "IBSlogo.avi", "WBlogo.AVI"};

// The films numbered from 1000, which a copy of the CD can lack.
constexpr const char *kFirstFilms = "Mummy_01.MMF";

// Tells a copy of the CD's root from an install, which hasn't it.
constexpr const char *kCdMarker = "Mummy.MMP";

// Every file of the GSP CD the game reads, as an import leaves them
// (research/files.md); detection's two hashes tell the release.
const std::vector<GameVariant> kWholeRelease = {
    {kJinxId,
     kVariants[0].description,
     "en",
     "windows",
     {{"Scooby.exe", kVariants[0].files[0].md5, 847872},
      {"Mummy.mms", kVariants[0].files[1].md5, 887171},
      {"HD.MMP", "", 11264558},
      {"HD.MMA", "", 8225330},
      {"Mummy_HD.MMF", "", 10557374},
      {"cd/Mummy.MMP", "", 107393012},
      {"cd/Mummy.MMA", "", 34870606},
      {"cd/Mummy.MMF", "", 57219822},
      {"cd/Mummy_01.MMF", "", 97978720},
      {"cd/Mummy_02.MMF", "", 168966920},
      {"cd/TLClogo.AVI", "", 8221184},
      {"cd/IBSlogo.avi", "", 9021440},
      {"cd/WBlogo.AVI", "", 2180096}}},
};

bool planned(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [&](const ImportPlan::File &f) { return text::equalsIgnoreCase(f.to, to); });
}

// The two parts of the game a source can hold: the program and its files
// (an install, or the CD's Jinx folder), and the CD's root.
struct Parts {
    std::optional<std::pair<ImportSource, std::string>> game; // and the folder in it, "" or "Jinx/"
    std::optional<ImportSource> cd;
};

bool hasGame(const ImportSource &m, const std::string &prefix) {
    return m.has(prefix + "Scooby.exe") && m.has(prefix + "Mummy.mms");
}

void look(Parts &parts, const ImportSource &m) {
    if (!parts.game) {
        if (hasGame(m, ""))
            parts.game.emplace(m, "");
        else if (hasGame(m, "Jinx/"))
            parts.game.emplace(m, "Jinx/");
    }
    if (!parts.cd && m.has(kCdMarker))
        parts.cd.emplace(m);
}

// What `source` holds (forEachImportSource), the first of each part found.
Parts findParts(const stdfs::path &source) {
    Parts parts;
    forEachImportSource(source, [&parts](const ImportSource &place) {
        look(parts, place);
        return !(parts.game && parts.cd);
    });
    return parts;
}

// Adds the parts' files the plan hasn't yet; how many it added.
size_t addParts(ImportPlan &plan, const Parts &parts) {
    const size_t before = plan.files.size();
    if (parts.game) {
        const auto &[medium, prefix] = *parts.game;
        for (const char *name : kGameFiles)
            if (!planned(plan, name))
                if (auto f = medium.file(prefix + name, name))
                    plan.files.push_back(std::move(*f));
    }
    if (parts.cd) {
        for (const char *name : kCdFiles) {
            const std::string to = std::string(kCdFolder) + name;
            if (!planned(plan, to))
                if (auto f = parts.cd->file(name, to))
                    plan.files.push_back(std::move(*f));
        }
    }
    return plan.files.size() - before;
}

void noteImport(ImportPlan &plan) {
    plan.notes.clear();
    plan.incomplete.clear();
    const bool game = planned(plan, "Scooby.exe") && planned(plan, "Mummy.mms");
    const bool cd = planned(plan, std::string(kCdFolder) + kCdMarker);
    if (!game)
        plan.incomplete = "Add Jinx at the Sphinx's CD, or the folder it was installed to, to import it.";
    else if (!cd)
        plan.incomplete = "Add Jinx at the Sphinx's CD (or a copy of it, or its image) to import it: the game "
                          "reads it as it plays.";
    else if (!planned(plan, std::string(kCdFolder) + kFirstFilms))
        plan.incomplete = "Add Mummy_01.MMF from the game's CD to import it: the game won't start without it.";
    if (!game)
        plan.notes.push_back("The game's own files aren't here: add its CD (or a copy of it), or the folder it "
                             "was installed to (the one with Scooby.exe).");
    if (!cd)
        plan.notes.push_back("The CD's own files (Mummy.MMP, Mummy.MMA, the films and the logos) aren't here: add "
                             "the CD, a copy of it or its image. The game reads them from the CD as it plays.");
    // The program stops at once without it (running.md).
    else if (!planned(plan, std::string(kCdFolder) + kFirstFilms))
        plan.notes.push_back("Mummy_01.MMF, one of the CD's film files, isn't here, and the game won't start "
                             "without it: copy it from the CD.");
    if (plan.notes.empty())
        plan.notes.push_back("The game's files and its CD's: everything the game needs.");
}

} // namespace

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, dir);
    return found.empty() ? detectFromTable(engineId, kFallback, dir) : found;
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    const Parts parts = findParts(source);
    if (!parts.game && !parts.cd)
        return {};
    ImportPlan plan;
    plan.game = DetectedGame{engineId, kJinxId, kFallback[0].description, "en", "windows"};
    if (parts.game) {
        const auto &[medium, prefix] = *parts.game;
        std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, medium.lookup(prefix));
        if (found.empty())
            found = detectFromTable(engineId, kFallback, medium.lookup(prefix));
        if (!found.empty())
            plan.game = found[0];
    }
    addParts(plan, parts);
    noteImport(plan);
    plan.addPatchLabel.clear(); // no patch for the game is known
    plan.addFolderLabel = "Add CD or Installed Game...";
    plan.addFolderTooltip = "Copy the game's CD too (a copy of it, or its image), or the game as its installer left it";
    return {plan};
}

bool addToImport(ImportPlan &plan, const stdfs::path &source, std::string &message) {
    const Parts parts = findParts(source);
    if (!parts.game && !parts.cd) {
        message = "not Jinx at the Sphinx's CD, nor the game as its installer left it";
        return false;
    }
    if (addParts(plan, parts) == 0) {
        message = "its files are being copied already";
        return false;
    }
    noteImport(plan);
    return true;
}

// The game plays its drive D: from the cd folder (host/game_process.cpp),
// and stops at once without Mummy_01.MMF (running.md).
std::string missingParts(const stdfs::path &dir) {
    const std::string cd = kCdFolder;
    if (fs::findFile(dir, cd + kCdMarker) && fs::findFile(dir, cd + kFirstFilms))
        return {};
    return "Jinx at the Sphinx reads its CD's pictures, sounds and films as it plays, and they aren't here.";
}

std::vector<FileCheck> gameFileChecks(const stdfs::path &dir) {
    std::vector<GameVariant> fallback = kWholeRelease;
    fallback[0].description = kFallback[0].description;
    for (FileSignature &file : fallback[0].files)
        file = {file.name, "", -1};
    std::vector<FileCheck> checks = releaseChecks(kWholeRelease, fallback, kJinxId, dir);
    // The program and the logos aren't resource files; Mummy.MMQ, which
    // this CD hasn't, isn't asked for.
    const FileTest opens = opensTest<ResourceFile>();
    for (FileCheck &check : checks) {
        if (text::hasSuffixIgnoreCase(check.name, ".exe") || text::hasSuffixIgnoreCase(check.name, ".avi"))
            continue;
        check.test = [size = check.test, opens](const stdfs::path &file) {
            if (size)
                if (std::string wrong = size(file); !wrong.empty())
                    return wrong;
            return opens(file);
        };
    }
    return checks;
}

} // namespace reluva::scoobydoo
