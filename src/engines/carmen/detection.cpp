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
          .scenes = {{Scene::kTitle, {0x14bc}},
                     {Scene::kLab, {0x1967}},
                     {Scene::kLounge, {0x1762, 0x1845, 0x1924}},
                     {Scene::kHenchmen, {0x12dd, 0x1358, 0x1383, 0x13ae, 0x1b80, 0x1abd, 0x1bef}},
                     {Scene::kAccomplices, {0x1429, 0x14d7, 0x1592, 0x15c1, 0x15f8, 0x167b}},
                     {Scene::kScan, {0x12b2}},
                     {Scene::kWarrant, {0x1a02}},
                     {Scene::kArrest,
                      {0x1c1a, 0x1c3d, 0x1cab, 0x1cea, 0x1d35, 0x1d6c, 0x1d8b, 0x1c78, 0x1df2, 0x1e49}}},
          .promotions = 0x3b8,
          .pages = 0x1048,
          .suspects = 0x1154,
          .hours = 0x2e84,
          .hoursSpread = 0x2e8c,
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
                    {Text::kHome, 0x276c},
                    {Text::kSystemCheck, 0x2a34},
                    {Text::kDiagnostics, 0x2a4b},
                    {Text::kNoAnomalies, 0x2a7b},
                    {Text::kTheUSA, 0x2b75},
                    {Text::kCrimeAlert, 0x2c8b},
                    {Text::kTheft, 0x2cd7},
                    {Text::kSomeoneSeen, 0x2d12},
                    {Text::kHoursGiven, 0x2d4d},
                    {Text::kCountingOnYou, 0x2dc9},
                    {Text::kPrepareToJump, 0x2e0e},
                    {Text::kActivatingWarp, 0x2e44},
                    {Text::kCoordinatesLocked, 0x2e93},
                    {Text::kWarpSequencing, 0x2ec8},
                    {Text::kLaunch, 0x2ee3},
                    {Text::kReturning, 0x3152},
                    {Text::kNowhere, 0x2811},
                    {Text::kWastingTime, 0x31a2},
                    {Text::kContinue, 0x2a06},
                    {Text::kMore, 0x3a0},
                    {Text::kEndProgram, 0x27d9},
                    {Text::kEndYes, 0x280d},
                    {Text::kEndNo, 0x280a},
                    {Text::kSaveCase, 0x281a},
                    {Text::kCaseNotSaved, 0x2865},
                    {Text::kHenchman, 0x356},
                    {Text::kRightTrack, 0x372},
                    {Text::kObjectFound, 0x392},
                    {Text::kScanFurther, 0x3ce},
                    {Text::kBackground, 0xd9b},
                    {Text::kCompute, 0x300a},
                    {Text::kInputRequired, 0x3018},
                    {Text::kWarrantEntered, 0x3027},
                    {Text::kWarrantIssued, 0x304e},
                    {Text::kWarrantCanceled, 0x3074},
                    {Text::kRobotActivated, 0x30ac},
                    {Text::kInsufficientData, 0x30c5},
                    {Text::kPossibleSuspects, 0x30d7},
                    {Text::kNoSuspects, 0x30ef},
                    {Text::kSuspectLocated, 0xdaa},
                    {Text::kBayDoorsOpen, 0xddc},
                    {Text::kRobotLaunched, 0xe0f},
                    {Text::kRobotLocked, 0xe1f},
                    {Text::kSuspectTracked, 0xe59},
                    {Text::kRobotDisengaged, 0xeaa},
                    {Text::kNoArrest, 0xec4},
                    {Text::kFalseArrest, 0xf22},
                    {Text::kStandBy, 0x3db},
                    {Text::kFromTheChief, 0x409},
                    {Text::kOutOfTime, 0x422},
                    {Text::kUnsolved, 0x486},
                    {Text::kCaseSolved, 0x4e4},
                    {Text::kReturned, 0x542},
                    {Text::kPrison, 0x579},
                    {Text::kCaptured, 0x59e},
                    {Text::kNoWarrant, 0x5b4},
                    {Text::kTrailed, 0x5ff},
                    {Text::kWrongWarrant, 0x624},
                    {Text::kOnYourRecord, 0x7d4},
                    {Text::kCommendation, 0x8f2},
                    {Text::kNextCase, 0x64b},
                    {Text::kNextYes, 0x66c},
                    {Text::kNextNo, 0x669},
                    {Text::kGoodWork, 0x670},
                    {Text::kRest, 0x6c0},
                    {Text::kStudy, 0x718},
                    {Text::kGoodbye, 0x788},
                    {Text::kCaseSaved, 0x2826},
                    {Text::kCaseKept, 0x2aaa},
                    {Text::kNewCase, 0x2b05},
                    {Text::kResumeCase, 0x2b12},
                    {Text::kRetrieving, 0x2b1e},
                    {Text::kCaseLost, 0x2b2e},
                    {Text::kWelcomeBack, 0x2b7d},
                    {Text::kTheftBefore, 0x2bdc},
                    {Text::kHasWarrant, 0x2c07},
                    {Text::kNeedsWarrant, 0x2c33},
                    {Text::kGoodWishes, 0x2c76},
                    {Text::kOneMoreTest, 0x1002},
                    {Text::kEncyclopedia, 0xf9a},
                    {Text::kFirstPromotion, 0xab2},
                    {Text::kPromotion, 0xb16},
                    {Text::kThirdFloor, 0xb7a},
                    {Text::kAtThirdFloor, 0xbd8},
                    {Text::kFourthFloor, 0xc1e},
                    {Text::kAtFourthFloor, 0xc60},
                    {Text::kFifthFloor, 0xcbe},
                    {Text::kAtFifthFloor, 0xd24},
                    {Text::kLeaderCaught, 0x93a},
                    {Text::kTopRank, 0x98a},
                    {Text::kIntoFame, 0x9bc},
                    {Text::kWatchOut, 0xa3a},
                    {Text::kRetiring, 0x806},
                    {Text::kFarewell, 0x87c}},
          .menus = {{Menu::kSearch, {0x277a}},
                    {Menu::kData, {0x279a}},
                    {Menu::kAbort, {0x27b2}},
                    {Menu::kDossiers, {0x2ef9, 0x2f3d, 0x2f83, 0x2fbe}}},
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
