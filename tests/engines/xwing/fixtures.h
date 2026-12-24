// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Made-up X-Wing Alliance CDs for the engine's tests: the names the game
// has, with contents of the tests' own.

#pragma once

#include "tests/support/iso_writer.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace reluva::xwing::testing {

/** A file's bytes: its own path, so a copy can be told from another file's. */
inline test::IsoEntry entry(const std::string &path) {
    return {path, std::vector<uint8_t>(path.begin(), path.end())};
}

/** The files of CD `number` (1 or 2). */
inline std::vector<test::IsoEntry> cdFiles(int number) {
    std::vector<test::IsoEntry> files;
    for (const char *path : {"FLIGHTMODELS/XWING.OPT", "MISSIONS/MISSION.LST", "RESDATA/PLANET.DAT",
                             "INSTALL/SETUP.EXE", "MOVIES/LOGOFINAL.SNM", "WAVE/FRONTEND/N000001.WAV"})
        files.push_back(entry(path));
    if (number == 1)
        for (const char *path :
             {"DISK1.ID", "MOVIES/PROLOGUE.SNM", "INSTALL/README.TXT", "ALLIANCE/XWINGALLIANCE.EXE",
              "ALLIANCE/TGSMUSH.DLL", "ALLIANCE/DISK1.ID", "ALLIANCE/MOVIES/POD.SNM", "ALLIANCE/MUSIC/FULL/A.IMC"})
            files.push_back(entry(path));
    else
        for (const char *path : {"DISK2.ID", "MOVIES/BATTLE1.SNM"})
            files.push_back(entry(path));
    return files;
}

/** `files` written into `dir`, as a copy of the CD. */
inline void writeFiles(const std::filesystem::path &dir, const std::vector<test::IsoEntry> &files) {
    for (const test::IsoEntry &f : files) {
        const std::filesystem::path path = dir / f.path;
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary)
            .write(reinterpret_cast<const char *>(f.data.data()), std::streamsize(f.data.size()));
    }
}

/** `files` as an .iso image at `path`. */
inline void writeImage(const std::filesystem::path &path, const std::vector<test::IsoEntry> &files,
                       const std::string &volume) {
    std::filesystem::create_directories(path.parent_path());
    const std::vector<uint8_t> image = test::makeIsoImage(files, volume);
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(image.data()), std::streamsize(image.size()));
}

} // namespace reluva::xwing::testing
