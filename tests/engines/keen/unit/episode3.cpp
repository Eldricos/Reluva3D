// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests of what only episode 3 has, on a small game made here: its
// creatures, the map's sea monster and teleporters, and Mortimer's machine.
// What it shares with episode 1 is in episode1.cpp.

#include "engines/keen/vorticons/art.h"
#include "engines/keen/vorticons/episode3/art.h"
#include "engines/keen/vorticons/episode3/episode.h"
#include "engines/keen/vorticons/movement.h"
#include "engines/keen/vorticons/overworld.h"
#include "engines/keen/vorticons/progress.h"
#include "engines/keen/vorticons/world.h"
#include "tests/engines/keen/fake_data.h"
#include "tests/engines/keen/played.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::keen;
using namespace reluva::keen::vorticons;
using keen::test::Played;

constexpr int kLastLevel = 16;
constexpr size_t kWidth = 40;
constexpr size_t kHeight = 20;

// Numbers in a level.
const std::map<char, uint16_t> kObjects = {{'K', 255}, {'M', 3},  {'e', 4},  {'N', 5},  {'F', 6},
                                           {'*', 12},  {'H', 13}, {'>', 14}, {'L', 16}, {'l', 17}};

using Rows = std::vector<std::string>;
using Tiles = std::map<std::pair<int, int>, uint16_t>; // by place

Rows room(const std::string &row15, const std::string &row16 = "##") {
    Rows rows(kHeight, "##" + std::string(kWidth - 4, ' ') + "##");
    for (const size_t row : {0, 1, 17, 18, 19})
        rows[row] = std::string(kWidth, '#');
    rows[15] = row15;
    rows[16] = row16;
    for (const size_t row : {15, 16}) {
        rows[row].resize(kWidth - 2, ' ');
        rows[row] += "##";
    }
    return rows;
}

// Tiles that no character stands for are given by their place.
// Gives where it wrote it.
const std::filesystem::path &writeLevel(const std::filesystem::path &dir, int number, const Rows &rows,
                                        const Tiles &others = {}, const std::map<char, uint16_t> &numbers = kObjects) {
    if (!std::filesystem::exists(dir))
        keen::test::makePlayable(dir, 3);
    std::vector<uint16_t> tiles;
    std::vector<uint16_t> objects;
    for (const std::string &row : rows)
        for (const char c : row) {
            const auto object = numbers.find(c);
            objects.push_back(object == numbers.end() ? 0 : object->second);
            tiles.push_back(object == numbers.end() ? uint8_t(c) : uint8_t(' '));
        }
    for (const auto &[place, tile] : others)
        tiles[size_t(place.second) * kWidth + size_t(place.first)] = tile;
    const std::string name = "LEVEL" + std::string(number < 10 ? "0" : "") + std::to_string(number) + ".CK3";
    reluva::test::writeFile(dir / name, keen::test::makeLevel(int(kWidth), tiles, objects));
    return dir;
}

/** Level 1, with whatever is looked at in each step. */
struct Room {
    Room(const std::filesystem::path &tmp, const Rows &rows) : played(writeLevel(tmp, 1, rows), 3) {
        level = played.game->episode.level(*played.game, 1);
        played.mostSteps = 3000;
    }
    const Object &keen() const { return level->objects()[0]; }
    const Object &other() const { return level->objects()[1]; }
    /** Plays it for so many steps, or until `look` says that it's enough; gives whether it did. */
    bool until(int steps, const std::function<bool()> &look) {
        bool found = false;
        for (int step = 2; step <= steps; ++step)
            played.at[step] = [&, step] {
                found = found || look();
                if (found || step == steps)
                    played.game->toTitle = true;
            };
        end = level->play();
        return found;
    }

    Played played;
    std::unique_ptr<World> level;
    LevelEnd end = LevelEnd::kToTitle;
};

// A mother pushes Keen about, and it's her fire that kills him.
void testMother(const std::filesystem::path &tmp) {
    Room room(tmp, ::room("##       K M"));
    const int32_t from = room.keen().x;
    bool pushed = false;
    CHECK(room.until(3000, [&] {
        pushed = pushed || (room.keen().x != from && room.keen().action != Action::kDie);
        const auto &objects = room.level->objects();
        return std::ranges::any_of(objects, [](const Object &o) { return o.kind == Kind::kEnemyShot; });
    }));
    CHECK(pushed && room.other().action == Action::kMotherShoot);
    CHECK(room.other().hits == 5);
}

