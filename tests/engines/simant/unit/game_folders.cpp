// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Where the game's program reads and writes.

#include "engines/simant/game_folders.h"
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
    const reluva::simant::GameFolders folders(game, saves);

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
    CHECK(folders.list("C:\\").empty() && folders.list("C:\\GAMES").empty());
}

// A mod profile's folders over the game: the top one's file first, a
// layer's name it hides (a choice) the one below's, and written files
// still the saves folder's.
void testLayers(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "game";
    const stdfs::path low = tmp / "low";
    const stdfs::path high = tmp / "high";
    const stdfs::path saves = tmp / "saves";
    stdfs::create_directories(game / "SOUND");
    stdfs::create_directories(low / "sound");
    stdfs::create_directories(high);
    std::ofstream(game / "SHARED.DAT") << "game";
    std::ofstream(game / "WINGANT.DAT") << "game";
    std::ofstream(game / "SOUND" / "SAD1.MID") << "game";
    std::ofstream(low / "shared.dat") << "low";
    std::ofstream(low / "wingant.dat") << "low";
    std::ofstream(low / "sound" / "sad1.mid") << "low";
    std::ofstream(high / "Shared.dat") << "high";
    const reluva::simant::GameFolders folders(game, saves, {{low, {"wingant.dat"}}, {high, {}}});

    CHECK(folders.find("C:\\GAME\\SHARED.DAT", false) == high / "Shared.dat");
    CHECK(folders.find("C:\\GAME\\WINGANT.DAT", false) == game / "WINGANT.DAT");
    CHECK(folders.find("C:\\GAME\\SOUND\\SAD1.MID", false) == low / "sound" / "sad1.mid");
    CHECK(folders.find("C:\\GAME", false) == game);
    // Written: a copy of the one read, in the saves folder.
    const auto copy = folders.find("C:\\GAME\\SHARED.DAT", true);
    CHECK(copy == saves / "SHARED.DAT" && contents(*copy) == "high" && contents(high / "Shared.dat") == "high");
    CHECK(folders.list("C:\\GAME\\") == std::vector<stdfs::path>({game, low, high, saves}));
}

} // namespace

static const reluva::test::Suite kSuite("simant.unit.game_folders", {{"folders", testFolders}, {"layers", testLayers}});
