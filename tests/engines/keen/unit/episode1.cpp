// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests of episode 1 as it's played, on a small game made here: what Keen
// takes and meets in a level, the map, saves and scores, keys and drawing.
// Whether it all moves as the original does is for the game-files tests, and
// for tools/keen-re/, which compares the two.

#include "common/headless_system.h"
#include "common/stream.h"
#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/data.h"
#include "engines/keen/vorticons/art.h"
#include "engines/keen/vorticons/episode.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/movement.h"
#include "engines/keen/vorticons/overworld.h"
#include "engines/keen/vorticons/saves.h"
#include "engines/keen/vorticons/world.h"
#include "tests/engines/keen/fake_data.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::keen;
using namespace reluva::keen::vorticons;

class KeySystem : public HeadlessSystem {
public:
    void key(uint32_t key, bool down) {
        Event event;
        event.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        event.key = key;
        events.push_back(event);
    }
    void tap(uint32_t code) {
        key(code, true);
        key(code, false);
    }
    bool pollEvent(Event &event) override {
        if (events.empty() || getMillis() < _next)
            return false;
        event = events.front();
        events.pop_front();
        if (slowly)
            _next = getMillis() + 100;
        return true;
    }
    // Whatever waits is given an Enter every second.
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        if (!answers || getMillis() / 1000 == _answered)
            return;
        _answered = getMillis() / 1000;
        tap(key::kReturn);
    }

    std::deque<Event> events;
    bool answers = false;
    bool slowly = false; // as a person types

private:
    uint64_t _next = 0;
    uint64_t _answered = 0;
};

// The made-up game, with its own keys, and steps of 6 ticks however fast it's run.
struct Played {
    explicit Played(const std::filesystem::path &dir, const std::filesystem::path &saves = {},
                    const std::map<std::string, std::string> &settings = {})
        : console(system, settings, sounds, [](bool) { return true; }) {
        if (!std::filesystem::exists(dir / "KEEN1.EXE"))
            keen::test::makeEpisode1(dir);
        CHECK(!load(dir, 1, data));
        CHECK(!check(data));
        CHECK(!console.start());
        Random::Tables tables;
        for (size_t i = 0; i < tables.numbers.size(); ++i)
            tables.numbers[i] = uint8_t(i * 7);
        for (size_t i = 0; i < tables.addends.size(); ++i)
            tables.addends[i] = uint16_t(i * 1000 + 1);
        game = std::make_unique<Game>(data, console, Random(tables, 0), dir, saves);
        game->startNew();
        console.setPace([this] {
            if (++steps > kMostSteps)
                throw GameLeft{};
            if (const auto now = at.find(steps); now != at.end())
                now->second();
            return Console::kLeastTicks;
        });
    }

    static constexpr int kMostSteps = 600;
    KeySystem system;
    std::vector<SoundEffect> sounds;
    Data data;
    Console console;
    std::unique_ptr<Game> game;
    int steps = 0;
    std::map<int, std::function<void()>> at; // what happens at a step
};

void testRandom() {
    Random::Tables tables;
    for (size_t i = 0; i < tables.numbers.size(); ++i)
        tables.numbers[i] = uint8_t(255 - i);
    for (size_t i = 0; i < tables.addends.size(); ++i)
        tables.addends[i] = uint16_t(i * i);
    Random random(tables, 254);
    CHECK(random.next() == 0);
    CHECK(random.next() == 255);
    CHECK(random.place() == 0);
    Random same(tables, 254);
    bool all = true;
    for (int i = 0; i < 1000; ++i) {
        const int value = same.upTo(12);
        all = all && value >= 0 && value <= 12;
    }
    CHECK(all);
}

void testProgress() {
    Progress progress;
    progress.parts = {true, false, false, true};
    progress.pogo = true;
    progress.done[15] = true;
    progress.lives = 3;
    progress.shots = 12;
    progress.score = 123456;
    progress.mapX = 5 * kTile;
    progress.mapViewY = 7 * kTile;
    const std::vector<uint8_t> file = progress.save();
    CHECK(file.size() == Progress::kSize);
    // The parts aren't together: the second one follows the pogo stick.
    CHECK(file[0] == 1 && file[4] == 1 && file[6] == 1 && file[8] == 0);
    Progress again;
    CHECK(Progress::load(file, again));
    CHECK(again.save() == file);
    CHECK(again.parts == progress.parts && again.done == progress.done && again.score == 123456);
    CHECK(!Progress::load(std::span(file).first(91), again));
}

