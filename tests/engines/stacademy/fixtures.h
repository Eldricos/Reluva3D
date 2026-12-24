// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Made-up copies of Starfleet Academy's CDs and install for its tests: the
// names are the game's, the contents aren't.

#pragma once

#include "engines/stacademy/detection.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <string>

namespace reluva::stacademy::test {

/** Files by their paths, '/' between folders. */
using Files = std::map<std::string, std::string>;

/** What a made-up film holds: as much as Verify Game Files looks at. */
inline constexpr const char *kFilm = "Interplay MVE File, but not a film";

/** CD `disc` with a film or a voice in each of its folders, and on CD 1 what the installer copies. */
inline Files discFiles(int disc) {
    Files files{{"LABEL", ""}};
    for (const DiscFolder &folder : discFolders(disc)) {
        const std::string path = folder.path;
        const bool film = path.rfind("MOVIES/", 0) == 0;
        files[path + (film ? "/ONE.MVE" : "/ONE.ACM")] = film ? kFilm : "voice on " + std::to_string(disc);
    }
    if (disc == 1) {
        files["SETUP/SFAVC.___"] = "program";
        files["SETUP/SFAD3D.___"] = "Direct3D program";
        files["SETUP/DATA.DAT"] = "data";
        files["SETUP/MUSIC.DAT"] = "music";
        files["SETUP/_SETUP.EXE"] = "installer";
        files["README.TXT"] = "readme";
        files["NETPROFT.TXT"] = "guide";
    }
    return files;
}

/** The game as its installer leaves it. */
inline Files installFiles() {
    return {{"sfa.exe", "program"},      {"sfad3d.exe", "Direct3D program"}, {"data.dat", "data"},
            {"music.dat", "music"},      {"readme.txt", "readme"},           {"netproft.txt", "guide"},
            {"sfa.cfg", "moviePath=D:"}, {"movies/grs/ONE.MVE", kFilm},      {"ereg/ereg.bin", "registration"}};
}

/** Writes `files` under `dir`. */
inline void write(const std::filesystem::path &dir, const Files &files) {
    for (const auto &[name, content] : files) {
        const std::filesystem::path file = dir / name;
        std::filesystem::create_directories(file.parent_path());
        std::ofstream(file, std::ios::binary) << content;
    }
}

/** An install with every CD's files where an import puts them. */
inline void writeWholeGame(const std::filesystem::path &dir) {
    write(dir, installFiles());
    for (int disc = 1; disc <= kDiscCount; ++disc)
        write(dir / discPrefix(disc), discFiles(disc));
}

} // namespace reluva::stacademy::test
