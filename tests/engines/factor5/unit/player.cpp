// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Rogue Squadron 3D played: its menus' pointer brought to the player's, and
// what's said when the game can't be run. The program itself isn't here to
// be run.
//
//   reluva-tests factor5.unit.player

#include "common/headless_system.h"
#include "engines/factor5/host/menu_pointer.h"
#include "engines/factor5/host/player.h"
#include "engines/registry.h"

#include "tests/engines/factor5/fixtures.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::factor5;
using namespace reluva::factor5::testing;

namespace {

using Point = std::array<int, 2>;

// The game's side of the menus' pointer: moved by what the mouse did since
// it last looked (0x4e95c8).
struct GamePointer {
    Point at{};
    Point moved{};
    void give(const Point &by) { moved = {moved[0] + by[0], moved[1] + by[1]}; }
    void look() {
        at = {at[0] + moved[0], at[1] + moved[1]};
        moved = {};
    }
};

void testMenuPointer(const std::filesystem::path & /*tmp*/) {
    MenuPointer pointer;
    GamePointer game;
    game.at = {571, 109}; // where the game puts it itself
    CHECK((pointer.movement(game.at) == Point{}));

    // Asked for several times before the game looks, it's given once; and
    // moved on meanwhile, only what's more.
    pointer.moveTo(100, 200);
    game.give(pointer.movement(game.at));
    game.give(pointer.movement(game.at));
    pointer.moveTo(110, 190);
    game.give(pointer.movement(game.at));
    game.look();
    CHECK((game.at == Point{110, 190}));
    CHECK((pointer.movement(game.at) == Point{}));

    // There and back before the game looks.
    pointer.moveTo(300, 300);
    game.give(pointer.movement(game.at));
    pointer.moveTo(110, 190);
    game.give(pointer.movement(game.at));
    game.look();
    CHECK((game.at == Point{110, 190}));
    CHECK((pointer.movement(game.at) == Point{}));

    // The game puts it elsewhere: left there until the player's moves.
    game.at = {5, 5};
    CHECK((pointer.movement(game.at) == Point{}));
    pointer.moveTo(6, 5);
    CHECK((pointer.movement(game.at) == Point{1, 0}));

    // The menus gone, and back.
    pointer.reset();
    CHECK((pointer.movement({9, 9}) == Point{}));
}

// Movement the game drops as it loads is given again, but not for ever.
void testLostMovement(const std::filesystem::path & /*tmp*/) {
    MenuPointer pointer;
    const Point at{10, 10};
    pointer.moveTo(20, 10);
    int given = 0;
    for (int frame = 0; frame < 100; ++frame) {
        given += (pointer.movement(at) == Point{10, 0}) ? 1 : 0;
        pointer.frameShown();
    }
    CHECK(given == 3);
}

// A program that can't be loaded ends the player, saying why; and so does
// the engine, which first looks for the CD.
void testProblems(const std::filesystem::path &tmp) {
    writeFiles(tmp / "install", installFiles());
    GameTarget target;
    target.description = "Test";
    target.path = tmp / "install";
    target.savePath = tmp / "save";
    HeadlessSystem system;
    const auto run = [&] { return findEngine("factor5")->create(system, target)->run().message; };
    CHECK(run().find("CD's files aren't in this folder") != std::string::npos);
    writeFiles(tmp / "cd", cdFiles());
    target.settings["cdpath"] = (tmp / "cd").generic_string();
    // The fixture's program is only a name.
    CHECK(run().rfind("Test stopped: Rogue Squadron.EXE: ", 0) == 0);
    CHECK(system.width() == 640 && system.height() == 480 && system.frames() == 1);

    Player player(tmp / "install", tmp / "cd" / "ROGUE" / "DATA", tmp / "save", nullptr, {});
    std::string error;
    CHECK(!player.finished(error) && player.pause(false) && !player.pause(true));
    player.start();
    while (!player.finished(error))
        player.waitForFrame(std::chrono::milliseconds(100));
    CHECK(error.rfind("Rogue Squadron.EXE: ", 0) == 0);
}

// Only the rates flight has been checked at.
void testFlightRate(const std::filesystem::path & /*tmp*/) {
    CHECK(flightRate("30") == 30 && flightRate("60") == 60 && flightRate("120") == 120 && flightRate("144") == 144);
    CHECK(flightRate("") == 60 && flightRate("1000") == 60);
}

} // namespace

static const reluva::test::Suite kSuite("factor5.unit.player", {
                                                                   {"menu pointer", testMenuPointer},
                                                                   {"lost movement", testLostMovement},
                                                                   {"problems", testProblems},
                                                                   {"flight rate", testFlightRate},
                                                               });
