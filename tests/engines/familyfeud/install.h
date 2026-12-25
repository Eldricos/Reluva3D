// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Family Feud folder made up for tests: every file the game has, of its
// own format, holding nothing of the game's.

#include "common/stream.h"
#include "tests/engines/familyfeud/files.h"
#include "tests/support/esi_writer.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::test {

/** Makes the folder; `played` adds the two files the game writes in play. */
inline void makeFamilyFeud(const std::filesystem::path &dir, bool played = false) {
    std::filesystem::create_directories(dir);
    const auto write = [&](const std::string &name, const std::vector<uint8_t> &data) { writeFile(dir / name, data); };
    write("menu.exe", MadeUpProgram().file);
    // Of the listed release's sizes where the game's code has them, and else
    // of at least the made-up program's; no two rows of a picture alike.
    const std::vector<std::pair<std::string, size_t>> pictures = {
        {"ban.cut", 3360},  {"board.cut", 10240}, {"champ.cut", 4480}, {"logo.cut", 8064},
        {"monox.cut", 768}, {"f1.cut", 10560},    {"f2.cut", 10336},   {"dadf.cut", 3200},
        {"momf.cut", 3296}, {"brof.cut", 3328},   {"sisf.cut", 2784}};
    for (const auto &[name, size] : pictures) {
        std::vector<uint8_t> data(size);
        for (size_t i = 0; i < size; ++i)
            data[i] = uint8_t(i * 5 + i / 64 + name.size());
        write(name, data);
    }
    for (const char *name : {"micprint.esi", "mono.esi"}) {
        std::vector<uint8_t> glyphs(size_t(95) * 16);
        for (size_t i = 0; i < glyphs.size(); i += 2)
            glyphs[i] = uint8_t(i / 16 * 2 + 1);
        write(name, makeEsiFont(std::vector<uint8_t>(95, 8), 8, 7, 16, glyphs));
    }
    for (int i = 1; i <= 46; ++i)
        write("qs" + std::to_string(i) + ".ff", makeQuestions(tenQuestions(i)));
    for (int i = 1; i <= 30; ++i)
        write("fq" + std::to_string(i) + ".ff", makeQuestions(tenQuestions(100 + i)));
    if (played) {
        const std::string champions = "SMITH\r\n10000 ";
        const std::string flags = "1 0 0 0 ";
        write("champs.lst", {champions.begin(), champions.end()});
        write("flags.ff", {flags.begin(), flags.end()});
    }
}

} // namespace reluva::test