// What a meep sings goes through a wall.
void testMeep(const std::filesystem::path &tmp) {
    Rows rows = room("##  K  #     e        ", "##     #              ");
    rows[14][7] = '#';
    rows[13][7] = '#';
    Room room(tmp, rows);
    CHECK(room.until(3000, [&] { return room.keen().action == Action::kDie; }));
}

// A Foob is scared by Keen, and dies of him.
void testFoob(const std::filesystem::path &tmp) {
    Room room(tmp, ::room("##   K  F"));
    room.played.at[1] = [&] { room.played.system.key(key::kRight, true); };
    bool ran = false;
    CHECK(room.until(3000, [&] {
        ran = ran || room.other().action == Action::kFoobRun;
        return room.other().action == Action::kFall || room.other().action == Action::kLie;
    }));
    CHECK(ran && room.keen().action != Action::kDie);
}

// While the ankh lasts a ninja can't kill him.
void testAnkh(const std::filesystem::path &tmp) {
    Room room(tmp, ::room("##   K  N", "##   B"));
    int lasted = 0;
    CHECK(room.until(3000, [&] {
        lasted += room.played.game->ankh > 0;
        return room.keen().action == Action::kDie;
    }));
    // 1,400 ticks, of 6 to a step.
    CHECK(lasted >= 233 && lasted <= 235);
    CHECK(room.played.game->ankh == 0);
}

void testCannon(const std::filesystem::path &tmp) {
    Room room(tmp, ::room("##        K", "##>"));
    int steps = 0;
    CHECK(room.until(3000, [&] {
        ++steps;
        return room.keen().action == Action::kDie;
    }));
    // It shoots every 400 ticks.
    CHECK(steps > 400 / 6 && steps < 800 / 6);
}

// Six sparks hold the legs up, and what's in the middle all the rest.
void testMachine(const std::filesystem::path &tmp) {
    Rows rows = room("##                   K  * * * * * * H M ");
    rows[4][30] = 'L';
    rows[4][25] = 'l';
    writeLevel(tmp, kLastLevel, rows, {{{30, 11}, episode3::tile::kLegGround}, {{25, 9}, episode3::tile::kArmGround}});
    Played played(tmp, 3);
    Game &game = *played.game;
    played.mostSteps = 3000;
    game.progress.shots = 30;
    const std::unique_ptr<World> level = game.episode.level(game, kLastLevel);
    const auto things = [&](ThingKind kind) { return std::ranges::count(level->things(), kind, &Thing::kind); };
    std::map<ThingKind, std::pair<int, int>> rowsSeen = {{ThingKind::kLeg, {99, 0}}, {ThingKind::kArm, {99, 0}}};
    bool legsWithoutSparks = false;
    bool armsAlone = false;
    for (int step = 2; step < 3000; ++step)
        played.at[step] = [&, step] {
            game.god = true;
            // Shots, once the limbs have been up and down.
            if (step == 300 || step == 300 + 3)
                played.system.key(key::kRight, step == 300);
            if (step > 310 && step % 10 == 0) {
                played.system.key(key::kLCtrl, step % 20 == 0);
                played.system.key(key::kLAlt, step % 20 == 0);
            }
            for (const Thing &thing : level->things())
                if (const auto seen = rowsSeen.find(thing.kind); seen != rowsSeen.end()) {
                    seen->second.first = std::min(seen->second.first, thing.y);
                    seen->second.second = std::max(seen->second.second, thing.y);
                }
            const auto sparks = std::ranges::count(level->objects(), Kind::kSpark, &Object::kind);
            legsWithoutSparks = legsWithoutSparks || (!sparks && things(ThingKind::kLeg));
            armsAlone = armsAlone || (!things(ThingKind::kLeg) && things(ThingKind::kArm));
        };
    CHECK(level->play() == LevelEnd::kExit);
    CHECK(!legsWithoutSparks && armsAlone && !things(ThingKind::kArm));
    CHECK(rowsSeen[ThingKind::kLeg] == std::pair(4, 8) && rowsSeen[ThingKind::kArm] == std::pair(4, 8));
    CHECK(game.progress.score == 7000);
    // Nothing is left of what was in the machine's place.
    CHECK(level->level().tiles[17 * kWidth + 12] == episode3::tile::kAir);
    CHECK(std::ranges::none_of(level->objects(), [](const Object &o) { return o.kind == Kind::kMother; }));
}

