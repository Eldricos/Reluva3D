// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: two players in one world (docs/engines/platformer/systems/physics.md#two-players):
// their controls, the view, whom enemies go for, lives, keys and exits shared, a saved state, the map.

#include "common/headless_system.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/frontend/controls.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>

using namespace reluva;
using namespace reluva::platformer;

namespace {

// A level 60 x 16 with a grass floor whose top is row 12, the start at column 3.
Level flatLevel() {
    Level level;
    level.create(60, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back({"start", 3, 11, 1, 1, {}});
    return level;
}

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}, int w = 1,
                   int h = 1) {
    return {type, x, y, w, h, std::move(props)};
}

Controls press(bool Controls::*key) {
    Controls in;
    in.*key = true;
    return in;
}

// A tile's middle across, and its floor's top: where a player stands on it.
int column(int tx) {
    return tx * kTileUnits + kTileUnits / 2;
}
constexpr int kFloor = 12 * kTileUnits;

struct Two {
    Project project;
    World world;

    explicit Two(const Level &level, int lives = 3)
        : world(level, "test.lvl", builtinTiles(), project, kNormal, carried(lives), {}, {}, 2) {}
    static Carried carried(int lives) {
        Carried c;
        c.lives = lives;
        return c;
    }
    void run(int ticks, const Controls &one = {}, const Controls &two = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(one, two);
    }
    // The second player put somewhere else, standing.
    void putSecond(int tx) {
        Player &p = world.player(1);
        p.x = column(tx);
        p.y = kFloor;
    }
};

// A System whose two gamepads hold the buttons given.
class Pads : public HeadlessSystem {
public:
    uint32_t held[2] = {};
    bool readGamepad(int index, GamepadState &out) override {
        out = GamepadState{};
        out.buttons = held[index & 1];
        return true;
    }
};

Event keyEvent(uint32_t key, bool down) {
    Event e;
    e.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    e.key = key;
    return e;
}

// Each player's keys and controller move them alone; player 2's controller bound to the first player's moves is
// the second's; with one playing, the second's are read as nothing.
void testInput() {
    ControlInput input;
    input.configure({{"binding.play.jump", "key:LeftCtrl;pad2:GamepadFaceUp"}});
    input.setPlayers(2);
    input.setPlaying(true);
    Pads sys;
    input.frame(sys, 0);
    input.event(keyEvent(key::kRight, true));
    input.event(keyEvent('a', true));
    sys.held[1] = 1u << kPadSouth | 1u << kPadNorth;
    input.frame(sys, 20);
    const Controls one = input.takeControls(0);
    const Controls two = input.takeControls(1);
    CHECK(one.right && !one.left && !one.jump);
    CHECK(two.left && !two.right && two.jump);
    // The first's controller drives the first alone; their key too.
    sys.held[1] = 0;
    input.frame(sys, 40);
    input.takeControls(1);
    sys.held[0] = 1u << kPadLeft;
    input.event(keyEvent(key::kLCtrl, true));
    input.frame(sys, 60);
    const Controls first = input.takeControls(0);
    const Controls second = input.takeControls(1);
    CHECK(first.left);
    CHECK(first.jump);
    CHECK(!second.jump);

    sys.held[0] = 0;
    ControlInput single;
    single.configure({});
    single.setPlaying(true);
    single.frame(sys, 0);
    single.event(keyEvent('a', true));
    single.frame(sys, 20);
    CHECK(!single.takeControls(0).left);
    const Controls none = single.takeControls(1);
    CHECK(!none.left && !none.jump);

    // The Controls page lists the second player's under a heading of their own.
    const auto controls = boundControls({});
    CHECK(std::any_of(controls.begin(), controls.end(), [](const BoundControl &c) {
        return c.context == kPlayer2Context && c.label == "Walk Left" && !c.inputs.empty() && c.inputs[0] == "A";
    }));
}

