// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/detection.h"

#include "common/fs.h"
#include "common/verify.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

namespace {

std::vector<GameVariant> variants(const std::vector<Release> &releases) {
    std::vector<GameVariant> out;
    for (const Release &release : releases) {
        GameVariant variant{kGameId, std::string(kTitle) + " (" + release.version + ")", release.language, "dos", {}};
        for (const ReleaseFile &file : release.files)
            variant.files.push_back({file.name, file.startMd5, file.size});
        out.push_back(std::move(variant));
    }
    return out;
}

} // namespace

const std::vector<Release> &releases() {
    // DETECTIV.DAT, HALLFAME.DAT and SAVEGAME.DAT aren't here, as the game
    // writes them, nor its installer and that one's files, as it needs none.
    static const std::vector<Release> kReleases = {
        {"1.1",
         "en",
         {{kProgram, 119257, "7142069cf67f9808c3fd76f57d4d23ae", "7a9c0d1ad2785a5ae860d84e33b53cff"},
          {"CAR4.DAT", 119946, "f1065810f15a63810f046e6c1b1f2678", "410efae41a4c91908fe5d0314a20fef4"},
          {"COUNTRY.DAT", 305267, "83c0733e5a0bbc135cac6d0891aac0ae", "842496a8b6c6dbcd1e14ad58ae7b45d3"},
          {"DOSSIERS.DAT", 18076, "0074abc57b0caed81ac54f7af4416040", "2bdf30421cb1476072a82b5ccd6bbec2"},
          {"BUBBLE.DAT", 570, "4ca3f94ca3c174c2cf1a33444e0395c6", "4ca3f94ca3c174c2cf1a33444e0395c6"},
          {"IBM_SND.DAT", 10383, "bbbbe4920f0ef5bfbd6dcaba197553ab", "1b86456cc799164a1f80c0beae427b8c"},
          {"DIGISND1.DAT", 11995, "c899e59a3cc8d8d09cc441780e29d96f", "47520b960bf962bc5c29ccdec49b45bf"},
          {"DIGISND2.DAT", 93975, "a4aa35e73a8dbe8355fcb587755bc08d", "1a2e765a3096a12680178246d7015e16"},
          {"MIDISND.DAT", 14038, "42aa0ee2be2b265476937d17cd847a63", "755c15ea70bb144ba6d50ea3e55d5ccb"}},
         {.dataSegment = 0x17d6,
          .pointerSegment = 0x1771,
          .beepSegment = 0x1793,
          .beep = 8,
          .font = 0x3aea,
          .palette = 0x435e,
          .titleGlow = 0x154,
          .titleAnimation = 0x14bc,
          .labAnimation = 0x1967,
          .loungeAnimations = {0x1762, 0x1845, 0x1924},
          .promotions = 0x3b8,
          .texts = {{Text::kAbout, 0x1ee4},
                    {Text::kCopyright, 0x1a5},
                    {Text::kWhere, 0xf0},
                    {Text::kLeave, 0x2014},
                    {Text::kYes, 0x4985},
                    {Text::kNo, 0x4989},
                    {Text::kPressAnyKey, 0x42c4},
                    {Text::kMouseMode, 0x1ea0},
                    {Text::kKeyboardMode, 0x1ebb},
                    {Text::kSoundOn, 0x1ece},
                    {Text::kSoundOff, 0x1ed8},
                    {Text::kWelcome, 0x3218},
                    {Text::kNoOpenings, 0x32a6},
                    {Text::kAssignments, 0x3250},
                    {Text::kEnterName, 0x332e},
                    {Text::kCriminal, 0x35cc},
                    {Text::kRetired, 0x3656},
                    {Text::kOnFile, 0x34b5},
                    {Text::kDownTheHall, 0x34ef},
                    {Text::kOnFloor, 0x34fe},
                    {Text::kHired, 0x3386},
                    {Text::kCheckIn, 0x33ce},
                    {Text::kFormHeading, 0x3488},
                    {Text::kForm, 0x351c},
                    {Text::kCrook, 0x35b8},
                    {Text::kOtherCrook, 0x35c1},
                    {Text::kShortcut, 0x350f},
                    {Text::kNotOnRoster, 0x2558},
                    {Text::kApplicants, 0x2594},
                    {Text::kCheckInByKeys, 0x2608},
                    {Text::kCheckInByMouse, 0x2674},
                    {Text::kNewAgent, 0x26d4},
                    {Text::kDutyRoster, 0x2532},
                    {Text::kFameEmpty, 0x208c},
                    {Text::kRosterTitle, 0x1f18},
                    {Text::kRosterPage, 0x1fd4},
                    {Text::kNameColumn, 0x1f2e},
                    {Text::kRankColumn, 0x1f34},
                    {Text::kCasesColumn, 0x1f3a},
                    {Text::kFloorColumn, 0x1f40},
                    {Text::kHasCase, 0x1fdf},
                    {Text::kNoAgents, 0x1feb},
                    {Text::kHome, 0x276c}},
          .textGroups = {{TextGroup::kFloors, {0x2060, 4}},
                         {TextGroup::kNobodyHere, {0x2548, 4}},
                         {TextGroup::kGreetings, {0x2550, 4}},
                         {TextGroup::kChronoskimmer, {0x273e, 4}},
                         {TextGroup::kFloorAgents, {0x3514, 4}},
                         {TextGroup::kRosterButtons, {0x1fcc, 4}},
                         {TextGroup::kSuspects, {0x115a, 16, 8}}}}},
    };
    return kReleases;
}

const Release *findRelease(const std::vector<Release> &releases, const std::filesystem::path &dir) {
    const std::vector<GameVariant> table = variants(releases);
    for (size_t i = 0; i < releases.size(); ++i)
        if (!detectFromTable("carmen", {table[i]}, dir).empty())
            return &releases[i];
    return nullptr;
}

std::vector<DetectedGame> detectIn(const std::vector<Release> &releases, const std::filesystem::path &dir) {
    return detectFromTable("carmen", variants(releases), dir);
}

Error verify(const std::vector<Release> &releases, const std::filesystem::path &dir) {
    std::vector<FileCheck> checks = releaseChecks(variants(releases), kGameId, dir);
    for (FileCheck &check : checks)
        check.test = [&releases, name = check.name, start = check.test](const std::filesystem::path &path) {
            if (std::string problem = start(path); !problem.empty())
                return problem;
            const auto md5 = fs::md5File(path, 0);
            const bool whole = std::ranges::any_of(releases, [&](const Release &release) {
                return std::ranges::any_of(
                    release.files, [&](const ReleaseFile &file) { return file.name == name && file.md5 == md5; });
            });
            return std::string(whole ? "" : "its contents are damaged");
        };
    return verifyFiles(dir, checks);
}

} // namespace reluva::carmen
