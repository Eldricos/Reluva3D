// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Where a hosted 16-bit program reads and writes.

#include "emulation/x86/win16_folders.h"
#include "tests/support/test.h"

#include <fstream>
#include <iterator>
#include <string>

namespace {

namespace stdfs = std::filesystem;

std::string contents(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void testFolders(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "game";
    const stdfs::path saves = tmp / "saves";
    stdfs::create_directories(game / "Sound");
    std::ofstream(game / "Shared.dat") << "original";
    std::ofstream(game / "Sound" / "sad1.mid") << "music";
    const reluva::x86::Win16Folders folders(game, saves);

    CHECK(folders.find("C:\\GAME", false) == game && folders.find("C:\\GAME\\", false) == game);
    CHECK(folders.find("C:\\GAME\\SOUND\\SAD1.MID", false) == game / "Sound" / "sad1.mid");
    CHECK(!folders.find("C:\\GAME\\NEW.ANT", false) && !folders.find("C:\\GAMES", false));
    CHECK(!folders.find("D:\\X", true) && !folders.find("C:\\X", true) && !folders.find("C:\\GAME", true));

    // Written: a copy, which is what's read from then on.
    const auto copy = folders.find("C:\\GAME\\SHARED.DAT", true);
    CHECK(copy == saves / "SHARED.DAT" && contents(*copy) == "original");
    std::ofstream(*copy) << "changed";
    CHECK(folders.find("C:\\GAME\\SHARED.DAT", false) == copy && folders.find("C:\\GAME\\SHARED.DAT", true) == copy);
    CHECK(contents(*copy) == "changed" && contents(game / "Shared.dat") == "original");
    CHECK(folders.find("C:\\GAME\\NEW.ANT", true) == saves / "NEW.ANT");
    CHECK(folders.find("C:\\WINDOWS\\WIN.INI", true) == saves / "WINDOWS" / "WIN.INI");
    CHECK(!folders.find("C:\\WINDOWS\\WIN.INI", false));

    CHECK(folders.list("C:\\GAME\\") == std::vector<stdfs::path>({game, saves}));
    CHECK(folders.list("C:\\GAME\\SOUND") == std::vector<stdfs::path>({game / "Sound"}));
    // Windows' own folder is among what's saved.
    CHECK(folders.find("C:\\WINDOWS", true) == saves / "WINDOWS" && !folders.find("C:\\WINDOWSX", true));
    CHECK(folders.list("C:\\").empty() && folders.list("C:\\GAMES").empty());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.win16_folders", {{"folders", testFolders}});
