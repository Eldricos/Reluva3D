// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/kotor/import.h"

#include "common/fs.h"
#include "common/installshield.h"
#include "engines/odyssey/kotor/detection.h"

#include <memory>

namespace reluva::odyssey::kotor {

namespace {

// The group setup installs the game from: on the US CDs "SWCABS US", one of
// 16, and the only one with the game's files (formats/files.md). Other
// releases' may be named for theirs, so it's found by what it holds.
const InstallShieldGroup *gameGroup(const InstallShieldCabinet &cabinet) {
    for (const InstallShieldGroup &group : cabinet.groups)
        if (cabinet.find(group, "swkotor.exe") >= 0 && cabinet.find(group, "chitin.key") >= 0)
            return &group;
    return nullptr;
}

// The release the group installs: one whose files it holds at their sizes,
// else one of the others by their names. The header's MD5s are of whole
// files, so detection's of their starts can't be checked.
const GameVariant *releaseOf(const InstallShieldCabinet &cabinet, const InstallShieldGroup &group) {
    for (const auto *table : {&releases(), &otherReleases()})
        for (const GameVariant &release : *table) {
            bool all = true;
            for (const FileSignature &sig : release.files) {
                const long i = cabinet.find(group, sig.name);
                all = all && i >= 0 && (sig.size < 0 || cabinet.files[size_t(i)].size == uint64_t(sig.size));
            }
            if (all)
                return &release;
        }
    return nullptr;
}

// The plan's files, the group's whole, as setup installs it. While any of
// them is in a volume not found yet, the plan waits for the CDs that hold
// them: every volume not found, since the group's files run through all.
void planCabinet(ImportPlan &plan, const std::shared_ptr<const InstallShieldCabinet> &cabinet,
                 const InstallShieldGroup &group) {
    plan.cabinet = cabinet;
    plan.files.clear();
    bool reachable = true;
    for (size_t i = group.first; i <= group.last && i < cabinet->files.size(); ++i) {
        const InstallShieldFile &f = cabinet->files[i];
        if (f.path.empty())
            continue;
        plan.files.push_back({cabinet->header, f.path, f.size, std::nullopt, i});
        reachable = reachable && cabinet->reachable(i);
    }
    std::string wanted;
    for (size_t v = 1; !reachable && v < cabinet->volumes.size(); ++v)
        if (cabinet->volumes[v].path.empty())
            wanted += (wanted.empty() ? "" : ", ") + cabinet->volumeName(int(v));
    plan.incomplete = wanted.empty() ? ""
                                     : "The game goes on onto its other CDs: add each with \"Add Other Disc...\" (the "
                                       "CD, or a copy of its files). Still to be found: " +
                                           wanted + ".";
}

} // namespace

std::vector<ImportPlan> planImport(const std::filesystem::path &source) {
    std::error_code ec;
    const std::filesystem::path dir = std::filesystem::is_directory(source, ec) ? source : source.parent_path();
    const auto header = fs::findFile(dir, "data1.hdr");
    if (!header)
        return {};
    auto cabinet = std::make_shared<InstallShieldCabinet>();
    if (readInstallShieldCabinet(*header, *cabinet))
        return {};
    const InstallShieldGroup *group = gameGroup(*cabinet);
    const GameVariant *release = group ? releaseOf(*cabinet, *group) : nullptr;
    if (!release)
        return {};
    ImportPlan plan;
    plan.game = {"odyssey", release->gameId, release->description, release->language, release->platform};
    planCabinet(plan, cabinet, *group);
    plan.addPatchLabel.clear();
    plan.addFolderLabel = "Add Other Disc...";
    plan.addFolderTooltip = "Copy another of the game's CDs too (the CD, or a copy of its files)";
    return {plan};
}

bool addToImport(ImportPlan &plan, const std::filesystem::path &folder, std::string &message) {
    const InstallShieldGroup *group = plan.cabinet ? gameGroup(*plan.cabinet) : nullptr;
    if (!group) {
        message = "not a file Reluva can use for this game";
        return false;
    }
    auto cabinet = std::make_shared<InstallShieldCabinet>(*plan.cabinet);
    std::error_code ec;
    const std::filesystem::path dir = std::filesystem::is_directory(folder, ec) ? folder : folder.parent_path();
    if (findInstallShieldVolumes(*cabinet, dir) == 0) {
        for (size_t v = 1; v < cabinet->volumes.size(); ++v)
            if (!cabinet->volumes[v].path.empty() && fs::findFile(dir, cabinet->volumeName(int(v)))) {
                message = "this CD, with " + cabinet->volumeName(int(v)) + ", is added already";
                return false;
            }
        std::string wanted;
        for (size_t v = 1; v < cabinet->volumes.size(); ++v)
            if (cabinet->volumes[v].path.empty())
                wanted += (wanted.empty() ? "" : ", ") + cabinet->volumeName(int(v));
        message = wanted.empty() ? "the game's CDs are all added already"
                                 : "not another of the game's CDs: none of " + wanted + " is here";
        return false;
    }
    // The copy's groups are the plan's, so its group is found again in it.
    planCabinet(plan, cabinet, *gameGroup(*cabinet));
    return true;
}

} // namespace reluva::odyssey::kotor
