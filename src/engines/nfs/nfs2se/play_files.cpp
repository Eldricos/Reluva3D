// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/nfs2se/play_files.h"

#include "engines/nfs/nfs2se/files.h"
#include "engines/nfs/play_files.h"

#include <algorithm>
#include <iterator>
#include <string_view>

namespace reluva::nfs::nfs2se {

namespace {

// All but pictures (.qfs, .fsh), skies (.hrz), lights (.lgt), and what the
// makers' tools left beside the data (.des, .bat).
bool decidesPlay(const std::string &name) {
    constexpr std::string_view kOthers[] = {".qfs", ".fsh", ".hrz", ".lgt", ".des", ".bat"};
    return std::none_of(std::begin(kOthers), std::end(kOthers), [&](std::string_view e) { return name.ends_with(e); });
}

} // namespace

std::vector<PlayFiles> playFiles(const GameFolders &folders) {
    PlayFileGroup programs("programs");
    const Programs found = nfs2se::programs(folders);
    if (!found.software.empty())
        programs.add("nfs2sen.exe", found.software);
    if (!found.glide.empty())
        programs.add("nfs2sea.exe", found.glide);
    programs.addNamed(folders.install, {"eacsnd.dll"});
    // As install.win has them: the roads are read from the CD, the rest from the install.
    PlayFileGroup tracks("tracks");
    tracks.addFolder(folders.cd, "GameData/Tracks/se", decidesPlay);
    tracks.addFolder(folders.cd, "GameData/Tracks/pc", decidesPlay);
    tracks.addFolder(folders.install, "GameData/Tracks/Data/pc", decidesPlay);
    tracks.addFolder(folders.install, "GameData/Tracks/Speeds", decidesPlay);
    PlayFileGroup cars("cars");
    cars.addFolder(folders.install, "GameData/Sim", decidesPlay);
    return {programs.digest(), tracks.digest(), cars.digest(), folderList(folders.install)};
}

const std::vector<PlayRelease> &playReleases() {
    // As `reluva-tool nfs play-files` prints them.
    static const std::vector<PlayRelease> kReleases = {
        {"US CD",
         {"71ae9ffd74d6bdbd6b26e3122ffc41b8", "9f47e5d7229e30b55aab3d60067eaf84", "4448f35884854db272671ed57d3e3814",
          "cd0d694af4b870cdf868733c9d491599"}},
    };
    return kReleases;
}

std::vector<std::string> earlierProgress() {
    return {"fedata\\pc\\config\\config.dat", "fedata\\pc\\save"};
}

} // namespace reluva::nfs::nfs2se