// Both start at the start; the view has both while they're near, keeps to the first when they're too far apart,
// and the second is brought back to the first after kApartTicks, once the first stands.
void testCamera() {
    Two two(flatLevel());
    CHECK(two.world.players() == 2);
    CHECK(two.world.player(1).x == two.world.player(0).x && two.world.player(1).state == PlayerState::kGround);
    Camera camera;
    camera.follow(two.world, 320, 200, true);
    two.putSecond(18);
    for (int i = 0; i < 60; ++i) {
        two.run(1);
        camera.follow(two.world, 320, 200, false);
    }
    const auto inView = [&](const Player &p) {
        return p.x / kUnit - kPlayerHalfWidth / kUnit >= camera.x &&
               p.x / kUnit + kPlayerHalfWidth / kUnit <= camera.x + 320;
    };
    CHECK(inView(two.world.player(0)) && inView(two.world.player(1)));
    CHECK(two.world.apart() == 0);

    two.putSecond(40);
    two.run(kApartTicks - 1);
    camera.follow(two.world, 320, 200, false);
    CHECK(two.world.apart() == kApartTicks - 1);
    CHECK(two.world.player(1).x == column(40));
    for (int i = 0; i < 60; ++i)
        camera.follow(two.world, 320, 200, false);
    CHECK(inView(two.world.player(0)));
    two.run(1);
    CHECK(two.world.player(1).x == two.world.player(0).x);
    CHECK(two.world.player(1).safeTicks == kRespawnSafeTicks);
    CHECK(two.world.apart() == 0);
}

// Enemies go for the nearer player, the first on a tie, and not for one who has fallen.
void testNearer() {
    Level level = flatLevel();
    level.objects.push_back(object("charger", 20, 11, {{"dir", "right"}}));
    Two two(level);
    const Actor *charger = nullptr;
    for (const Actor &a : two.world.actors())
        if (a.type == ActorType::kCharger)
            charger = &a;
    CHECK(charger != nullptr);
    if (!charger)
        return;
    two.world.player(0).x = charger->x - 5 * kTileUnits;
    two.world.player(1).x = charger->x + 5 * kTileUnits;
    CHECK(two.world.targetOf(*charger) == 0);
    two.world.player(1).x -= kUnit;
    CHECK(two.world.targetOf(*charger) == 1);
    two.world.player(1).out = true;
    CHECK(two.world.targetOf(*charger) == 0);
    two.world.player(1).out = false;

    // Ahead of it, the second is charged at; the first alone, behind it, isn't.
    two.world.player(0).x = column(4);
    two.putSecond(24);
    two.run(5);
    CHECK(charger->state == kCharging);
    Project project;
    World one(level, "test.lvl", builtinTiles(), project, kNormal, Carried{});
    for (int i = 0; i < 5; ++i)
        one.tick({});
    for (const Actor &a : one.actors())
        if (a.type == ActorType::kCharger)
            CHECK(a.state != kCharging);
}

// The second player going in at the exit finishes the level for both.
void testExitBySecond() {
    Level level = flatLevel();
    level.objects.push_back(object("exit", 12, 10, {}, 1, 2));
    Two two(level);
    two.putSecond(12);
    two.run(1, {}, press(&Controls::up));
    CHECK(two.world.player(1).state == PlayerState::kDoor && two.world.player(0).state == PlayerState::kGround);
    two.run(40);
    CHECK(two.world.outcome() == Outcome::kExited);
}