void testScores() {
    Scores scores;
    for (size_t i = 0; i < Scores::kCount; ++i)
        scores.entries[i] = {int32_t(700 - i * 100), "NAME" + std::to_string(i), {}};
    CHECK(scores.placeOf(701) == 0);
    // One as good stays above.
    CHECK(scores.placeOf(600) == 2);
    CHECK(scores.placeOf(100) == Scores::kCount);
    scores.insert(2, {600, "TWELVE CHARS", {false, true, false, false}});
    CHECK(scores.entries[3].name == "NAME2" && scores.entries[6].name == "NAME5");
    scores.insert(Scores::kCount, {1, "NOBODY", {}});
    const std::vector<uint8_t> file = scores.save();
    CHECK(file.size() == Scores::kSize);
    Scores again;
    CHECK(Scores::load(file, again));
    CHECK(again.entries[2].name == "TWELVE CHARS" && again.entries[2].parts[1] && again.entries[2].score == 600);
    CHECK(!Scores::load(std::span(file).first(10), again));
}

void testMovement() {
    // A wall from tile 5 on, and a floor from tile 3 down.
    const auto wall = [](int x, int y, Side side) {
        return (side == kRightSide && x == 5) || (side == kBottomSide && y == 3);
    };
    Object o;
    o.box = {4 * kTile, 2 * kTile, 5 * kTile - 2 * kPixel, 3 * kTile - 3 * kPixel};
    o.moveX = 3 * kPixel;
    CHECK(moveToWall(o, wall) == kRightSide);
    CHECK(o.moveX == 2 * kPixel - 1 && o.box.right == 5 * kTile - 1);
    o.moveX = 0;
    o.moveY = 5 * kPixel;
    CHECK(moveToWall(o, wall) == kBottomSide);
    CHECK(o.box.bottom == 3 * kTile - 1);
    o.moveX = -kPixel;
    o.moveY = 0;
    CHECK(moveToWall(o, wall) == 0 && o.moveX == -kPixel);
}

// Right, past everything on the floor, to the way out.
void testLevel(const std::filesystem::path &tmp) {
    Played played(tmp / "game");
    Game &game = *played.game;
    const std::unique_ptr<World> level = game.episode.level(game, 1);
    World &world = *level;
    played.at[3] = [&] {
        CHECK(world.objects().size() == 1 && world.objects()[0].kind == Kind::kKeen);
        played.system.key(key::kRight, true);
    };
    CHECK(world.play() == LevelEnd::kExit);
    const Progress &progress = game.progress;
    CHECK(progress.score == 500 + 10000);
    CHECK(progress.pogo && progress.shots == 5 && progress.parts[0] && !progress.parts[1]);
    CHECK(progress.lives == 4);
    // The key is used up, and the door open.
    CHECK(progress.keys[0] == 0);
    CHECK(world.level().tiles[size_t(15 * 40 + 18)] != 'D');
}

void testDeath(const std::filesystem::path &tmp) {
    Played played(tmp / "game");
    const std::unique_ptr<World> level = played.game->episode.level(*played.game, 2);
    World &world = *level;
    played.at[1] = [&] { played.system.key(key::kRight, true); };
    CHECK(world.play() == LevelEnd::kDied);
    CHECK(world.objects()[0].kind == Kind::kNone);
    // Lives are the map's to count.
    CHECK(played.game->progress.lives == 4);
}

void testJump(const std::filesystem::path &tmp) {
    Played played(tmp / "game");
    const std::unique_ptr<World> level = played.game->episode.level(*played.game, 2);
    World &world = *level;
    int32_t ground = 0;
    int32_t highest = 0;
    played.at[10] = [&] {
        ground = highest = world.objects()[0].y;
        played.system.key(key::kLCtrl, true);
    };
    for (int step = 11; step < 80; ++step)
        played.at[step] = [&] { highest = std::min(highest, world.objects()[0].y); };
    played.at[30] = [&] { played.system.key(key::kLCtrl, false); };
    played.at[80] = [&] {
        CHECK(ground == 15 * kTile + kTile / 2 || tileOf(ground) == 15);
        // Two or three tiles up, and back down.
        CHECK(ground - highest > 2 * kTile && ground - highest < 5 * kTile);
        CHECK(world.objects()[0].y == ground);
        played.game->toTitle = true;
    };
    CHECK(world.play() == LevelEnd::kToTitle);
}

