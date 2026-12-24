// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/yahtzee/play_files.h"

#include "common/fs.h"
#include "common/md5.h"

#include <initializer_list>
#include <utility>

namespace reluva::yahtzee {

namespace {

// The files of `names` that are in `folder`.
PlayFiles digested(std::string what, std::initializer_list<const char *> names, const std::filesystem::path &folder) {
    PlayFiles files{std::move(what), 0, {}};
    Md5 md5;
    for (const char *name : names) {
        const auto file = fs::findFile(folder, name);
        if (!file)
            continue;
        ++files.count;
        // One that can't be read has no digest, and is no release's.
        const std::string line = fs::toLower(name) + " " + fs::md5File(*file, 0).value_or("") + "\n";
        md5.update(line.data(), line.size());
    }
    files.digest = md5.hexDigest();
    return files;
}

} // namespace

std::vector<PlayFiles> playFiles(const std::filesystem::path &game, const std::string &executable) {
    return {
        digested("programs",
                 {executable.c_str(),
                  // What the host loads, and the two drivers the game picks from by the display's colors.
                  "DLLS/WIN95/MSVCRT40.DLL", "DLLS/WIN95/MFC40.DLL", "DLLS/RWWIN/RWX20.DLL", "DLLS/RWWIN/RWDX8D20.DLL",
                  "DLLS/RWWIN/RWDX6D20.DLL", "MSS32.DLL", "SMACKW32.DLL"},
                 game),
        // Those the programs name. SCRIPTS holds others, one of them called something else on the CD than installed.
        digested("dice and cups",
                 {"BATCUP.RWX", "CLASCUP.RWX", "CLASDIE.RWX", "CLASDIE2.RWX", "DICECUP.RWX", "DIE.RWX", "DIEBAT1.RWX",
                  "DIEBAT2.RWX", "DIE_P1.RWX", "DIE_P2.RWX", "DIE_P3.RWX", "DIE_P4.RWX", "DIE_P5.RWX", "PAINTCUP.RWX",
                  "PYRCUP.RWX", "TETRA.RWX"},
                 game / "SCRIPTS")};
}

const std::vector<PlayRelease> &playReleases() {
    // As `reluva-tool yahtzee play-files` prints them.
    static const std::vector<PlayRelease> kReleases = {
        {"English", {"d3ca48a8d6df2cd6dbc4f9a3c2408e14", "e939fca4516d3a6fc2d08bea31435dfe"}},
        {"French", {"741ea31a501a87f36976e10bfb8a35e8", "e939fca4516d3a6fc2d08bea31435dfe"}},
        {"German", {"5c18240a2124970949c2bcedb4a17d8e", "e939fca4516d3a6fc2d08bea31435dfe"}},
    };
    return kReleases;
}

} // namespace reluva::yahtzee
