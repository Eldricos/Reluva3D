// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests of what episode 5 has of its own, on a small game made here: what
// pushes Keen, fuses, and its saved games (src/engines/keen/galaxy/episode5/).
//
//   reluva-tests keen.unit.episode5

#include "engines/keen/galaxy/episode5/things.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/saves.h"
#include "engines/keen/galaxy/world.h"
#include "tests/engines/keen/played_galaxy.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

using namespace reluva;
using namespace reluva::keen::galaxy;
using reluva::keen::test::PlayedGalaxy;

namespace {

// Keen walks out at the level's right edge, as in episode 4.
void testWalk(const std::filesystem::path &tmp) {
    PlayedGalaxy played(tmp, 5);
    played.start(1);
    CHECK(played.play(30) == Leaving::kNot);
    played.system.key(key::kRight, true);
    CHECK(played.play(1000) == Leaving::kDone);
    CHECK(played.game->progress.score > 0);
    CHECK(played.game->hasLevel(1) && !played.game->hasLevel(14));
}

// What pushes Keen takes him along by its side, but not through a wall.
void testPush(const std::filesystem::path &tmp) {
    PlayedGalaxy played(tmp, 5);
    World &world = played.start(1);
    CHECK(played.play(30) == Leaving::kNot);
    Object &keen = world.keen;
    keen.moveX = 0;

    constexpr int kInside = 0x20;
    Object pusher;
    pusher.box = keen.box;
    pusher.box.right = uint16_t(keen.box.left + kInside);
    pusher.box.left = uint16_t(pusher.box.right - kTile);
    pusher.moveX = kInside - 1; // it was in him before it moved, so it's not from the side
    const uint16_t x = keen.x;
    world.pushAside(keen, pusher);
    CHECK(keen.x == x);
    pusher.moveX = kInside;
    world.pushAside(keen, pusher);
    CHECK(keen.x == x + kInside && keen.wallLeft == 1);

    keen.moveX = 0;
    pusher.box.left = uint16_t(keen.box.right - kInside);
    pusher.box.right = uint16_t(pusher.box.left + kTile);
    pusher.moveX = -kInside;
    world.pushAside(keen, pusher);
    CHECK(keen.x == x && keen.wallRight == 1);

    // Up to the wall on the left, two tiles from the level's edge.
    world.placeKeen(2, 20);
    CHECK(played.play(5) == Leaving::kNot);
    const uint16_t atWall = keen.box.left;
    keen.moveX = 0;
    pusher.box.left = uint16_t(keen.box.right - 2 * kInside);
    pusher.box.right = uint16_t(pusher.box.left + kTile);
    pusher.moveX = -2 * kInside;
    world.pushAside(keen, pusher);
    CHECK(keen.box.left >= 2 * kTile && keen.box.left <= atWall);
}

void testFuses(const std::filesystem::path &tmp) {
    PlayedGalaxy played(tmp, 5);
    World &world = played.start(1);
    CHECK(played.game->progress.fuses == 0);
    episode5::addFuse(world, 8, 20);
    episode5::addFuse(world, 9, 20);
    CHECK(played.game->progress.fuses == 2);
    Object keen;
    keen.tiles.middle = 8;
    keen.tiles.bottom = 19;
    episode5::breakFuse(world, keen);
    CHECK(played.game->progress.fuses == 1);
    CHECK(world.level.front(8, 19) != 0 && world.level.front(8, 20) != 0 && world.level.front(9, 20) == 0);
}

// They have the fuses besides what episode 4's have, and are marked as this episode's.
void testSaves(const std::filesystem::path &tmp) {
    PlayedGalaxy played(tmp, 5);
    Progress &progress = played.game->progress;
    progress.level = 1;
    const World &world = played.start(1);
    CHECK(played.play(10) == Leaving::kNot);
    progress.fuses = 3; // which a level counts as it starts
    progress.gear = true;
    progress.keys = {0, 1, 0, 2};
    progress.lives = 7;
    std::vector<uint8_t> file = packGame(world, "Five");
    SavedGame kept;
    CHECK(unpackGame(file, played.data, kept));
    CHECK(kept.name == "Five" && kept.progress.fuses == 3 && kept.progress.gear && kept.progress.lives == 7);
    CHECK(kept.progress.keys == progress.keys && kept.progress.level == 1);
    CHECK(kept.objects.front().x == world.keen.x);

    // The original goes by these, so neither episode takes the other's.
    constexpr size_t kSign = 4;
    CHECK(file[2] == '5' && file[kSign] == 0x9f && file[kSign + 1] == 0x9b);
    file[kSign] = 0x37;
    file[kSign + 1] = 0xa5;
    CHECK(!unpackGame(file, played.data, kept));
}

} // namespace

static const reluva::test::Suite kSuite("keen.unit.episode5",
                                        {
                                            {"walking", [](const std::filesystem::path &tmp) { testWalk(tmp); }},
                                            {"what pushes", [](const std::filesystem::path &tmp) { testPush(tmp); }},
                                            {"fuses", [](const std::filesystem::path &tmp) { testFuses(tmp); }},
                                            {"saved games", [](const std::filesystem::path &tmp) { testSaves(tmp); }},
                                        });