// A Yorp pushes; Keen's shot kills it; without shots there are none.
void testCreatures(const std::filesystem::path &tmp) {
    keen::test::makeEpisode1(tmp / "game");
    std::vector<std::string> rows(20, "##" + std::string(36, ' ') + "##");
    for (const size_t row : {0, 1, 17, 18, 19})
        rows[row] = std::string(40, '#');
    rows[15] = "##     K   Y                            ##";
    rows[15].resize(40, '#');
    reluva::test::writeFile(tmp / "game" / "LEVEL03.CK1", keen::test::makeLevel(rows, {{'K', 255}, {'Y', 1}}));
    Played played(tmp / "game");
    played.game->progress.shots = 1;
    const std::unique_ptr<World> level = played.game->episode.level(*played.game, 3);
    World &world = *level;
    const auto shoot = [&](bool down) {
        played.system.key(key::kLCtrl, down);
        played.system.key(key::kLAlt, down);
    };
    size_t most = 0;
    for (int step = 1; step < 200; ++step)
        played.at[step] = [&] { most = std::max(most, world.objects().size()); };
    played.at[5] = [&] {
        CHECK(world.objects().size() == 2 && world.objects()[1].kind == Kind::kYorp);
        played.system.key(key::kRight, true);
    };
    played.at[8] = [&] {
        played.system.key(key::kRight, false);
        shoot(true);
    };
    played.at[40] = [&] { shoot(false); };
    played.at[199] = [&] {
        CHECK(most == 3);
        CHECK(played.game->progress.shots == 0);
        CHECK(world.objects()[1].action == Action::kLie && world.objects()[1].contact == Contact::kNothing);
        played.game->toTitle = true;
    };
    CHECK(world.play() == LevelEnd::kToTitle);
}

// What's left of a level in the next: the pictures Keen went through, and the buttons held.
void testNextLevel(const std::filesystem::path &tmp) {
    Played played(tmp);
    Game &game = *played.game;
    game.progress.pogo = true;
    std::unique_ptr<World> world;
    const auto tap = [&](int step) {
        played.at[step] = [&] { played.system.key(key::kLAlt, true); };
        played.at[step + 1] = [&] { played.system.key(key::kLAlt, false); };
    };
    int first = -1;
    const auto look = [&] {
        const Object &o = world->objects().front();
        if (first < 0 && o.action == Action::kPogoGround && o.time > 0)
            first = o.picture;
    };
    tap(20);
    for (int step = 22; step < 60; ++step)
        played.at[step] = look;
    // Held as the level's left.
    played.at[60] = [&] { played.system.key(key::kLAlt, true); };
    played.at[62] = [&] { game.toTitle = true; };
    world = game.episode.level(game, 1);
    CHECK(world->play() == LevelEnd::kToTitle);
    CHECK(first == 1);

    game.toTitle = false;
    played.steps = 0;
    played.at.clear();
    first = -1;
    // Still held, so it isn't pressed again.
    played.at[8] = [&] {
        CHECK(world->objects().front().action == Action::kWalk);
        played.system.key(key::kLAlt, false);
    };
    tap(20);
    for (int step = 22; step < 60; ++step)
        played.at[step] = look;
    played.at[60] = [&] { game.toTitle = true; };
    world = game.episode.level(game, 1);
    CHECK(world->play() == LevelEnd::kToTitle);
    CHECK(first == sprite::kPogoRight + 1);
}

// From the map into the first level and out of it again.
void testMap(const std::filesystem::path &tmp) {
    Played played(tmp / "game", tmp / "saves");
    Game &game = *played.game;
    CHECK(tileOf(game.progress.mapX) == 12 && tileOf(game.progress.mapY) == 8);
    const std::unique_ptr<Overworld> map = game.episode.map(game);
    played.system.answers = true;
    played.at[2] = [&] { played.system.key(key::kRight, true); };
    // Once he's in front of the level.
    played.at[13] = [&] { played.system.key(key::kLCtrl, true); };
    played.at[16] = [&] { played.system.key(key::kLCtrl, false); };
    int entered = 0;
    for (int step = 17; step < Played::kMostSteps; ++step)
        played.at[step] = [&] {
            if (!entered && game.progress.pogo)
                entered = played.steps;
            // Out of it once the level's done.
            if (game.progress.done[0])
                game.toTitle = true;
        };
    map->play();
    CHECK(entered && game.progress.done[0] && !game.progress.done[1]);
    CHECK(tileOf(game.progress.mapX) >= 13 && tileOf(game.progress.mapX) <= 15);
}

