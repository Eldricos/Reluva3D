// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests of what only episode 2 has, on a small game made here: its
// creatures, the cities and the two ways that it ends. What it shares with
// episode 1 is in episode1.cpp.

#include "engines/keen/vorticons/art.h"
#include "engines/keen/vorticons/episode2/episode.h"
#include "engines/keen/vorticons/movement.h"
#include "engines/keen/vorticons/overworld.h"
#include "engines/keen/vorticons/progress.h"
#include "engines/keen/vorticons/saves.h"
#include "engines/keen/vorticons/scores.h"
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
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::keen;
using namespace reluva::keen::vorticons;
using keen::test::Played;

constexpr int kCity = 4; // the first level with one
constexpr size_t kWidth = 40;

// Numbers in a level.
const std::map<char, uint16_t> kObjects = {{'K', 255}, {'Y', 2}, {'E', 3}, {'S', 4}, {'P', 6}, {'*', 7}};

std::vector<std::string> room(const std::string &row15, const std::string &row16) {
    std::vector<std::string> rows(20, "##" + std::string(kWidth - 4, ' ') + "##");
    for (const size_t row : {0, 1, 17, 18, 19})
        rows[row] = std::string(kWidth, '#');
    rows[15] = row15;
    rows[16] = row16;
    for (const size_t row : {15, 16})
        rows[row].resize(kWidth, '#');
    return rows;
}

void writeLevel(const std::filesystem::path &dir, int number, const std::vector<std::string> &rows) {
    if (!std::filesystem::exists(dir))
        keen::test::makePlayable(dir, 2);
    const std::string name = "LEVEL" + std::string(number < 10 ? "0" : "") + std::to_string(number) + ".CK2";
    reluva::test::writeFile(dir / name, keen::test::makeLevel(rows, kObjects));
}

void testProgress() {
    Progress progress;
    progress.cities = {true, false, false, true, false, false, false, true};
    CHECK(progress.citiesSaved() == 3);
    const std::vector<uint8_t> file = progress.save();
    CHECK(file.size() == Progress::kSize && file[74] == 1 && file[76] == 0 && file[80] == 1 && file[88] == 1);
    Progress again;
    CHECK(Progress::load(file, again));
    CHECK(again.cities == progress.cities);

    Scores scores;
    scores.insert(0, {700, "SOMEONE", {}, 5});
    Scores later;
    CHECK(Scores::load(scores.save(), later));
    CHECK(later.entries[0].cities == 5);
}

// Whatever touches the spark saves the city, but only a shot breaks the weapon.
void testCity(const std::filesystem::path &tmp) {
    writeLevel(tmp, kCity,
               room("##     K   *                            ", "##                                      "));
    Played played(tmp, 2);
    played.game->progress.shots = 1;
    const std::unique_ptr<World> level = played.game->episode.level(*played.game, kCity);
    const auto shoot = [&](bool down) {
        played.system.key(key::kLCtrl, down);
        played.system.key(key::kLAlt, down);
    };
    const auto spark = [&] {
        return std::ranges::any_of(level->objects(), [](const Object &o) { return o.kind == Kind::kSpark; });
    };
    played.at[5] = [&] {
        CHECK(spark() && !played.game->progress.cities[0]);
        played.system.key(key::kRight, true);
    };
    played.at[8] = [&] {
        played.system.key(key::kRight, false);
        shoot(true);
    };
    played.at[60] = [&] {
        CHECK(!spark() && played.game->progress.cities[0]);
        CHECK(played.game->progress.score == 10000);
        // Broken from its middle on.
        CHECK(level->level().tiles[15 * kWidth + 11] != ' ');
        CHECK(std::ranges::any_of(level->things(), [](const Thing &t) { return t.kind == ThingKind::kWeapon; }));
    };
    played.at[500] = [&] {
        CHECK(std::ranges::none_of(level->things(), [](const Thing &t) { return t.kind == ThingKind::kWeapon; }));
        played.game->toTitle = true;
    };
    CHECK(level->play() == LevelEnd::kToTitle);
}

// A city saved in a level that Keen dies in isn't saved.
void testLostCity(const std::filesystem::path &tmp) {
    writeLevel(tmp, kCity,
               room("##     K * E                            ", "##                                      "));
    Played played(tmp, 2);
    const std::unique_ptr<World> level = played.game->episode.level(*played.game, kCity);
    bool saved = false;
    for (int step = 1; step < Played::kMostSteps; ++step)
        played.at[step] = [&] { saved = saved || played.game->progress.cities[0]; };
    played.at[2] = [&] { played.system.key(key::kRight, true); };
    CHECK(level->play() == LevelEnd::kDied);
    CHECK(saved && !played.game->progress.cities[0]);
}

