// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ikusa's unit tests: Galaxy Angel's saved games.

#include "common/stream.h"
#include "engines/ikusa/galaxyangel/formats/pak.h"
#include "engines/ikusa/galaxyangel/formats/saved_game.h"
#include "engines/ikusa/galaxyangel/host/resumer.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::ikusa::galaxyangel;

namespace {

void testPack() {
    std::vector<uint8_t> data;
    std::vector<uint8_t> back;
    CHECK(!unpack(pack(data), "it", back) && back.empty());
    // Over what one of deflate's stored blocks holds.
    for (int i = 0; i < 70000; ++i)
        data.push_back(uint8_t(i * 7 >> 3));
    std::vector<uint8_t> packed = pack(data);
    CHECK(isPacked(packed));
    CHECK(!unpack(packed, "it", back) && back == data);
    packed[20] ^= 1;
    CHECK(unpack(packed, "it", back) && back.empty());
    CHECK(!isPacked({'Z', '0'}));
    CHECK(unpack({'Z', '0'}, "it", back));
}

void testSavedGame() {
    SavedGame game;
    game.savedAt = {2002, 8, 5, 2, 12, 30, 15, 250};
    game.chapter = 3;
    game.scene = 304;
    game.w099 = -5;
    game.flags[50] = 0x10; // flg0404
    game.bits8[39] = 200;
    game.w014[9] = 70000;
    game.block19c = {1, 2, 3};
    game.hour = 15;
    game.w024[22] = -1;
    game.pilots.resize(6);
    game.pilots[5][11] = 1234;
    const std::vector<uint8_t> file = writeSavedGame(game);

    std::vector<uint8_t> data;
    CHECK(!unpack(file, "it", data));
    // Where the program has them: the scene, the flags, and the blocks' sizes.
    CHECK(data.size() == 881 + game.block19c.size()); // as one of the game's own, with six pilots
    CHECK(data[0] == 'G' && data[3] == '0' && data[0x20] == 304 - 256 && data[0x21] == 1);
    CHECK(data[0x38 + 50] == 0x10);

    SavedGame back;
    CHECK(!readSavedGame(file, back));
    CHECK(back.savedAt == game.savedAt && back.chapter == 3 && back.scene == 304 && back.w099 == -5);
    CHECK(back.flag(404) && !back.flag(403) && !back.flag(405) && !back.flag(5000));
    CHECK(back.bits8 == game.bits8 && back.w014 == game.w014 && back.block19c == game.block19c);
    CHECK(back.block1b0.empty() && back.day == 0 && back.hour == 15 && back.w024 == game.w024);
    CHECK(back.pilots == game.pilots);

    // Cut short, more than there should be, another kind, or sizes that can't be.
    const auto refused = [&back](const std::vector<uint8_t> &changed) {
        return bool(readSavedGame(pack(changed), back));
    };
    std::vector<uint8_t> changed(data.begin(), data.end() - 1);
    CHECK(refused(changed));
    changed = data;
    changed.push_back(0);
    CHECK(refused(changed));
    changed = data;
    changed[3] = '1';
    CHECK(refused(changed));
    for (size_t size = 0; size < data.size(); ++size)
        CHECK(refused({data.begin(), data.begin() + ptrdiff_t(size)}));
    changed = data;
    changed[data.size() - 6 * 0x30 - 8 + 3] = 0x7f; // the pilots' number
    CHECK(refused(changed));
    CHECK(readSavedGame(data, back));
}

// Those the game's list has rows for, and can load, are offered to continue.
void testContinue(const std::filesystem::path &dir) {
    CHECK(savedGames(dir).empty());
    std::filesystem::create_directories(dir / "save");
    SavedGame game;
    game.chapter = 4;
    game.pilots.resize(6);
    const std::vector<uint8_t> file = writeSavedGame(game);
    for (const char *name : {"ga01.sav", "GA11.SAV", "ga12.sav", "ga00.sav"})
        CHECK(writeFile(dir / "save" / name, file));
    CHECK(writeFile(dir / "save" / "ga02.sav", {file.begin(), file.end() - 9}));
    const std::vector<SavedGameInfo> saves = savedGames(dir);
    CHECK(saves.size() == 2);
    CHECK(saves[0].id == "1" && saves[0].label == "Chapter 4, row 1" && saves[0].modified > 1'000'000'000);
    CHECK(saves[1].id == "11");
}

const test::Suite kSuite("ikusa.unit.saves", {
                                                 {"pack", [](const std::filesystem::path &) { testPack(); }},
                                                 {"saved-game", [](const std::filesystem::path &) { testSavedGame(); }},
                                                 {"continue", testContinue},
                                             });

} // namespace
