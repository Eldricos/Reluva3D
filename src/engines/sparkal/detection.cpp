// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Streets of SimCity, and importing it from its CD or an
// install (docs/engines/sparkal/games/streets/systems/game-files.md).

#include "engines/sparkal/detection.h"

#include "common/fs.h"
#include "engines/sparkal/formats/max.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <optional>
#include <system_error>

namespace reluva::sparkal {

namespace {

// By the program, the same file on the CD and in an install
// (systems/game-files.md); whether the CD's data is beside it is
// missingCd's to say.
const std::vector<GameVariant> kVariants = {
    {kStreetsId,
     "Streets of SimCity (English 1.0)",
     "en",
     "windows",
     {{"Streets.exe", "0b847a097de5e1727bf989b8cd4eb380", 3400192}}},
};

// The same game by its program's name alone, for releases not in
// kVariants: used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kStreetsId, "Streets of SimCity (unknown release)", "", "windows", {{"Streets.exe", "", -1}}},
};

// The CD's folders the game reads, spelt as the program spells them
// (its strings "bmp\", "geo\", "x\ups\wave.smk"...). The CD's others are
// its installer, DirectX, its autorun menu and programs of other firms.
constexpr std::array<const char *, 11> kCdFolders = {"bmp",       "cities", "fonts", "games",   "geo", "help",
                                                     "scenarios", "smk",    "sound", "weapons", "x"};

// Files only the CD has, without which the game can't start: its 3D
// models and its opening movie.
constexpr std::array<const char *, 4> kCdOnly = {"geo/SIM3D1.MAX", "geo/SIM3D2.MAX", "geo/SIM3D3.MAX", "smk/intro.smk"};

// The installer's own log, for its uninstaller.
constexpr const char *kUninstallLog = "DeIsL1.isu";

uint64_t sizeOf(const std::filesystem::path &p) {
    std::error_code ec;
    const auto n = std::filesystem::file_size(p, ec);
    return ec ? 0 : uint64_t(n);
}

const ImportPlan::File *planned(const ImportPlan &plan, const std::string &to) {
    const auto it = std::find_if(plan.files.begin(), plan.files.end(),
                                 [&](const ImportPlan::File &f) { return text::equalsIgnoreCase(f.to, to); });
    return it == plan.files.end() ? nullptr : &*it;
}

void add(ImportPlan &plan, const std::filesystem::path &from, const std::string &to) {
    if (!planned(plan, to))
        plan.files.push_back({from, to, sizeOf(from), std::nullopt, std::nullopt});
}

bool isInstall(const std::filesystem::path &dir) {
    return fs::findFile(dir, "Streets.exe").has_value();
}

bool isCd(const std::filesystem::path &dir) {
    return fs::findFile(dir, "exe/Streets.exe") && fs::findFile(dir, "geo/SIM3D1.MAX");
}

// The plan's files as detection sees a folder's: each by where it's to go.
FileLookup planLookup(const ImportPlan &plan) {
    return [&plan](const std::string &name) -> std::optional<FoundFile> {
        const ImportPlan::File *f = planned(plan, name);
        if (!f)
            return std::nullopt;
        const std::filesystem::path from = f->from;
        return FoundFile{f->size, [from] { return fs::md5File(from, kDetectionHashBytes); }};
    };
}

} // namespace

std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, dir);
    return found.empty() ? detectFromTable(engineId, kFallback, dir) : found;
}

bool knownRelease(const std::filesystem::path &dir) {
    return !detectFromTable(kStreetsId, kVariants, dir).empty();
}

std::string missingCd(const std::filesystem::path &dir) {
    if (std::all_of(kCdOnly.begin(), kCdOnly.end(), [&](const char *name) { return fs::findFile(dir, name); }))
        return {};
    return "Streets of SimCity reads its 3D models and movies from its CD as it runs, and they aren't here: "
           "import the game with its CD, which copies them beside the program.";
}