// One who falls while the other plays on costs a life and waits; a checkpoint the other reaches brings them back,
// if there's a life to come back with. With both down, the level is lost.
void testLives() {
    Level level = flatLevel();
    for (int x = 14; x < 16; ++x)
        level.setTile(kFrontPlane, x, 11, tile::kSpikes);
    level.objects.push_back(object("checkpoint", 8, 10, {}, 1, 2));
    Two two(level);
    two.putSecond(12);
    two.run(200, {}, press(&Controls::right));
    CHECK(two.world.player(1).out);
    CHECK(two.world.carried().lives == 2 && two.world.lost() == 1);
    CHECK(two.world.outcome() == Outcome::kPlaying);
    CHECK(two.world.leader() == 0);
    two.run(60, press(&Controls::right));
    CHECK(two.world.takeCheckpoint());
    CHECK(!two.world.player(1).out && two.world.player(1).x == column(8));
    CHECK(two.world.player(1).safeTicks > 0);

    // With no life left, out till there's one; then the other falling is the level lost.
    Two last(level, 1);
    last.putSecond(12);
    last.run(200, {}, press(&Controls::right));
    CHECK(last.world.player(1).out && last.world.carried().lives == 0);
    last.run(60, press(&Controls::right));
    CHECK(last.world.player(1).out);
    CHECK(last.world.leader() == 0);
    last.run(300, press(&Controls::right));
    CHECK(last.world.outcome() == Outcome::kDied);
    CHECK(last.world.lost() == 1);

    // Back at the checkpoint after the level is lost, both play again.
    last.world.respawn();
    CHECK(!last.world.player(0).out && !last.world.player(1).out);
    CHECK(last.world.player(1).x == column(8) && last.world.outcome() == Outcome::kPlaying);
}

// Keys are shared: one picked up by the first opens a door the second is at.
void testKeysShared() {
    Level level = flatLevel();
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 20, y, tile::kDoorRed);
    level.objects.push_back(object("door", 20, 9, {{"color", "red"}}, 1, 3));
    level.objects.push_back(object("key", 6, 11, {{"color", "red"}}));
    Two two(level);
    two.putSecond(19);
    two.run(10, {}, press(&Controls::right));
    CHECK(two.world.level().tile(kFrontPlane, 20, 10) == tile::kDoorRed);
    two.run(40, press(&Controls::right));
    CHECK(two.world.level().tile(kFrontPlane, 20, 10) == 0);
    CHECK(two.world.keys()[0] == 0);
}

// A two-player world saved mid-level plays on the same once loaded; a one-player world's state says nothing of a
// second, and neither loads into the other.
void testSaveLoad() {
    Level level = flatLevel();
    for (int x = 30; x < 32; ++x)
        level.setTile(kFrontPlane, x, 11, tile::kSpikes);
    level.objects.push_back(object("walker", 22, 11, {{"dir", "left"}}));
    level.objects.push_back(object("checkpoint", 40, 10, {}, 1, 2));
    Two two(level);
    two.putSecond(25);
    two.run(30, press(&Controls::right), press(&Controls::right));
    two.run(150, {}, press(&Controls::right));
    CHECK(two.world.player(1).out);
    const std::vector<std::string> state = two.world.saveState();
    CHECK(std::any_of(state.begin(), state.end(), [](const std::string &l) { return l.rfind("player2 ", 0) == 0; }));

    Two loaded(level);
    CHECK(loaded.world.loadState(state));
    CHECK(loaded.world.saveState() == state);
    CHECK(loaded.world.player(1).out && loaded.world.lost() == two.world.lost());
    for (int i = 0; i < 120; ++i) {
        const Controls in = press(i % 30 < 20 ? &Controls::right : &Controls::jump);
        two.world.tick(in, {});
        loaded.world.tick(in, {});
    }
    CHECK(loaded.world.saveState() == two.world.saveState());

    Project project;
    World one(level, "test.lvl", builtinTiles(), project, kNormal, Two::carried(3));
    CHECK(!one.loadState(state));
    const std::vector<std::string> single = one.saveState();
    for (const std::string &line : single)
        CHECK(line.find("player2") == std::string::npos && line.find("players=") == std::string::npos &&
              line.find(" out=") == std::string::npos);
    CHECK(!Two(level).world.loadState(single));

    // The saved game says it's for two, and its file has no word of it for one.
    Progress p;
    p.level = "test.lvl";
    CHECK(writeProgress(p).find("players") == std::string::npos);
    p.players = 2;
    Progress back;
    CHECK(!parseProgress(writeProgress(p), back) && back.players == 2);
    CHECK(progressSummary(back) == "test.lvl, Normal, 2 players, score 0");
}

