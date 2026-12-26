// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests of episode 4 as it's played, on a small game made here: the list of
// what moves, how Keen moves and what he touches, demos, and what's kept in
// files (src/engines/keen/galaxy/).
//
//   reluva-tests keen.unit.episode4

#include "common/developer.h"
#include "common/stream.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/graphics.h"
#include "engines/keen/galaxy/saves.h"
#include "engines/keen/galaxy/world.h"
#include "tests/engines/keen/played_galaxy.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::keen::galaxy;
using reluva::keen::test::PlayedGalaxy;

namespace {

void testObjects() {
    Objects objects;
    Object &first = objects.add();
    Object &second = objects.add();
    Object &third = objects.add();
    CHECK(objects.first() == &first && first.next == &second && third.previous == &second && !third.next);
    objects.remove(second);
    CHECK(first.next == &third && third.previous == &first);
    // The place given up last is used first, at the list's end.
    CHECK(&objects.add() == &second);
    CHECK(third.next == &second && !second.next);

    // One that there's no room for isn't in the list.
    for (int i = 3; i < Objects::kMost; ++i)
        objects.add();
    const Object &spare = objects.add();
    int count = 0;
    for (const Object *o = objects.first(); o; o = o->next, ++count)
        CHECK(o != &spare);
    CHECK(count == Objects::kMost);
}

void testButton() {
    Button button;
    CHECK(!button.take());
    button.set(true);
    CHECK(button.take() && !button.take());
    button.set(true); // still held
    CHECK(!button.take());
    button.set(false);
    button.set(true);
    CHECK(button.take());
}

void testDemoKeys() {
    const Demo demo{1, {{2, 5}, {1, 0x10}}};
    DemoPlayer player{&demo};
    CHECK(player.held() == 5 && player.held() == 5);
    CHECK(player.held() == 0x10 && player.over);
    CHECK(player.held() == 0x10);
}

void testScores() {
    Scores scores;
    for (size_t i = 0; i < Scores::kCount; ++i)
        scores.entries[i] = {"P" + std::to_string(i), int32_t(8000 - i * 1000), 1};
    CHECK(scores.placeOf({"", 9000, 0}) == 0);
    CHECK(scores.placeOf({"", 8000, 1}) == 1); // below one that's as good
    CHECK(scores.placeOf({"", 8000, 2}) == 0); // those rescued tell equal ones apart
    CHECK(scores.placeOf({"", 1000, 1}) == Scores::kCount);
    scores.insert(6, {"New", 2500, 3});
    CHECK(scores.entries[6].name == "New" && scores.entries[7].name == "P6" && scores.entries[5].name == "P5");
    const Scores again = Scores::load(scores.save());
    for (size_t i = 0; i < Scores::kCount; ++i)
        CHECK(again.entries[i].name == scores.entries[i].name && again.entries[i].score == scores.entries[i].score &&
              again.entries[i].rescued == scores.entries[i].rescued);
}

// Keen walks to the points, and out at the level's right edge.
void testWalk(const std::filesystem::path &tmp) {
    PlayedGalaxy played(tmp, 4);
    World &world = played.start(1);
    CHECK(played.play(30) == Leaving::kNot); // until he has landed
    const uint16_t startX = world.keen.x;
    CHECK(played.play(10) == Leaving::kNot);
    CHECK(world.keen.x == startX && world.keen.ground == 1 && played.game->progress.score == 0);
    played.system.key(key::kRight, true);
    CHECK(played.play(5) == Leaving::kNot);
    CHECK(world.keen.facingX == 1 && world.keen.x > startX);
    CHECK(played.play(1000) == Leaving::kDone);
    CHECK(played.game->progress.score > 0);
    CHECK(world.level.front(12, 20) == 0 && world.level.front(14, 20) == 0);
}

void testWall(const std::filesystem::path &tmp) {
    PlayedGalaxy played(tmp, 4);
    World &world = played.start(1);
    played.system.key(key::kLeft, true);
    CHECK(played.play(100) == Leaving::kNot);
    CHECK(world.keen.wallLeft == 1 && world.keen.box.left == 2 * kTile);
}

// A jump goes higher the longer it's held, and he comes down again.
void testJump(const std::filesystem::path &tmp) {
    std::array<int, 2> highest{};
    for (const bool isLong : {false, true}) {
        PlayedGalaxy played(tmp, 4);
        const World &world = played.start(1);
        CHECK(played.play(10) == Leaving::kNot);
        const int ground = world.keen.y;
        int top = ground;
        played.system.key(key::kLCtrl, true);
        for (int step = 0; step < 60; ++step) {
            if (step == (isLong ? 30 : 1))
                played.system.key(key::kLCtrl, false);
            CHECK(played.play(1) == Leaving::kNot);
            top = std::min(top, int(world.keen.y));
        }
        CHECK(world.keen.y == ground && world.keen.ground == 1);
        highest[size_t(isLong)] = ground - top;
    }
    CHECK(highest[0] > kTile && highest[1] > highest[0]);
}

void testDeath(const std::filesystem::path &tmp) {
    for (const bool isGod : {false, true}) {
        PlayedGalaxy played(tmp, 4);
        World &world = played.start(2);
        played.game->god = isGod;
        CHECK(played.play(10) == Leaving::kNot);
        world.placeKeen(16, 20);
        CHECK(played.play(300) == (isGod ? Leaving::kNot : Leaving::kDied));
    }
}

// The keys for testing, which only developers have.
void testDeveloperKeys(const std::filesystem::path &tmp) {
    for (const bool isDeveloper : {false, true}) {
        setDeveloperMode(isDeveloper);
        const bool has = isDeveloper && kDeveloperKeys;
        PlayedGalaxy played(tmp, 4);
        World &world = played.start(1);
        played.game->cheats = true;
        played.system.slowly = true;
        const auto run = [&] {
            constexpr int kSteps = 60;
            constexpr uint32_t kStepMillis = 43;
            for (int step = 0; step < kSteps; ++step) {
                played.system.delayMillis(kStepMillis);
                if (const Leaving how = played.play(1); how != Leaving::kNot)
                    return how;
            }
            return Leaving::kNot;
        };
        const auto press = [&](uint32_t code) {
            played.system.key(key::kF1 + 9, true);
            played.system.tap(code);
            played.system.key(key::kF1 + 9, false);
        };
        CHECK(run() == Leaving::kNot);
        press('b');
        for (const uint32_t code : {uint32_t('1'), uint32_t('2'), key::kReturn})
            if (has)
                played.system.tap(code);
        CHECK(run() == Leaving::kNot);
        CHECK(played.console.border() == (has ? 12 : 0));
        CHECK(played.system.width() == (has ? 336 : 320) && played.system.height() == (has ? 212 : 200));

        press('y');
        CHECK(run() == Leaving::kNot);
        CHECK(world.markedTiles.empty() == !has);

        // Each of these waits for a key.
        for (const uint32_t code : {uint32_t('c'), uint32_t('m'), uint32_t('t')}) {
            press(code);
            if (has)
                played.system.tap(key::kEscape);
            CHECK(run() == Leaving::kNot);
        }
        played.system.tap(key::kF1 + 8);
        if (has)
            played.system.tap(key::kEscape);
        CHECK(run() == Leaving::kNot);
        CHECK(played.console.border() == (has ? 12 : 0));

        press('d');
        if (has) {
            played.system.tap('2');
            played.system.tap(key::kReturn);
        }
        CHECK(run() == (has ? Leaving::kReplay : Leaving::kNot));
        CHECK(played.game->request.record == (has ? std::optional(2) : std::nullopt));
    }
    setDeveloperMode(true);
}

// A demo is recorded, and goes the same way when it's played.
void testRecording(const std::filesystem::path &tmp) {
    if (!kDeveloperKeys)
        return;
    const std::filesystem::path saves = tmp / "saves";
    std::filesystem::create_directories(saves);
    PlayedGalaxy played(tmp / "game", 4, saves);
    Game &game = *played.game;
    game.cheats = true;
    game.recording = Demo{.level = 1, .keys = {}};
    keen::test::KeySystem &system = played.system;
    system.slowly = true;
    played.console.setPace(nullptr); // so that time goes by
    for (int i = 0; i < 20; ++i)
        system.tap('z'); // of no use, for the time it takes
    system.key(key::kRight, true);
    system.tap(key::kLCtrl);
    system.key(key::kRight, false);
    system.key(key::kF1 + 9, true);
    system.key('d', true);
    system.key('d', false);
    system.key(key::kF1 + 9, false);
    system.tap('7');
    system.tap(key::kReturn);
    const World &first = played.start(1);
    CHECK(played.play(1) == Leaving::kDone);
    CHECK(!game.recording);
    const int x = first.keen.x;
    const int y = first.keen.y;
    const int place = game.random.place();

    Demo demo;
    std::vector<uint8_t> file;
    CHECK(readFile(saves / "DEMO7.CK4", file));
    CHECK(!readDemo(file, demo));
    CHECK(demo.level == 1 && demo.keys.size() >= 4);
    system.events.clear();
    game.demo = {.demo = &demo};
    const World &again = played.start(1);
    CHECK(played.play(1) == Leaving::kDone);
    CHECK(game.demo.over);
    CHECK(again.keen.x == x && again.keen.y == y && game.random.place() == place);
}

void testSaves(const std::filesystem::path &tmp) {
    const std::filesystem::path saves = tmp / "saves";
    std::filesystem::create_directories(saves);
    PlayedGalaxy played(tmp / "game", 4, saves);
    Game &game = *played.game;
    game.progress.level = 1;
    game.progress.score = 123456;
    game.progress.keys = {1, 0, 2, 0};
    game.progress.done[3] = true;
    game.progress.gear = true;
    World &world = played.start(1);
    played.system.key(key::kRight, true);
    CHECK(played.play(40) == Leaving::kNot);

    CHECK(!saveName(game, 0) && !loadGame(game, 0));
    CHECK(saveGame(game, 0, "One"));
    CHECK(saveName(game, 0) == "One" && !saveName(game, 1));
    const std::optional<SavedGame> kept = loadGame(game, 0);
    CHECK(kept.has_value());
    if (!kept)
        return;
    CHECK(kept->progress.score == game.progress.score && kept->progress.keys == game.progress.keys);
    CHECK(kept->progress.done == game.progress.done && kept->progress.gear && kept->progress.level == 1);
    CHECK(kept->planes[1] == world.level.plane(Plane::kFront));

    // Going on from it is as if nothing had been.
    const uint8_t place = game.random.place();
    const uint16_t oldX = world.keen.x;
    game.progress = kept->progress;
    played.world = std::make_unique<World>(game, game.map(1), *kept);
    game.random.setPlace(place);
    CHECK(played.world->keen.x == oldX && played.world->keen.kind == keen::galaxy::kind::kKeen);
    CHECK(std::exchange(played.world->paused, false)); // until a key's pressed
    CHECK(played.play(1000) == Leaving::kDone);

    // Damaged ones are refused, or are read as something that can be played.
    const std::vector<uint8_t> whole = packGame(*played.world, "Whole");
    SavedGame out;
    CHECK(unpackGame(whole, played.data, out) && out.name == "Whole");
    for (size_t size = 0; size < whole.size(); size += 7)
        CHECK(!unpackGame({whole.begin(), whole.begin() + ptrdiff_t(size)}, played.data, out));
    for (size_t i = 0; i < whole.size(); ++i) {
        std::vector<uint8_t> changed = whole;
        changed[i] = uint8_t(~changed[i]);
        if (unpackGame(changed, played.data, out)) {
            played.world.reset();
            played.world = std::make_unique<World>(game, game.map(out.progress.level), out);
        }
    }
    std::vector<uint8_t> other = whole;
    other[2] = '5';
    CHECK(!unpackGame(other, played.data, out));
}

void testSettings(const std::filesystem::path &tmp) {
    const std::filesystem::path saves = tmp / "saves";
    std::filesystem::create_directories(saves);
    {
        PlayedGalaxy played(tmp / "game", 4, saves);
        Game &game = *played.game;
        game.scores.entries[2] = {"Third", 777, 4};
        game.options.scoreBox = false;
        game.options.twoButtons = true;
        KeyChoice keys;
        keys.jump = 0x1e;
        keys.directions[1] = 0x11;
        played.console.setKeyChoice(keys);
        played.console.setMusicOn(false);
        played.console.setSoundCard(SoundCard::kSpeaker);
        saveSettings(game);
    }
    PlayedGalaxy played(tmp / "game", 4, saves);
    const Game &game = *played.game;
    CHECK(game.scores.entries[2].name == "Third" && game.scores.entries[2].score == 777);
    CHECK(!game.options.scoreBox && game.options.twoButtons && !game.options.smooth);
    CHECK(played.console.keyChoice().jump == 0x1e && played.console.keyChoice().directions[1] == 0x11);
    CHECK(!played.console.musicOn() && played.console.soundCard() == SoundCard::kSpeaker);

    // Both the keys chosen in the game and the launcher's do things.
    CHECK(played.console.controls().y == 0);
    played.system.key('w', true);
    CHECK(played.console.controls().y == -1);
    played.system.key('w', false);
    played.system.key(key::kDown, true);
    CHECK(played.console.controls().y == 1);
}

} // namespace

static const reluva::test::Suite
    kSuite("keen.unit.episode4",
           {
               {"the list of objects", [](const std::filesystem::path &) { testObjects(); }},
               {"buttons", [](const std::filesystem::path &) { testButton(); }},
               {"a demo's keys", [](const std::filesystem::path &) { testDemoKeys(); }},
               {"high scores", [](const std::filesystem::path &) { testScores(); }},
               {"walking", [](const std::filesystem::path &tmp) { testWalk(tmp); }},
               {"a wall", [](const std::filesystem::path &tmp) { testWall(tmp); }},
               {"jumping", [](const std::filesystem::path &tmp) { testJump(tmp); }},
               {"dying", [](const std::filesystem::path &tmp) { testDeath(tmp); }},
               {"keys for testing", [](const std::filesystem::path &tmp) { testDeveloperKeys(tmp); }},
               {"recording a demo", [](const std::filesystem::path &tmp) { testRecording(tmp); }},
               {"saved games", [](const std::filesystem::path &tmp) { testSaves(tmp); }},
               {"settings", [](const std::filesystem::path &tmp) { testSettings(tmp); }},
           });