// A youth knocks Keen over for a while and an elite takes three shots; a scrub goes up a wall with him.
void testCreatures(const std::filesystem::path &tmp) {
    writeLevel(tmp, 1, room("##     K  Y                             ", "##                                      "));
    writeLevel(tmp, 2, room("##         K   E                        ", "##                                      "));
    std::vector<std::string> rows =
        room("##    S                                 ", "##                                      ");
    rows[13][6] = 'K';
    writeLevel(tmp, 3, rows);
    Played played(tmp, 2);
    Game &game = *played.game;
    bool frozen = false;
    std::unique_ptr<World> level = game.episode.level(game, 1);
    for (int step = 1; step < 400; ++step)
        played.at[step] = [&] { frozen = frozen || level->objects()[0].action == Action::kFrozen; };
    played.at[400] = [&] {
        CHECK(level->objects()[0].action != Action::kDie);
        game.toTitle = true;
    };
    CHECK(level->play() == LevelEnd::kToTitle);
    CHECK(frozen);

    played.at.clear();
    played.steps = 0;
    game.toTitle = false;
    game.progress.shots = 30;
    level = game.episode.level(game, 2);
    size_t first = 0;
    int fired = 0;
    // Turned towards it, and shot at it until it lies there.
    played.at[2] = [&] {
        game.god = true;
        played.system.key(key::kRight, true);
    };
    played.at[4] = [&] { played.system.key(key::kRight, false); };
    for (int step = 6; step < 300; ++step)
        played.at[step] = [&, step] {
            const bool down = step % 12 < 6;
            if (step % 6)
                return;
            played.system.key(key::kLCtrl, down);
            played.system.key(key::kLAlt, down);
            const Object &elite = level->objects()[1];
            if (elite.action == Action::kLie && !first) {
                first = size_t(step);
                fired = 30 - game.progress.shots;
            }
            if (first)
                game.toTitle = true;
        };
    (void)level->play();
    CHECK(first && fired >= 3);

    played.at.clear();
    played.steps = 0;
    game.toTitle = false;
    level = game.episode.level(game, 3);
    int32_t highest = 15 * kTile;
    for (int step = 1; step < 300; ++step)
        played.at[step] = [&] { highest = std::min(highest, level->objects()[0].y); };
    played.at[300] = [&] { game.toTitle = true; };
    CHECK(level->play() == LevelEnd::kToTitle);
    CHECK(tileOf(highest) < 8);
}

// The button beside the weapon destroys the earth, and with it the game.
void testEarth(const std::filesystem::path &tmp) {
    constexpr uint16_t kLight = 0x1e0;
    std::vector<std::string> rows =
        room("##          K                           ", "##                                      ");
    std::vector<uint16_t> tiles;
    std::vector<uint16_t> objects;
    for (const std::string &row : rows)
        for (const char c : row) {
            tiles.push_back(uint8_t(c == 'K' ? ' ' : c));
            objects.push_back(c == 'K' ? 255 : 0);
        }
    tiles[15 * kWidth + 12] = kLight;
    if (!std::filesystem::exists(tmp))
        keen::test::makePlayable(tmp, 2);
    // What tells this button from a light's is three tiles right of it and five down, in the ground.
    tiles.insert(tiles.end(), tiles.end() - long(kWidth), tiles.end());
    objects.resize(tiles.size());
    tiles[20 * kWidth + 15] = tile::kEarthShaker;
    reluva::test::writeFile(tmp / "LEVEL01.CK2", keen::test::makeLevel(int(kWidth), tiles, objects));
    Played played(tmp, 2);
    Game &game = *played.game;
    const std::unique_ptr<World> level = game.episode.level(game, 1);
    played.at[10] = [&] { played.system.key(key::kLAlt, true); };
    CHECK(level->play() == LevelEnd::kLitUp);
}

// Keen leaves the last city that was left, and goes home.
void testEnding(const std::filesystem::path &tmp) {
    Played played(tmp / "game", 2, tmp / "saves");
    std::filesystem::create_directories(tmp / "saves");
    Game &game = *played.game;
    game.progress.cities.fill(true);
    played.mostSteps *= 2;
    const std::unique_ptr<Overworld> map = game.episode.map(game);
    played.system.answers = true;
    played.at[2] = [&] { played.system.key(key::kRight, true); };
    played.at[13] = [&] { played.system.key(key::kLCtrl, true); };
    played.at[16] = [&] { played.system.key(key::kLCtrl, false); };
    // The game ends here, not as it's told to.
    map->play();
    CHECK(game.progress.done[0] && !game.toTitle);
    CHECK(loadScores(game).entries[0].cities == 8);
}

} // namespace

static const reluva::test::Suite
    kSuite("keen.unit.episode2",
           {
               {"progress", [](const std::filesystem::path &) { testProgress(); }},
               {"a city", [](const std::filesystem::path &tmp) { testCity(tmp / "game"); }},
               {"a city lost", [](const std::filesystem::path &tmp) { testLostCity(tmp / "game"); }},
               {"creatures", [](const std::filesystem::path &tmp) { testCreatures(tmp / "game"); }},
               {"the earth", [](const std::filesystem::path &tmp) { testEarth(tmp / "game"); }},
               {"the ending", [](const std::filesystem::path &tmp) { testEnding(tmp); }},
           });