// One player's world moves the same by either tick, and through a level with every kind of thing in it.
void testOnePlayerUnchanged() {
    Level level = flatLevel();
    level.objects.push_back(object("walker", 22, 11, {{"dir", "left"}}));
    level.objects.push_back(object("platform", 30, 9, {{"way", "right"}}, 2, 1));
    level.objects.push_back(object("checkpoint", 12, 10, {}, 1, 2));
    Project project;
    World a(level, "test.lvl", builtinTiles(), project, kNormal, Carried{});
    World b(level, "test.lvl", builtinTiles(), project, kNormal, Carried{}, {}, {}, 1);
    CHECK(a.players() == 1);
    for (int i = 0; i < 400; ++i) {
        const Controls in = press(i % 50 < 35 ? &Controls::right : &Controls::jump);
        a.tick(in);
        b.tick(in, {});
    }
    CHECK(a.saveState() == b.saveState());
}

// A map is walked by one, whom either player steers.
void testMap() {
    Level map;
    map.kind = LevelKind::kMap;
    map.create(30, 20);
    map.objects.push_back({"start", 3, 3, 1, 1, {}});
    Project project;
    World world(map, "map.lvl", builtinTiles(), project, kNormal, Carried{}, {}, {}, 2);
    CHECK(world.players() == 1);
    const int x = world.player().x;
    for (int i = 0; i < 10; ++i)
        world.tick({}, press(&Controls::right));
    CHECK(world.player().x > x);
    const int y = world.player().y;
    for (int i = 0; i < 10; ++i)
        world.tick(press(&Controls::down), {});
    CHECK(world.player().y > y);
}

// The second player is drawn in other colours, or in the game's own player2 frames.
void testColours() {
    CHECK((secondPlayerColor({0, 170, 170}) == Color{170, 0, 170}));
    CHECK((secondPlayerColor({255, 187, 136}) == Color{255, 187, 136}));
    CHECK((secondPlayerColor({0, 0, 170}) == Color{0, 0, 170}));
    CHECK(secondPlayerFrame("player.stand") == "player2.stand" && secondPlayerFrame("walker0") == "walker0");
    Art art;
    Surface first;
    first.create(32, 32, PixelFormat::kRGBA32);
    Surface second = first;
    CHECK(drawSprite(first, art, "player.stand", 16, 28));
    CHECK(drawSecondPlayer(second, art, "player.stand", 16, 28, false));
    CHECK(first.pixels != second.pixels);
    // A game's own player2 frame is known, not misspelt.
    SpriteSheet sheet;
    sheet.image.w = 16;
    sheet.image.h = 24;
    sheet.image.rgba.assign(size_t(16 * 24 * 4), 255);
    sheet.frames["player2.stand"] = {0, 0, 16, 24, 8, 24};
    sheet.frames["player3.stand"] = {0, 0, 16, 24, 8, 24};
    art.setOwnSprites(sheet);
    CHECK((art.unknownFrames() == std::vector<std::string>{"player3.stand"}));
    Surface own;
    own.create(32, 32, PixelFormat::kRGBA32);
    CHECK(drawSecondPlayer(own, art, "player.stand", 16, 28, false));
    const uint8_t *middle = own.pixels.data() + (size_t(16) * 32 + 16) * 4;
    CHECK(middle[0] == 255 && middle[1] == 255 && middle[2] == 255);
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.twoplayers",
           {
               {"input", [](const std::filesystem::path &) { testInput(); }},
               {"camera", [](const std::filesystem::path &) { testCamera(); }},
               {"nearer", [](const std::filesystem::path &) { testNearer(); }},
               {"exit by the second", [](const std::filesystem::path &) { testExitBySecond(); }},
               {"lives", [](const std::filesystem::path &) { testLives(); }},
               {"keys shared", [](const std::filesystem::path &) { testKeysShared(); }},
               {"save and load", [](const std::filesystem::path &) { testSaveLoad(); }},
               {"one player unchanged", [](const std::filesystem::path &) { testOnePlayerUnchanged(); }},
               {"map", [](const std::filesystem::path &) { testMap(); }},
               {"colours", [](const std::filesystem::path &) { testColours(); }},
           });