void testSaves(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "saves");
    Played played(tmp / "game", tmp / "saves");
    Game &game = *played.game;
    CHECK(!hasSave(game, '3') && !loadGame(game, '3'));
    game.progress.score = 700;
    CHECK(saveGame(game, '3'));
    CHECK(std::filesystem::exists(tmp / "saves" / "SAVED3.CK1"));
    // Nothing goes into the game's own folder, though one of the original's there is found.
    CHECK(!std::filesystem::exists(tmp / "game" / "SAVED3.CK1"));
    game.progress.score = 900;
    reluva::test::writeFile(tmp / "game" / "saved4.ck1", game.progress.save());
    game.startNew();
    CHECK(loadGame(game, '3') && game.progress.score == 700);
    CHECK(loadGame(game, '4') && game.progress.score == 900);
    // One that isn't a saved game is there, but isn't loaded.
    reluva::test::writeFile(tmp / "saves" / "SAVED5.CK1", {1, 2, 3});
    CHECK(hasSave(game, '5') && !loadGame(game, '5') && game.progress.score == 900);

    Scores scores = loadScores(game);
    CHECK(scores.entries[0].score == 100 && scores.entries[6].score == 100);
    scores.insert(0, {5000, "SOMEONE", {}});
    saveScores(game, scores);
    CHECK(loadScores(game).entries[0].name == "SOMEONE");

    KeyChoice keys = Console::kDefaultKeys;
    keys[8] = 0x1e;
    played.console.setKeyChoice(keys);
    played.console.setSoundOn(false);
    saveControls(game);
    Played later(tmp / "game", tmp / "saves");
    loadControls(*later.game);
    CHECK(later.console.keyChoice() == keys && !later.console.soundOn());

    // Without a folder for saves, nothing is written.
    Played nowhere(tmp / "other");
    const auto count = [&] {
        return std::distance(std::filesystem::directory_iterator(tmp / "other"), std::filesystem::directory_iterator());
    };
    const auto before = count();
    (void)saveGame(*nowhere.game, '1');
    saveScores(*nowhere.game, scores);
    saveControls(*nowhere.game);
    CHECK(count() == before);
}

void testKeys(const std::filesystem::path &tmp) {
    CHECK(scanCode('a') == 0x1e && scanCode('1') == 0x02 && scanCode(key::kF1 + 4) == 0x3f);
    CHECK(scanCode(key::kUnknown) == 0);
    CHECK(keyCharacter(0x1e) == 'a' && keyCharacter(0x48) == 1 && keyCharacter(0x1d) == 0);

    // The jump on another key: the old one is then nobody's, but can be typed with.
    Played played(tmp / "game", {},
                  {{"binding.game.jump", "key:Z"}, {"binding.game.shoot", "key:X"}, {"binding.game.status", "key:K"}});
    Console &console = played.console;
    KeySystem &system = played.system;
    system.key(key::kUp, true);
    system.key(key::kRight, true);
    Controls controls = console.controls();
    CHECK(controls.direction == 1 && !controls.button());
    system.key(key::kUp, false);
    system.key(key::kLeft, true);
    // Of two against each other, left and down count.
    CHECK(console.controls().direction == 6);
    system.key(key::kLeft, false);
    system.key('z', true);
    controls = console.controls();
    CHECK(controls.jump && !controls.pogo && controls.direction == 2);
    CHECK(!console.held(0x2c));
    system.key('z', false);
    system.key('x', true);
    controls = console.controls();
    CHECK(controls.jump && controls.pogo);
    system.key('x', false);
    system.key(key::kRight, false);
    CHECK(!console.controls().button());

    console.setTyping(true);
    system.tap('z');
    CHECK(!console.controls().button());
    CHECK(console.keyWaiting() == 'z');
    console.takeKey();
    CHECK(!console.keyWaiting());
    // An action's key is typed as itself, not as what it does.
    system.tap('k');
    CHECK(!console.controls().button() && console.keyWaiting() == 'k');
    console.setTyping(false);
    console.clearKeys();
    system.tap('k');
    CHECK(!console.controls().button() && console.lastKey() == scan::kSpace);
    CHECK(!console.held(scan::kSpace));

    // A key chosen in the game's own window.
    KeyChoice keys = Console::kDefaultKeys;
    keys[9] = scanCode('p');
    console.setKeyChoice(keys);
    system.key('p', true);
    CHECK(console.controls().pogo);
    system.key('p', false);
}

