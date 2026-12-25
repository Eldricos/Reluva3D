// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: the folder of saved games.

#include "engines/agi/game/save_folder.h"

#include "common/stream.h"
#include "tests/engines/agi/install.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

SavedGame gameOf(const std::string &name, uint8_t room = 0, const std::string &gameId = "TEST") {
    SavedGame game;
    game.description = name;
    game.gameId = gameId;
    game.variables[0] = room;
    game.figures.resize(2);
    return game;
}

void testSlots(const std::filesystem::path &tmp) {
    SaveFolder folder;
    CHECK(!folder.usable() && folder.write(1, gameOf("Ann")) && !folder.slots("TEST")[0].taken);
    // The folder is made when there's something for it.
    folder.setPath(tmp / "a" / "b");
    CHECK(folder.usable() && !folder.slots("TEST")[0].taken && !std::filesystem::exists(tmp / "a"));
    CHECK(!folder.write(1, gameOf("Ann")) && !folder.write(12, gameOf("Ben", 5)));
    CHECK(!folder.write(12, gameOf("Ben", 7)));
    const auto slots = folder.slots("TEST");
    CHECK(slots[0].number == 1 && slots[0].taken && slots[0].description == "Ann");
    CHECK(slots[1].number == 2 && !slots[1].taken && slots[1].description.empty());
    CHECK(slots[11].number == 12 && slots[11].taken && slots[11].description == "Ben");
    CHECK(std::filesystem::exists(tmp / "a" / "b" / "TESTSG.12"));
    SavedGame game;
    CHECK(!folder.read("TEST", 12, game) && game.variables[0] == 7 && game.figures.size() == 2);
    CHECK(folder.read("TEST", 2, game).message == "TESTSG.2 can't be read");
}

void testOthers(const std::filesystem::path &tmp) {
    // Not another game's, by its name or by what's in it; but one in small letters.
    SaveFolder folder;
    folder.setPath(tmp);
    CHECK(!folder.write(1, gameOf("Other", 0, "ELSE")));
    std::filesystem::copy_file(tmp / "ELSESG.1", tmp / "TESTSG.2");
    CHECK(!folder.write(3, gameOf("Ann")));
    std::filesystem::rename(tmp / "TESTSG.3", tmp / "testsg.3");
    CHECK(writeFile(tmp / "TESTSG.4", test::Bytes(35)));
    const auto slots = folder.slots("TEST");
    CHECK(!slots[0].taken && !slots[1].taken && slots[2].taken && !slots[3].taken);
    CHECK(!folder.write(3, gameOf("Cat")) && !folder.write(2, gameOf("Dan")));
    CHECK(folder.slots("TEST")[2].description == "Cat" && folder.slots("TEST")[1].description == "Dan");
    size_t files = 0;
    for ([[maybe_unused]] const auto &file : std::filesystem::directory_iterator(tmp))
        ++files;
    CHECK(files == 4);
}

void testCopying(const std::filesystem::path &tmp) {
    SaveFolder from;
    from.setPath(tmp / "game");
    CHECK(!from.write(1, gameOf("Ann")) && !from.write(5, gameOf("Ben")));
    copySavesOnce("TEST", tmp / "game", {});
    CHECK(holdsSaves("TEST", tmp / "game") && !holdsSaves("ELSE", tmp / "game") && !holdsSaves("TEST", tmp / "saves"));
    copySavesOnce("ELSE", tmp / "game", tmp / "saves");
    CHECK(!std::filesystem::exists(tmp / "saves"));
    copySavesOnce("TEST", tmp / "game", tmp / "saves");
    SaveFolder to;
    to.setPath(tmp / "saves");
    CHECK(to.slots("TEST")[0].description == "Ann" && to.slots("TEST")[4].description == "Ben");
    // Not again, when there are some.
    CHECK(!to.write(1, gameOf("Cat")) && !from.write(2, gameOf("Dan")));
    copySavesOnce("TEST", tmp / "game", tmp / "saves");
    CHECK(to.slots("TEST")[0].description == "Cat" && !to.slots("TEST")[1].taken);
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.save_folder", {
                                                                    {"slots", testSlots},
                                                                    {"others' files", testOthers},
                                                                    {"copying", testCopying},
                                                                });