std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir) {
    std::vector<FileCheck> checks;
    if (knownRelease(dir)) {
        GameVariant whole = kVariants[0];
        whole.files = releaseFiles();
        for (FileSignature &file : whole.files)
            if (text::equalsIgnoreCase(file.name, "Streets.exe"))
                file.md5 = kVariants[0].files[0].md5;
        checks = releaseChecks({whole}, kStreetsId, dir);
    } else {
        checks.push_back({"Streets.exe", {}});
        checks.push_back({"SMACKW32.DLL", {}});
        for (const char *name : kCdOnly)
            checks.push_back({name, {}});
    }
    const FileTest opens = opensTest<MaxFile>();
    for (FileCheck &check : checks)
        if (text::hasSuffixIgnoreCase(check.name, ".MAX"))
            check.test = [size = check.test, opens](const std::filesystem::path &file) {
                if (size)
                    if (std::string wrong = size(file); !wrong.empty())
                        return wrong;
                return opens(file);
            };
    return checks;
}

std::vector<GamePart> findGameParts(const std::filesystem::path &dir) {
    std::vector<GamePart> parts;
    auto look = [&](const std::filesystem::path &d) {
        if (isInstall(d))
            parts.push_back({GamePart::kInstall, d});
        if (isCd(d))
            parts.push_back({GamePart::kCd, d});
    };
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec))
        return parts;
    look(dir);
    std::vector<std::filesystem::path> children;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec))
        if (entry.is_directory(ec))
            children.push_back(entry.path());
    std::sort(children.begin(), children.end(), [](const auto &a, const auto &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    for (const auto &child : children)
        look(child);
    std::vector<GamePart> unique;
    for (const GamePart &p : parts)
        if (std::none_of(unique.begin(), unique.end(), [&](const GamePart &u) { return u.kind == p.kind; }))
            unique.push_back(p);
    // The install's files go first, as they're the player's (their careers,
    // their cities) where both have one.
    std::stable_sort(unique.begin(), unique.end(),
                     [](const GamePart &a, const GamePart &b) { return a.kind < b.kind; });
    return unique;
}

void addPartToImport(ImportPlan &plan, const GamePart &part) {
    if (part.kind == GamePart::kInstall) {
        for (const std::string &rel : fs::listFiles(part.dir))
            if (!text::equalsIgnoreCase(rel, kUninstallLog))
                add(plan, part.dir / rel, rel);
        return;
    }
    // The installer copies the CD's exe folder to the install's top.
    const std::filesystem::path exe = *fs::findDirectory(part.dir, "exe");
    for (const std::string &rel : fs::listFiles(exe))
        add(plan, exe / rel, rel);
    for (const char *folder : kCdFolders) {
        const std::optional<std::filesystem::path> found = fs::findDirectory(part.dir, folder);
        if (!found)
            continue;
        for (const std::string &rel : fs::listFiles(*found))
            add(plan, *found / rel, std::string(folder) + "/" + rel);
    }
}

void noteImport(ImportPlan &plan) {
    plan.notes.clear();
    plan.incomplete.clear();
    const std::vector<DetectedGame> known = detectFromTable(plan.game.engineId, kVariants, planLookup(plan));
    const std::vector<DetectedGame> named =
        known.empty() ? detectFromTable(plan.game.engineId, kFallback, planLookup(plan)) : known;
    if (!named.empty())
        plan.game = named[0];

    const bool program = planned(plan, "Streets.exe") != nullptr;
    if (!program)
        plan.notes.push_back("Streets of SimCity's program isn't here: add its CD (or a copy of it), or the folder "
                             "it was installed to (the one with Streets.exe).");
    std::vector<std::string> missing;
    for (const char *name : kCdOnly)
        if (!planned(plan, name))
            missing.emplace_back(name);
    if (missing.size() == kCdOnly.size()) {
        plan.notes.push_back("The CD's data isn't here: add the CD (or a copy of it). The game reads its 3D "
                             "models, movies and radio from it, and can't run without it.");
    } else if (!missing.empty()) {
        std::string list;
        for (size_t i = 0; i < missing.size(); i++)
            list += (i ? ", " : "") + missing[i];
        plan.notes.push_back("From the CD, not found: " + list + ". The CD's copy may be incomplete.");
    }
    if (!program)
        plan.incomplete = "Add Streets of SimCity's CD, or the folder it was installed to, to import it.";
    else if (!missing.empty())
        plan.incomplete = "Add Streets of SimCity's CD (or a copy of it) to import it: the game can't start "
                          "without its models and opening movie.";
    if (plan.notes.empty() && known.empty())
        plan.notes.push_back("Not a release Reluva knows: it may not run as it should.");
    if (plan.notes.empty())
        plan.notes.push_back("The game's files and its CD's: everything the game needs.");
}

} // namespace reluva::sparkal
