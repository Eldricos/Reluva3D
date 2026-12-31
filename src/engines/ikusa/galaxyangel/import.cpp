// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/import.h"

#include "engines/ikusa/galaxyangel/release.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <utility>

namespace reluva::ikusa::galaxyangel {

namespace {

// Setup's names for the groups of files that are the game's.
constexpr const char *kProgramGroup = "ｱﾌﾟﾘｹｰｼｮﾝ実行可能ﾌｧｲﾙ"; // "application executables": all but the two below
constexpr const char *kVoiceGroup = "ボイス";
constexpr std::array<const char *, 2> kMovieGroups = {"ムービー（高品質）", "ムービー（通常）"}; // high quality, normal

const ImportPlan::Choice kMovieChoice = {"Movies", {"640 x 480", "320 x 240 (Smaller Files)"}, 0};

constexpr int kVoiceDisc = 2;

// Which CD a volume of the cabinet is on; CD 2's own has no files in it.
int discOfVolume(size_t volume) {
    return volume <= 2 ? 1 : int(volume) - 1;
}

const InstallShieldGroup *groupNamed(const InstallShieldCabinet &cabinet, const char *name) {
    const auto it = std::find_if(cabinet.groups.begin(), cabinet.groups.end(),
                                 [&](const InstallShieldGroup &g) { return g.name == name; });
    return it == cabinet.groups.end() ? nullptr : &*it;
}

// The indexes of the group's files.
std::vector<size_t> filesOf(const InstallShieldCabinet &cabinet, const char *group) {
    std::vector<size_t> out;
    if (const InstallShieldGroup *g = groupNamed(cabinet, group))
        for (size_t i = g->first; i <= g->last && i < cabinet.files.size(); ++i)
            if (!cabinet.files[i].path.empty())
                out.push_back(i);
    return out;
}

// Whether it's this game's installer: the files its release is known by are
// there with their sizes. What detection checks of them can't be seen
// until they're unpacked.
bool isTheGames(const InstallShieldCabinet &cabinet) {
    const InstallShieldGroup *group = groupNamed(cabinet, kProgramGroup);
    const std::vector<FileSignature> &files = variants().front().files;
    return group && std::all_of(files.begin(), files.end(), [&](const FileSignature &sig) {
               const long i = cabinet.find(*group, sig.name);
               return i >= 0 && cabinet.files[size_t(i)].size == uint64_t(sig.size);
           });
}

bool planned(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
}

// "CD 2", "CD 2 and CD 4", "CD 2, CD 3 and CD 4".
std::string listOf(const std::set<int> &discs) {
    std::string out;
    for (auto it = discs.begin(); it != discs.end(); ++it) {
        if (it != discs.begin())
            out += std::next(it) == discs.end() ? " and " : ", ";
        out += "CD " + std::to_string(*it);
    }
    return out;
}

// The plan's files from the cabinet as far as its volumes are found, with
// the voices it has, and what it still needs.
void makePlan(ImportPlan &plan) {
    const InstallShieldCabinet &cabinet = *plan.cabinet;
    std::erase_if(plan.files, [](const ImportPlan::File &f) { return f.cabinetFile.has_value(); });
    std::set<int> wanted;
    const auto take = [&](const char *group, const std::string &folder) {
        for (const size_t i : filesOf(cabinet, group)) {
            const InstallShieldFile &f = cabinet.files[i];
            if (cabinet.reachable(i)) {
                plan.files.push_back({cabinet.header.path, folder + f.path, f.size, std::nullopt, i});
                continue;
            }
            for (size_t v = f.volume; v <= size_t(f.volume) + (f.split ? 1 : 0); ++v)
                if (v >= cabinet.volumes.size() || cabinet.volumes[v].file.path.empty())
                    wanted.insert(discOfVolume(v));
        }
    };
    take(kProgramGroup, "");
    take(kMovieGroups[plan.choice ? plan.choice->chosen : 0], kDataFolder);
    for (const size_t i : filesOf(cabinet, kVoiceGroup))
        if (!planned(plan, kDataFolder + cabinet.files[i].path))
            wanted.insert(kVoiceDisc);
    plan.incomplete =
        wanted.empty() ? "" : "To import it, add " + listOf(wanted) + ": the folder of each, or its image.";
}

// Adds the voices `disc` has that the plan hasn't; how many.
int addVoices(ImportPlan &plan, const InstallShieldCabinet &cabinet, const GameDisc &disc) {
    int added = 0;
    for (const size_t i : filesOf(cabinet, kVoiceGroup)) {
        const InstallShieldFile &voice = cabinet.files[i];
        const std::string to = kDataFolder + voice.path;
        const auto file = disc.find(voice.path);
        if (!file || file->size != voice.size || planned(plan, to))
            continue;
        plan.files.emplace_back(*file, to);
        ++added;
    }
    return added;
}

int addDiscs(ImportPlan &plan, const std::vector<GameDisc> &discs) {
    auto cabinet = std::make_shared<InstallShieldCabinet>(*plan.cabinet);
    int added = 0;
    for (const GameDisc &disc : discs)
        added += findInstallShieldVolumes(*cabinet, disc) + addVoices(plan, *cabinet, disc);
    plan.cabinet = std::move(cabinet);
    makePlan(plan);
    return added;
}

std::vector<GameDisc> discsIn(const std::filesystem::path &source) {
    return gameDiscsIn(source, IsoImage::Names::kPrimary, text::CodePage::kJapanese);
}

} // namespace

std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source) {
    const std::vector<GameDisc> discs = discsIn(source);
    for (const GameDisc &first : discs) {
        auto cabinet = std::make_shared<InstallShieldCabinet>();
        if (readInstallShieldCabinet(first, "data1.hdr", *cabinet, text::CodePage::kJapanese) || !isTheGames(*cabinet))
            continue;
        const GameVariant &release = variants().front();
        ImportPlan plan;
        plan.game = {engineId, release.gameId, release.description, release.language, release.platform};
        plan.cabinet = std::move(cabinet);
        plan.choice = kMovieChoice;
        plan.notes = {"The game is on CD 1, its voices on CD 2 and its movies on CD 3 and CD 4, the smaller ones on "
                      "CD 3 alone.",
                      "The game plays as far as its first conversation so far, without its movies."};
        plan.addPatchLabel.clear();
        plan.addFolderLabel = "Add Other Disc...";
        plan.addFolderTooltip = "The folder of another of the game's CDs (or of a copy), or one with the CDs' images";
        addDiscs(plan, discs);
        return {plan};
    }
    return {};
}

bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) {
    if (!plan.cabinet || addDiscs(plan, discsIn(source)) == 0) {
        message = "not one of Galaxy Angel's CDs, or one that's been added already";
        return false;
    }
    return true;
}

void chooseInImport(ImportPlan &plan, size_t option) {
    if (!plan.cabinet || !plan.choice || option >= kMovieGroups.size())
        return;
    plan.choice->chosen = option;
    makePlan(plan);
}

} // namespace reluva::ikusa::galaxyangel
