// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Carmen Sandiego install made up for tests: a release of our own, its
// program packed as the game's is, with a font of three characters.

#include "common/fs.h"
#include "engines/carmen/detection.h"
#include "tests/support/mz_writer.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::test {

/** Characters 'A' (3 x 2), 'B' (9 x 1) and 'C' (a space, 2 wide). */
inline std::vector<uint8_t> makeCarmenFont() {
    std::vector<uint8_t> font = {'A', 'C'};
    const auto add16 = [&](int v) {
        font.push_back(uint8_t(v));
        font.push_back(uint8_t(v >> 8));
    };
    for (const int v : {7, 2, 1, 1, 16, 24, 32}) // the lines, then where each is
        add16(v);
    for (const int v : {2, 3, 1})
        add16(v);
    font.insert(font.end(), {0b101'00000, 0b010'00000});
    for (const int v : {1, 9, 2})
        add16(v);
    font.insert(font.end(), {0b1000'0000, 0b1000'0000});
    for (const int v : {0, 2, 0})
        add16(v);
    return font;
}

/** Makes the install, and gives the release it is: every file with its own hashes, as the known releases have. */
inline carmen::Release makeCarmen(const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir);
    carmen::Release release{"test", "en", {}, {2, 0x10, {{carmen::Text::kAbout, 0x60}}}};
    MzImage program;
    program.memory.resize(0x2000);
    const std::vector<uint8_t> font = makeCarmenFont();
    std::copy(font.begin(), font.end(), program.memory.begin() + 0x30);
    constexpr std::string_view kAbout = "Made up\rVersion test";
    std::copy(kAbout.begin(), kAbout.end(), program.memory.begin() + 0x80);
    const auto write = [&](const std::string &name, const std::vector<uint8_t> &bytes) {
        std::ofstream(dir / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        release.files.push_back({name, int64_t(bytes.size()), fs::md5File(dir / name, kDetectionHashBytes).value_or(""),
                                 fs::md5File(dir / name, 0).value_or("")});
    };
    write(carmen::kProgram, packMz(program));
    for (const char *name : {"CAR4.DAT", "COUNTRY.DAT", "BUBBLE.DAT"})
        write(name, std::vector<uint8_t>(6000, uint8_t(name[0])));
    return release;
}

} // namespace reluva::test
