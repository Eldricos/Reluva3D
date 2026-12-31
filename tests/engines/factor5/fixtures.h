// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A made-up Rogue Squadron 3D CD for the engine's tests: the names the game
// has, with contents of the tests' own.

#pragma once

#include "common/bytes.h"

#include "tests/support/iso_writer.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace reluva::factor5::testing {

/** A file's bytes: its own path, so a copy can be told from another file's. */
inline test::IsoEntry entry(const std::string &path) {
    return {path, std::vector<uint8_t>(path.begin(), path.end())};
}

/** A bundle by its name and size alone, holding its own path. */
inline test::IsoEntry bundle(const std::string &path) {
    test::IsoEntry out = entry(path);
    std::vector<uint8_t> head = {'B', 'U', 'N', 'D', 0, 0, 0, 0};
    writeBE32(&head[4], uint32_t(path.size()));
    out.data.insert(out.data.begin(), head.begin(), head.end());
    return out;
}

/** `DATA.HDR` (`list`) or `DATA.DAT` at `path`: two sections, of one and two empty directory entries. */
inline test::IsoEntry data(const std::string &path, bool list) {
    constexpr size_t kEntry = 32;
    constexpr size_t kFiles = 16; // where a section's files start: there are none
    test::IsoEntry out{path, {}};
    std::vector<uint8_t> sections;
    for (const size_t entries : {1, 2}) {
        const size_t start = out.data.size();
        sections.resize(sections.size() + kEntry);
        writeLE32(&sections[sections.size() - 4], uint32_t(start));
        out.data.resize(start + kFiles + entries * kEntry);
        writeLE32(&out.data[start], uint32_t(kFiles));
        writeLE32(&out.data[start + 4], uint32_t(entries * kEntry));
    }
    if (list)
        out.data = std::move(sections);
    return out;
}

/** What the installer copies of the CD's `ROGUE` folder, under `folder` ("" or ending in '/'). */
inline std::vector<test::IsoEntry> installFiles(const std::string &folder = {}) {
    return {entry(folder + "ROGUE SQUADRON.EXE"),
            entry(folder + "IFORCE2.DLL"),
            bundle(folder + "BUNDLE.000"),
            bundle(folder + "BUNDLE.001"),
            bundle(folder + "BUNDLE.002"),
            entry(folder + "BUNDLE.003"),
            data(folder + "DATA/OUT/DATA.HDR", true),
            data(folder + "DATA/OUT/DATA.DAT", false)};
}

/** The files of the CD. */
inline std::vector<test::IsoEntry> cdFiles() {
    std::vector<test::IsoEntry> files = installFiles("ROGUE/");
    files.push_back(bundle("ROGUE/DATA/BUNDLE.000"));
    files.push_back(bundle("ROGUE/DATA/BUNDLE.001"));
    for (const char *path :
         {"ROGUE.EXE", "INSTALL/README.TXT", "INSTALL/LICENSE.TXT", "INSTALL/ROGUE.DOC", "INSTALL/SETUP.EXE"})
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
inline void writeImage(const std::filesystem::path &path, const std::vector<test::IsoEntry> &files) {
    std::filesystem::create_directories(path.parent_path());
    const std::vector<uint8_t> image = test::makeIsoImage(files, "ROGUE_TEST");
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(image.data()), std::streamsize(image.size()));
}

} // namespace reluva::factor5::testing
