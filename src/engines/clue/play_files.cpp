// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/clue/play_files.h"

#include "common/md5.h"
#include "common/stream.h"

#include <cstdint>
#include <string>

namespace reluva::clue {

std::vector<PlayFiles> playFiles(const std::filesystem::path &dir, Language language) {
    GameData data;
    PlayFiles mansion;
    mansion.what = "mansion";
    Md5 digest;
    std::vector<uint8_t> bytes;
    const std::filesystem::path *level = data.open(dir, language) ? nullptr : data.find("clue.lvl");
    if (level && readFile(*level, bytes)) {
        digest.update(bytes.data(), bytes.size());
        mansion.count = 1;
    }
    mansion.digest = digest.hexDigest();
    return {mansion};
}

const std::vector<PlayRelease> &playReleases() {
    // As `reluva-tool clue play-files` prints them. The CD's two languages share one mansion.
    static const std::vector<PlayRelease> kReleases = {
        {"2.0", {"3fbab68dd45f1a4ed6ea629329ecbab6"}},
        {"2.2", {"afc629849cdea685733ee2dbf490c758"}},
    };
    return kReleases;
}

} // namespace reluva::clue
