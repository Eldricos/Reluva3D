// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/nfs3/play_files.h"

#include "common/fs.h"
#include "engines/nfs/play_files.h"

#include <algorithm>
#include <iterator>
#include <string_view>

namespace reluva::nfs::nfs3 {

namespace {

// Cars and tracks as the game reads them: all but pictures (.qfs, .fsh),
// skies (.hrz) and sounds (.bnk, and the cars' speech, ipspch*.viv).
bool decidesPlay(const std::string &name) {
    constexpr std::string_view kExtensions[] = {".viv", ".fce", ".txt", ".frd", ".col", ".bin", ".dat", ".can", ".ccm"};
    return !name.starts_with("ipspch") && std::any_of(std::begin(kExtensions), std::end(kExtensions),
                                                      [&](std::string_view e) { return name.ends_with(e); });
}

} // namespace

std::vector<PlayFiles> playFiles(const std::filesystem::path &install) {
    PlayFileGroup programs("programs");
    programs.addNamed(install, {"nfs3.exe", "eacsnd.dll"});
    PlayFileGroup renderers("renderers");
    renderers.addNamed(install, {"voodooa.dll", "voodoo2a.dll"});
    PlayFileGroup tracks("tracks");
    tracks.addFolder(install, "GameData/Tracks", decidesPlay);
    PlayFileGroup cars("cars");
    cars.addFolder(install, "GameData/CarModel", decidesPlay);
    cars.addFolder(install, "FeData/plac", decidesPlay);
    return {programs.digest(), renderers.digest(), tracks.digest(), cars.digest(), folderList(install)};
}

const std::vector<PlayRelease> &playReleases() {
    // As `reluva-tool nfs play-files` prints them.
    const std::string programs = "4b1df4600458873903178927a0bf15bf";
    const std::string tracks = "4dbf1fdeb4e7effc459abe3ba39b4117";
    const std::string cars = "45650c7585adf6431f159da0501c7885";
    const std::string folders = "decfafe6ae4b4f2731e653cd09b23c69";
    static const std::vector<PlayRelease> kReleases = {
        {"Classics", {programs, "1b54d7234a03e0ce0fe2b51015b39dfb", tracks, cars, folders}},
        {"Classics, with the Voodoo3 patch", {programs, "bfbba2e37ecada2a22bdfe4415670d7c", tracks, cars, folders}},
    };
    return kReleases;
}

std::vector<std::string> earlierProgress(const std::filesystem::path &install) {
    constexpr std::string_view kOwnRecords = "131224f1f360fa00dd0913f6110a9b13"; // the Classics'
    std::vector<std::string> paths = {"fedata\\config\\config.dat", "fedata\\save"};
    if (const auto records = fs::findFile(install, "FeData/stats/records.dat");
        records && fs::md5File(*records, 0) != kOwnRecords)
        paths.push_back("fedata\\stats\\records.dat");
    return paths;
}

} // namespace reluva::nfs::nfs3
