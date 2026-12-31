// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Force Commander install made up for tests: the files it's recognised
// by, with archives of our own that hold no files.

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

namespace reluva::test {

/** An archive with `files` bytes of files and no directory: whole by its two ends. */
inline std::string makeRpk(uint32_t files = 0) {
    const std::string mark("Ronin PakFile\r\n\0", 16);
    std::string out = mark;
    for (int shift = 0; shift < 32; shift += 8)
        out += char(uint8_t(files >> shift));
    return out + std::string(files, 'x') + mark;
}

/** The install's files, in `dir`; without `speech`, those the first CD has. */
inline void makeForceCommander(const std::filesystem::path &dir, bool speech = true) {
    const std::filesystem::path game = dir / "Resource" / "forcecommand";
    std::filesystem::create_directories(game);
    const auto write = [](const std::filesystem::path &file, const std::string &data) {
        std::ofstream(file, std::ios::binary) << data;
    };
    write(dir / "Resource" / "focom.exe", "made up");
    write(game / "forcecommand.rpk", makeRpk(100));
    if (speech)
        write(game / "Voice Lines.rpk", makeRpk());
}

} // namespace reluva::test
