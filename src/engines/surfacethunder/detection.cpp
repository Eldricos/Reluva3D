// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Battleship: Surface Thunder, and importing it from its CD or
// an install (docs/engines/surfacethunder/systems/game-files.md).

#include "engines/surfacethunder/detection.h"

#include "common/fs.h"
#include "common/installshield.h"
#include "common/text.h"

#include <algorithm>
#include <memory>
#include <system_error>

namespace reluva::surfacethunder {

namespace {

// By the game's program and its menus' and tuning archive, as setup
// installs them.
const std::vector<GameVariant> kVariants = {
    {kGameId,
     "Battleship: Surface Thunder (English 1.0)",
     "en",
     "windows",
     {{"Battleship2.exe", "89b97df1834ce0473b58a3012c6b0b63", 622592},
      {"Data.mgf", "65b7ab6a1b4613c32057276f83fe42d2", 580038}}},
};

// The same game by its files' names alone, for releases not in kVariants:
// used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Battleship: Surface Thunder (unknown release)",
     "",
     "windows",
     {{"Battleship2.exe", "", -1}, {"Data.mgf", "", -1}}},
};

// The CD's archives, which the game reads from the CD and setup leaves there.
const std::vector<std::string> kResources = {"MOVIES.MGF", "MUSIC.MGF"};

std::vector<std::string> listTree(const std::filesystem::path &dir) {
    std::vector<std::string> out;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(dir, ec);
         !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (it->is_regular_file(ec))
            out.push_back(std::filesystem::relative(it->path(), dir, ec).generic_string());
    }
    std::sort(out.begin(), out.end(),
              [](const std::string &a, const std::string &b) { return fs::windowsNameLess(a, b); });
    return out;
}

uint64_t sizeOf(const std::filesystem::path &p) {
    std::error_code ec;
    const auto n = std::filesystem::file_size(p, ec);
    return ec ? 0 : uint64_t(n);
}

bool planned(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [&](const ImportPlan::File &f) { return text::equalsIgnoreCase(f.to, to); });
}

bool isInstall(const std::filesystem::path &dir) {
    return fs::findFile(dir, "Battleship2.exe") && fs::findFile(dir, "Data.mgf");
}

bool hasResources(const std::filesystem::path &dir) {
    return std::any_of(kResources.begin(), kResources.end(),
                       [&](const std::string &name) { return fs::findFile(dir, "RESOURCE/" + name).has_value(); });
}

// The CD's cabinet, if `dir` has one holding the game's program.
std::shared_ptr<InstallShieldCabinet> gameCabinet(const std::filesystem::path &dir) {
    const auto header = fs::findFile(dir, "DATA1.HDR");
    if (!header)
        return nullptr;
    auto cabinet = std::make_shared<InstallShieldCabinet>();
    if (readInstallShieldCabinet(*header, *cabinet))
        return nullptr;
    const bool hasGame = std::any_of(cabinet->groups.begin(), cabinet->groups.end(), [&](const InstallShieldGroup &g) {
        return cabinet->find(g, "Battleship2.exe") >= 0;
    });
    return hasGame ? cabinet : nullptr;
}

} // namespace

std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, dir);
    return found.empty() ? detectFromTable(engineId, kFallback, dir) : found;
}

std::vector<GamePart> findGameParts(const std::filesystem::path &dir) {
    std::vector<GamePart> parts;
    auto look = [&](const std::filesystem::path &d) {
        if (isInstall(d))
            parts.push_back({GamePart::kInstall, d});
        if (gameCabinet(d))
            parts.push_back({GamePart::kCabinet, d});
        if (hasResources(d))
            parts.push_back({GamePart::kResource, d});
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
    // An install before the cabinet, so that its files are the ones copied.
    std::stable_sort(unique.begin(), unique.end(),
                     [](const GamePart &a, const GamePart &b) { return a.kind < b.kind; });
    return unique;
}

bool addPartToImport(ImportPlan &plan, const GamePart &part) {
    switch (part.kind) {
    case GamePart::kInstall:
        for (const std::string &rel : listTree(part.dir))
            if (!planned(plan, rel))
                plan.files.push_back({part.dir / rel, rel, sizeOf(part.dir / rel), std::nullopt, std::nullopt});
        return true;
    case GamePart::kCabinet: {
        // A plan has only one cabinet.
        if (plan.cabinet)
            return true;
        const std::shared_ptr<InstallShieldCabinet> cabinet = gameCabinet(part.dir);
        if (!cabinet)
            return false;
        plan.cabinet = cabinet;
        for (const InstallShieldGroup &g : cabinet->groups)
            for (size_t i = g.first; i <= g.last && i < cabinet->files.size(); ++i) {
                const InstallShieldFile &f = cabinet->files[i];
                if (!f.path.empty() && cabinet->reachable(i) && !planned(plan, f.path))
                    plan.files.push_back({cabinet->header, f.path, f.size, std::nullopt, i});
            }
        return true;
    }
    case GamePart::kResource:
        for (const std::string &name : kResources)
            if (const auto file = fs::findFile(part.dir, "RESOURCE/" + name);
                file && !planned(plan, kResourceFolder + name))
                plan.files.push_back({*file, kResourceFolder + name, sizeOf(*file), std::nullopt, std::nullopt});
        return true;
    }
    return false;
}

void noteImport(ImportPlan &plan) {
    plan.notes.clear();
    if (!planned(plan, "Battleship2.exe") || !planned(plan, "Data.mgf"))
        plan.notes.push_back("The game's own files aren't here: add its CD (or a copy of it), or the folder it "
                             "was installed to (the one with Battleship2.exe).");
    std::vector<std::string> missing;
    for (const std::string &name : kResources)
        if (!planned(plan, kResourceFolder + name))
            missing.push_back(name);
    if (missing.size() == kResources.size())
        plan.notes.push_back("The CD's RESOURCE folder isn't here: add the CD (or a copy of it). The game plays "
                             "its movies and music from it, and won't start without it.");
    else if (!missing.empty())
        plan.notes.push_back("From the CD's RESOURCE folder, not found: " + missing[0] +
                             ". The CD's copy may be incomplete.");
    if (plan.notes.empty())
        plan.notes.push_back("The game's files and its CD's: everything the game needs.");
}

} // namespace reluva::surfacethunder