// The sea monster takes Keen across, and a teleporter somewhere else.
void testMap(const std::filesystem::path &tmp) {
    const std::map<char, uint16_t> numbers = {{'K', 255},   {'~', 0x2000}, {'w', 0x2100}, {'_', 0x2200},
                                              {'1', 0xf12}, {'2', 0xf21},  {'3', 3}};
    Rows rows = room("##", "##");
    // Its way goes round; Keen stands in it on the left, and the land is on the right.
    rows[3] = "##        ~~~~~~~~~~~~~~~~~           ##";
    for (size_t row = 4; row < 12; ++row)
        rows[row] = "##        ~               ~           ##";
    rows[6][10] = 'w';
    rows[8][10] = 'K';
    rows[8][27] = '_';
    rows[8][30] = '1';
    rows[12] = rows[3];
    rows[14][5] = '2';
    writeLevel(tmp, 80, rows, {}, numbers);
    Played played(tmp, 3);
    Game &game = *played.game;
    played.mostSteps = 3000;
    const std::unique_ptr<Overworld> map = game.episode.map(game);
    played.system.answers = true;
    int landed = 0;
    int stepped = 0;
    for (int step = 2; step < 3000; ++step)
        played.at[step] = [&, step] {
            const Progress &now = game.progress;
            // It goes round only for him to stay on land with this held.
            if (step == 40)
                played.system.key(key::kRight, true);
            if (!landed && tileOf(now.mapX) >= 27) {
                landed = step;
                CHECK(tileOf(now.mapY) == 8);
            }
            if (landed && tileOf(now.mapX) == 30 && now.mapX % kTile == 0 && !stepped) {
                stepped = step;
                played.system.key(key::kRight, false);
                played.system.key(key::kLCtrl, true);
            }
            if (stepped && tileOf(now.mapX) == 5) {
                CHECK(tileOf(now.mapY) == 14);
                played.system.key(key::kLCtrl, false);
                game.toTitle = true;
            }
        };
    map->play();
    CHECK(landed && stepped && game.toTitle && tileOf(game.progress.mapX) == 5);
}

// Mortimer says his piece, and once the last level is done the game is.
void testEnding(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    writeLevel(dir, kLastLevel, room("##     K     EE", "##           EE"));
    Rows map = room("##", "##");
    map[8] = "##          K  1                      ##";
    writeLevel(dir, 80, map, {}, {{'K', 255}, {'1', kLastLevel}});
    Played played(dir, 3, tmp / "saves");
    std::filesystem::create_directories(tmp / "saves");
    Game &game = *played.game;
    played.mostSteps *= 2;
    played.system.answers = true;
    const std::unique_ptr<Overworld> overworld = game.episode.map(game);
    played.at[2] = [&] { played.system.key(key::kRight, true); };
    played.at[13] = [&] { played.system.key(key::kLCtrl, true); };
    played.at[16] = [&] { played.system.key(key::kLCtrl, false); };
    overworld->play();
    CHECK(game.progress.done[kLastLevel - 1] && !game.toTitle);
}

} // namespace

static const reluva::test::Suite
    kSuite("keen.unit.episode3",
           {
               {"a mother", [](const std::filesystem::path &tmp) { testMother(tmp / "game"); }},
               {"a meep", [](const std::filesystem::path &tmp) { testMeep(tmp / "game"); }},
               {"a foob", [](const std::filesystem::path &tmp) { testFoob(tmp / "game"); }},
               {"the ankh", [](const std::filesystem::path &tmp) { testAnkh(tmp / "game"); }},
               {"a cannon", [](const std::filesystem::path &tmp) { testCannon(tmp / "game"); }},
               {"the machine", [](const std::filesystem::path &tmp) { testMachine(tmp / "game"); }},
               {"the map", [](const std::filesystem::path &tmp) { testMap(tmp / "game"); }},
               {"the ending", [](const std::filesystem::path &tmp) { testEnding(tmp); }},
           });
