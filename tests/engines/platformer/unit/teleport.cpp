// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: teleporters in a level, worked by Up or by
// touch, the view fading and following, two players together, and what
// Check says of them (docs/engines/platformer/systems/objects.md#teleporters-in-a-level).

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;

namespace {

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}, int w = 1,
                   int h = 1) {
    return {type, x, y, w, h, std::move(props)};
}

// A level 80 x 16 with a grass floor whose top is row 12, the player's start at column 3, a teleporter there to
// one at column 60, and an exit.
Level padLevel(const std::string &by = "up") {
    Level level;
    level.create(80, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back(object("start", 3, 11));
    level.objects.push_back(object("exit", 75, 10, {}, 1, 2));
    level.objects.push_back(object("teleport", 3, 11, {{"id", "a"}, {"target", "b"}, {"by", by}}));
    level.objects.push_back(object("teleport", 60, 11, {{"id", "b"}, {"target", "a"}, {"by", by}}));
    return level;
}

struct Play {
    Project project;
    World world;

    explicit Play(const Level &level, int players = 1)
        : world(level, "test.lvl", builtinTiles(), project, kNormal, Carried{}, {}, {}, players) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
    const Player &p(int which = 0) const { return world.player(which); }
};

Controls press(bool Controls::*key) {
    Controls in;
    in.*key = true;
    return in;
}

constexpr int kPadA = 3 * kTileUnits + kTileUnits / 2;
constexpr int kPadB = 60 * kTileUnits + kTileUnits / 2;
constexpr int kFloor = 12 * kTileUnits;

std::vector<std::string> lines(const std::vector<Problem> &problems) {
    std::vector<std::string> out;
    for (const Problem &p : problems)
        out.push_back(p.line());
    return out;
}

bool has(const std::vector<std::string> &lines, const std::string &line) {
    return std::find(lines.begin(), lines.end(), line) != lines.end();
}

bool all(const std::string &) {
    return true;
}

// Up at one: the player goes still, is moved half way through, while the view is dark, and stands there at the end.
void testUp() {
    Play play(padLevel());
    play.world.takeSounds();
    play.world.tick(press(&Controls::up));
    CHECK(play.p().state == PlayerState::kWarp && play.p().x == kPadA);
    const std::vector<Sfx> sounds = play.world.takeSounds();
    CHECK(std::find(sounds.begin(), sounds.end(), Sfx::kTeleport) != sounds.end());
    for (int t = 1; t < kWarpTicks / 2; ++t) {
        play.world.tick(press(&Controls::right));
        CHECK(play.p().x == kPadA && !play.world.warpedNow());
    }
    play.world.tick({});
    CHECK(play.p().x == kPadB && play.p().y == kFloor && play.world.warpedNow());
    play.world.tick({});
    CHECK(!play.world.warpedNow() && play.p().state == PlayerState::kWarp);
    play.run(kWarpTicks / 2 - 1);
    CHECK(play.p().state == PlayerState::kGround && play.p().x == kPadB);
    // And back by the other's Up.
    play.world.tick({});
    play.world.tick(press(&Controls::up));
    play.run(kWarpTicks + 1);
    CHECK(play.p().state == PlayerState::kGround && play.p().x == kPadA);
}

// Touched: walking onto it goes; one arrived on doesn't send the player back till they've stepped off and come on.
void testTouch() {
    Level level = padLevel("touch");
    level.objects[0].x = 1;
    Play play(level);
    play.run(20, press(&Controls::right));
    CHECK(play.p().state == PlayerState::kWarp);
    play.run(kWarpTicks + 30);
    CHECK(play.p().state == PlayerState::kGround && play.p().x == kPadB);
    // Off it, and back on.
    play.run(20, press(&Controls::right));
    CHECK(play.p().state != PlayerState::kWarp && play.p().x > kPadB + kTileUnits);
    play.run(60, press(&Controls::left));
    CHECK(play.p().state == PlayerState::kWarp || play.p().x < kPadB);
    play.run(kWarpTicks + 2);
    CHECK(std::abs(play.p().x - kPadA) < kTileUnits);
    // Put on one, as at the start or back at a checkpoint, the player stays till they step off and on; Up there
    // does nothing.
    Play on(padLevel("touch"));
    on.run(10);
    on.world.tick(press(&Controls::up));
    CHECK(on.p().state == PlayerState::kGround && on.p().x == kPadA);
    on.world.startAt(kPadB, kFloor);
    on.run(10);
    CHECK(on.p().state == PlayerState::kGround && on.p().x == kPadB);
}

// One with no target, or itself, goes nowhere; the target has to be a teleporter.
void testNowhere() {
    for (const auto &props : std::vector<std::map<std::string, std::string>>{
             {{"id", "a"}}, {{"id", "a"}, {"target", "a"}}, {{"id", "a"}, {"target", "exit1"}}}) {
        Level level = padLevel();
        level.objects[1].props = {{"id", "exit1"}};
        level.objects[2].props = props;
        Play play(level);
        play.world.tick(press(&Controls::up));
        CHECK(play.p().state != PlayerState::kWarp);
    }
}

// Nothing kills the player on the way: a zapper that lights over the teleporter meanwhile, the level's fall.
void testSafe() {
    Level level = padLevel();
    level.objects.push_back(object("zapper", 3, 8, {{"on_ticks", "60"}, {"off_ticks", "120"}, {"delay", "5"}}, 1, 4));
    Play stays(level);
    stays.run(10);
    CHECK(stays.p().state == PlayerState::kDead);
    Play play(level);
    play.world.tick(press(&Controls::up));
    play.run(kWarpTicks / 2 - 2);
    CHECK(play.p().state == PlayerState::kWarp);
    play.run(kWarpTicks);
    CHECK(play.p().state == PlayerState::kGround && play.p().x == kPadB);
}

// With two, either takes both, in step, to the target; one who's out stays out.
void testTwo() {
    // The second, at one the first isn't at.
    Level level = padLevel();
    level.objects[2].x = 6;
    Play play(level, 2);
    Controls walk;
    walk.right = true;
    for (int i = 0; i < 35; ++i)
        play.world.tick({}, walk);
    CHECK(play.p(0).x == kPadA && play.p(1).x > 6 * kTileUnits && play.p(1).x < 7 * kTileUnits);
    play.world.tick({}, press(&Controls::up));
    CHECK(play.p(0).state == PlayerState::kWarp && play.p(1).state == PlayerState::kWarp);
    CHECK(play.p(0).stateTicks == play.p(1).stateTicks);
    play.run(kWarpTicks / 2);
    CHECK(play.p(0).x == kPadB && play.p(1).x == kPadB && play.p(0).y == kFloor);
    play.run(kWarpTicks / 2);
    CHECK(play.p(0).state == PlayerState::kGround && play.p(1).state == PlayerState::kGround);
    // The first, moved before the second in a tick: still in step.
    play.world.tick(press(&Controls::up), {});
    CHECK(play.p(0).state == PlayerState::kWarp && play.p(1).state == PlayerState::kWarp);
    CHECK(play.p(0).stateTicks == play.p(1).stateTicks);
    play.run(kWarpTicks);
    CHECK(play.p(0).x == 6 * kTileUnits + kTileUnits / 2 && play.p(1).x == play.p(0).x);
    // One out stays out.
    play.world.tick({}, {});
    play.world.player(1).out = true;
    play.world.tick(press(&Controls::up), {});
    CHECK(play.p(0).state == PlayerState::kWarp && play.p(1).state != PlayerState::kWarp && play.p(1).out);
}

// Enemies walk over one worked by touch, and shots fly by, as over nothing.
void testEnemies() {
    Level level = padLevel("touch");
    level.objects[0].x = 20;
    level.objects.push_back(object("walker", 6, 11, {{"dir", "left"}}));
    Play play(level);
    play.run(120);
    const auto walker = std::find_if(play.world.actors().begin(), play.world.actors().end(),
                                     [](const Actor &a) { return a.type == ActorType::kWalker; });
    CHECK(walker != play.world.actors().end() && walker->x < 3 * kTileUnits && walker->x > kTileUnits);
}

// A level saved on the way plays on the same, and a map's own stay as they were, jumped on.
void testState() {
    Play play(padLevel());
    play.world.tick(press(&Controls::up));
    play.run(10);
    const std::vector<std::string> state = play.world.saveState();
    Play again(padLevel());
    CHECK(again.world.loadState(state) && again.p().state == PlayerState::kWarp);
    play.run(kWarpTicks);
    again.run(kWarpTicks);
    CHECK(again.world.saveState() == play.world.saveState() && again.p().x == kPadB);

    Level map;
    map.kind = LevelKind::kMap;
    map.create(30, 20);
    map.objects.push_back(object("start", 3, 3));
    map.objects.push_back(object("teleport", 3, 3, {{"id", "a"}, {"target", "b"}, {"by", "touch"}}));
    map.objects.push_back(object("teleport", 20, 15, {{"id", "b"}}));
    Play walk(map);
    walk.run(5);
    CHECK(walk.p().x == kPadA);
    walk.world.tick(press(&Controls::jump));
    CHECK(walk.p().state == PlayerState::kMap && walk.p().x == 20 * kTileUnits + kTileUnits / 2);
}

// The view: dark at the half, as it was at either end, and the camera there at once when they're moved.
void testView() {
    Play play(padLevel());
    Camera camera;
    camera.follow(play.world, 320, 200, true);
    Surface before;
    before.create(320, 200, PixelFormat::kRGBA32);
    drawWorld(before, play.world, Art(), camera);
    play.world.tick(press(&Controls::up));
    camera.follow(play.world, 320, 200, false);
    for (int t = 1; t < kWarpTicks / 2; ++t) {
        play.world.tick({});
        camera.follow(play.world, 320, 200, false);
    }
    const int was = camera.x;
    play.world.tick({});
    camera.follow(play.world, 320, 200, false);
    Camera fresh;
    fresh.follow(play.world, 320, 200, true);
    CHECK(camera.x == fresh.x && camera.y == fresh.y && camera.x != was);
    Surface dark = before;
    drawWorld(dark, play.world, Art(), camera);
    CHECK(std::all_of(dark.pixels.begin(), dark.pixels.end(),
                      [i = 0](uint8_t v) mutable { return (i++ % 4 == 3) || v == 0; }));
    play.run(kWarpTicks / 2);
    Surface after = before;
    drawWorld(after, play.world, Art(), camera);
    CHECK(std::any_of(after.pixels.begin(), after.pixels.end(), [](uint8_t v) { return v != 0; }));
    CHECK(playerFrame(play.p()) == "player.stand");
}

// Check: a teleporter in a level is no problem; one whose target is itself, or isn't a teleporter, or isn't there is.
void testCheck() {
    Level level = padLevel();
    CHECK(lines(checkLevel(level, all)).empty());
    level.objects[1].props = {{"id", "out"}};
    level.objects[2].props = {{"id", "a"}, {"target", "a"}};
    level.objects[3].props = {{"id", "b"}, {"target", "out"}};
    level.objects.push_back(object("teleport", 10, 11, {{"target", "gone"}}));
    const std::vector<std::string> said = lines(checkLevel(level, all));
    CHECK(has(said, "The Teleporter at 3,11's target is itself, so it takes the player nowhere"));
    CHECK(has(said, "The Teleporter at 60,11's target out isn't a Teleporter, so it takes the player nowhere"));
    CHECK(has(said, "The Teleporter at 10,11's target gone isn't there"));
    CHECK(said.size() == 3);

    // On a map a teleporter is taken by a jump, so a Worked By there does nothing, and the editor doesn't offer it.
    Level map;
    map.kind = LevelKind::kMap;
    map.create(20, 10);
    map.objects.push_back(object("start", 3, 3));
    map.objects.push_back(object("teleport", 3, 3, {{"id", "a"}, {"target", "b"}, {"by", "touch"}}));
    map.objects.push_back(object("teleport", 9, 3, {{"id", "b"}}));
    CHECK((lines(checkLevel(map, all)) ==
           std::vector<std::string>{"The Teleporter at 3,3 sets Worked By, which does nothing in a map"}));
    const PropSpec *by = findPropSpec(*findObjectSpec("teleport"), "by");
    CHECK(by && propHere(*by, LevelKind::kLevel) && !propHere(*by, LevelKind::kMap));
}

// Check, by the tiles' settings: a start, a checkpoint or a teleporter arrived at with a ceiling or a wall where the
// player's body would be; a ledge there is no problem, nor a ceiling just above their head, nor a teleporter nothing
// takes the player to. On a map, the walker's smaller body, and any solid tile.
void testRoom() {
    Level level = padLevel();
    CHECK(roomProblems(level, builtinTiles()).empty());
    level.objects.push_back(object("checkpoint", 20, 10, {}, 1, 2));
    level.objects.push_back(object("checkpoint", 30, 10, {}, 1, 2));
    level.objects.push_back(object("start", 40, 11));
    level.objects.push_back(object("teleport", 50, 11, {{"id", "c"}}));
    level.setTile(kFrontPlane, 60, 10, tile::kDirt);  // over the teleporter a takes the player to
    level.setTile(kFrontPlane, 20, 10, tile::kBrick); // in the checkpoint's top
    level.setTile(kFrontPlane, 30, 9, tile::kBrick);  // above the checkpoint's head: fine
    level.setTile(kFrontPlane, 3, 10, tile::kPlank);  // a ledge over the start: fine
    level.setTile(kFrontPlane, 50, 10, tile::kDirt);  // over a teleporter nothing goes to: fine
    level.setTile(kFrontPlane, 40, 10, tile::kStone);
    CHECK((lines(roomProblems(level, builtinTiles())) ==
           std::vector<std::string>{
               "The Teleporter at 60,11 has solid tiles where the player stands, so they arrive in a wall",
               "The Checkpoint at 20,10 has solid tiles where the player stands, so they come back in a wall",
               "The Player Start at 40,11 has solid tiles where the player stands, so they start in a wall"}));

    // The player's real box: 22 pixels high, so a ceiling two tiles up is in the way, three isn't; 10 wide, inside
    // its tile, so walls either side aren't.
    Level low = padLevel();
    low.setTile(kFrontPlane, 2, 11, tile::kBrick);
    low.setTile(kFrontPlane, 4, 11, tile::kBrick);
    low.setTile(kFrontPlane, 3, 9, tile::kBrick);
    CHECK(roomProblems(low, builtinTiles()).empty());
    low.setTile(kFrontPlane, 3, 10, tile::kBrick);
    CHECK(roomProblems(low, builtinTiles()).size() == 2);

    Level map;
    map.kind = LevelKind::kMap;
    map.create(20, 10);
    map.objects.push_back(object("start", 3, 3));
    map.objects.push_back(object("teleport", 3, 3, {{"id", "a"}, {"target", "b"}}));
    map.objects.push_back(object("teleport", 9, 3, {{"id", "b"}}));
    map.setTile(kFrontPlane, 9, 2, tile::kMapTree); // above the walker's 8 pixels: fine
    CHECK(roomProblems(map, builtinTiles()).empty());
    map.setTile(kFrontPlane, 9, 3, tile::kMapTree);
    CHECK((lines(roomProblems(map, builtinTiles())) ==
           std::vector<std::string>{
               "The Teleporter at 9,3 has solid tiles where the player stands, so they arrive in a wall"}));
}

} // namespace

static const reluva::test::Suite kSuite("platformer.unit.teleport",
                                        {
                                            {"up", [](const std::filesystem::path &) { testUp(); }},
                                            {"touch", [](const std::filesystem::path &) { testTouch(); }},
                                            {"nowhere", [](const std::filesystem::path &) { testNowhere(); }},
                                            {"safe", [](const std::filesystem::path &) { testSafe(); }},
                                            {"two players", [](const std::filesystem::path &) { testTwo(); }},
                                            {"enemies", [](const std::filesystem::path &) { testEnemies(); }},
                                            {"level state", [](const std::filesystem::path &) { testState(); }},
                                            {"view", [](const std::filesystem::path &) { testView(); }},
                                            {"check", [](const std::filesystem::path &) { testCheck(); }},
                                            {"room", [](const std::filesystem::path &) { testRoom(); }},
                                        });
