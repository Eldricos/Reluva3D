// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising the engine's games, and importing Wheel of Fortune 2003 from
// its CD (docs/engines/artech/games/wof2003/systems/game-files.md).

#include "engines/artech/detection.h"

#include "common/fs.h"
#include "common/installshield.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <memory>

namespace reluva::artech {

namespace {

// By the program and the biggest data archive, which only the CD has: the
// install leaves Data/ there, so only an import of the CD is recognised.
const std::vector<GameVariant> kVariants = {
    {kWof2003,
     "Wheel of Fortune 2003 (English)",
     "en",
     "windows",
     {{"Wheel3.exe", "ee5b48b6e0add5ac18d184f04ded0ebf", 565248},
      {"Data/wheel.dat", "7a9441d9862d7263ed4d6c46399fd8e0", 105907440}}},
};

// The same by the files' names alone, used only when nothing in
// kVariants matches.
const std::vector<GameVariant> kFallback = {
    {kWof2003,
     "Wheel of Fortune 2003 (unknown release)",
     "",
     "windows",
     {{"Wheel3.exe", "", -1}, {"Data/wheel.dat", "", -1}, {"Data/menus.dat", "", -1}}},
};

// The program as the English CD's data1.hdr records it: its size, and the
// MD5 of the whole file.
constexpr uint64_t kProgramSize = 565248;
constexpr const char *kProgramMd5 = "852cadee71a582444da113b4fdf45990";

// The setup's groups that are the game's, by their names in data1.hdr:
// the program, the puzzles, the movies, the data archives, the read-me.
constexpr std::array kGameGroups = {"Program Executable Files", "Questions", "Videos", "Data Files", "Help Files"};

// In the program's group, but Infogrames' product registration, not the game.
constexpr const char *kRegistration = "INF1.exe";

std::string hex(const std::array<uint8_t, 16> &md5) {
    std::string out;
    for (uint8_t byte : md5)
        out += text::format("%02x", byte);
    return out;
}

} // namespace

std::vector<DetectedGame> detectGames(const std::string &engineId, const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, dir);
    return found.empty() ? detectFromTable(engineId, kFallback, dir) : found;
}

std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source) {
    const auto header = fs::findFile(source, "data1.hdr");
    if (!header)
        return {};
    auto cabinet = std::make_shared<InstallShieldCabinet>();
    if (readInstallShieldCabinet(*header, *cabinet))
        return {};
    std::vector<InstallShieldGroup> groups;
    for (const InstallShieldGroup &g : cabinet->groups)
        if (std::any_of(kGameGroups.begin(), kGameGroups.end(),
                        [&](const char *name) { return text::equalsIgnoreCase(g.name, name); }))
            groups.push_back(g);
    long program = -1;
    for (const InstallShieldGroup &g : groups)
        if (program < 0)
            program = cabinet->find(g, "Wheel3.exe");
    if (program < 0)
        return {};

    const InstallShieldFile &exe = cabinet->files[size_t(program)];
    const bool known = exe.size == kProgramSize && hex(exe.md5) == kProgramMd5;
    ImportPlan plan;
    plan.game = {engineId, kWof2003, known ? kVariants[0].description : kFallback[0].description,
                 known ? kVariants[0].language : kFallback[0].language, "windows"};
    plan.cabinet = cabinet;
    plan.addPatchLabel.clear();
    plan.addFolderLabel.clear();

    std::vector<std::string> missing;
    for (const InstallShieldGroup &g : groups)
        for (size_t i = g.first; i <= g.last && i < cabinet->files.size(); ++i) {
            const InstallShieldFile &f = cabinet->files[i];
            if (f.path.empty() || text::equalsIgnoreCase(f.path, kRegistration))
                continue;
            if (!cabinet->reachable(i)) {
                missing.push_back(f.path);
                continue;
            }
            // Loose on the CD: copied as it is; else out of the cabinet.
            if (const auto loose = cabinet->looseFile(i))
                plan.files.push_back({*loose, f.path, f.size, std::nullopt, std::nullopt});
            else
                plan.files.push_back({*header, f.path, f.size, std::nullopt, i});
        }

    const auto planned = [&](std::string_view path) {
        return std::any_of(plan.files.begin(), plan.files.end(),
                           [&](const ImportPlan::File &f) { return text::equalsIgnoreCase(f.to, path); });
    };
    if (!planned("Wheel3.exe") || !planned("Data/wheel.dat") || !planned("Data/menus.dat")) {
        plan.files.clear();
        plan.notes.push_back("This copy of the Wheel of Fortune 2003 CD is missing the game's own files "
                             "(Wheel3.exe, or the Data folder): it can't be imported from it.");
        return {plan};
    }
    if (!known)
        plan.notes.push_back("Not the English release Reluva knows: it may not play as it should.");
    if (!missing.empty()) {
        std::string list;
        for (size_t i = 0; i < missing.size() && i < 4; ++i)
            list += (i ? ", " : "") + missing[i];
        if (missing.size() > 4)
            list += ", ...";
        plan.notes.push_back(text::format("%zu of the files the CD's setup lists aren't in this copy of it (%s): the "
                                          "import goes on without them.",
                                          missing.size(), list.c_str()));
    }
    if (plan.notes.empty())
        plan.notes.push_back("The CD's files: everything the game needs, to run without the CD.");
    return {plan};
}

} // namespace reluva::artech
