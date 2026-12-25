// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Made-up installs of the Commander Keen games: every file by its name, with
// nothing of the games' in it.

#pragma once

#include "engines/keen/releases.h"
#include "tests/support/lzexe_writer.h"
#include "tests/support/zip_writer.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::keen::test {

/** Writes a game's files into `dir`: a packed program that does nothing, and a few bytes in each other. */
inline void makeInstall(const Game &game, const std::filesystem::path &dir) {
    for (const ReleaseFile &file : game.files) {
        const std::string name = file.name;
        reluva::test::writeFile(dir / name, name == game.program()
                                                ? reluva::test::makePlainLzexe({0xb4, 0x4c, 0xcd, 0x21})
                                                : std::vector<uint8_t>(name.begin(), name.end()));
    }
}

/** The five games as their CD has them, in two folders, among files of no game's. */
inline void makeCd(const std::filesystem::path &dir) {
    for (const Game &game : games())
        makeInstall(game, dir / (game.extension < std::string(".ck4") ? "k1inst" : "k4inst"));
    for (const char *folder : {"k1inst", "k4inst"})
        reluva::test::writeFile(dir / folder / "orderfrm.txt", {'x'});
}

} // namespace reluva::keen::test