void testDrawing(const std::filesystem::path &tmp) {
    Played played(tmp / "game");
    Game &game = *played.game;
    const Graphics &graphics = game.data.graphics;
    // A tile partly out at the top left, by a view 3 pixels right and 5 down.
    std::vector<std::string> rows(20, std::string(40, ' '));
    rows[2][2] = 'A';
    rows[4][4] = '~';
    Level level;
    level.width = 40;
    level.height = 20;
    for (const std::string &row : rows)
        level.tiles.insert(level.tiles.end(), row.begin(), row.end());
    level.objects.resize(level.tiles.size());
    game.scene.setLevel(level);
    game.scene.setView(2 * kTile + 3 * kPixel, 2 * kTile + 5 * kPixel);
    // Over the tile at (4, 4), which is in front of sprites.
    game.scene.addSprite(4 * kTile, 3 * kTile, 7);
    game.scene.draw(game.page, 0, 3);
    CHECK(game.page.shownRow(0)[0] == graphics.tiles['A'].pixels[5 * 16 + 3]);
    CHECK(game.page.shownRow(16 - 5)[32 - 3 + 4] == graphics.sprites[7].picture.pixels[4]);
    CHECK(game.page.shownRow(32 - 5)[32 - 3 + 4] == graphics.tiles['~'].pixels[4]);

    game.page.setPan(0, 0);
    Windows &windows = game.windows;
    windows.draw(10, 4);
    CHECK(windows.column() == 19 && windows.row() == 10);
    windows.print("AB\nC");
    CHECK(windows.column() == 20 && windows.row() == 11);
    CHECK(game.page.shownRow(11 * 8)[(19 - Page::kFirstColumn) * 8] == graphics.glyphs['C'].pixels[0]);
    windows.setMargin(22);
    windows.print("\n");
    CHECK(windows.column() == 22 && windows.row() == 12);
    // Typed letters are capitals, and Backspace takes one back.
    for (const uint32_t code : {uint32_t('a'), uint32_t('b'), key::kBackspace, uint32_t('c'), key::kReturn})
        played.system.tap(code);
    played.system.slowly = true;
    CHECK(windows.type(5) == "AC");
}

// A game with too few pictures is refused before it's played.
void testTooLittle(const std::filesystem::path &tmp) {
    keen::test::makeVorticons(tmp, 1);
    Data data;
    CHECK(!load(tmp, 1, data));
    CHECK(check(data).message.find("EGAHEAD") != std::string::npos);
}

} // namespace

static const reluva::test::Suite
    kSuite("keen.unit.episode1", {
                                     {"random numbers", [](const std::filesystem::path &) { testRandom(); }},
                                     {"progress", [](const std::filesystem::path &) { testProgress(); }},
                                     {"scores", [](const std::filesystem::path &) { testScores(); }},
                                     {"moving to a wall", [](const std::filesystem::path &) { testMovement(); }},
                                     {"through a level", [](const std::filesystem::path &tmp) { testLevel(tmp); }},
                                     {"a death", [](const std::filesystem::path &tmp) { testDeath(tmp); }},
                                     {"a jump", [](const std::filesystem::path &tmp) { testJump(tmp); }},
                                     {"a creature shot", [](const std::filesystem::path &tmp) { testCreatures(tmp); }},
                                     {"the next level", [](const std::filesystem::path &tmp) { testNextLevel(tmp); }},
                                     {"the map", [](const std::filesystem::path &tmp) { testMap(tmp); }},
                                     {"saves", [](const std::filesystem::path &tmp) { testSaves(tmp); }},
                                     {"keys", [](const std::filesystem::path &tmp) { testKeys(tmp); }},
                                     {"drawing", [](const std::filesystem::path &tmp) { testDrawing(tmp); }},
                                     {"too few pictures", [](const std::filesystem::path &tmp) { testTooLittle(tmp); }},
                                 });
