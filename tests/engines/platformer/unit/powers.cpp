// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the debug keys' powers over the players in the
// world, God Mode and No-Clip, the keys they give and the collision boxes
// drawn (docs/engines/platformer/systems/front-end.md#debug-keys). None of
// it is there until set, nor in a level's saved state.

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#include <map>
#include <string>
#include <utility>

using namespace reluva;
using namespace reluva::platformer;

namespace {

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}, int w = 1,
                   int h = 1) {
    return {type, x, y, w, h, std::move(props)};
}

// A level 40 x 16 with a grass floor whose top is row 12, the player's start at column 3, spikes at columns 8 and 9,
// a wall of stone at column 20 and a pit at columns 30 to 32.
Level testLevel() {
    Level level;
    level.create(40, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            if (x < 30 || x > 32)
                level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.setTile(kFrontPlane, 8, 11, tile::kSpikes);
    level.setTile(kFrontPlane, 9, 11, tile::kSpikes);
    for (int y = 0; y < 12; ++y)
        level.setTile(kFrontPlane, 20, y, tile::kStone);
    level.objects.push_back(object("start", 3, 11));
    return level;
}

struct Play {
    Project project;
    World world;

    explicit Play(const Level &level) : world(level, "powers.lvl", builtinTiles(), project, kNormal, Carried{}) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks && world.outcome() == Outcome::kPlaying; ++i)
            world.tick(in);
    }
};

Controls holding(bool Controls::*field) {
    Controls in;
    in.*field = true;
    return in;
}

// Without powers, the spikes kill; with God Mode, the player walks over them and on to the wall, and is still
// standing.
void testGodMode() {
    Play plain(testLevel());
    CHECK(plain.world.powers() == Powers{});
    plain.run(200, holding(&Controls::right));
    CHECK(plain.world.player().state == PlayerState::kDead || plain.world.outcome() == Outcome::kDied);

    Play god(testLevel());
    god.world.setPowers({true, false});
    god.run(200, holding(&Controls::right));
    CHECK(god.world.outcome() == Outcome::kPlaying);
    CHECK(god.world.player().state == PlayerState::kGround);
    // Stopped by the wall, past the spikes: God Mode isn't No-Clip.
    CHECK(god.world.player().x > 10 * kTileUnits && god.world.player().x < 20 * kTileUnits);
}

// A fall out of the level with God Mode puts the player back at the start, with no life lost; water drowns nobody.
void testGodFall() {
    Level level = testLevel();
    level.setTile(kFrontPlane, 8, 11, tile::kEmpty);
    level.setTile(kFrontPlane, 9, 11, tile::kEmpty);
    for (int y = 0; y < 12; ++y)
        level.setTile(kFrontPlane, 20, y, tile::kEmpty);
    Play play(level);
    play.world.setPowers({true, false});
    int startX = 0;
    int startY = 0;
    play.world.startPosition(startX, startY);
    const int lives = play.world.carried().lives;
    bool backAtStart = false;
    for (int i = 0; i < 600 && !backAtStart; ++i) {
        const int before = play.world.player().x;
        play.run(1, holding(&Controls::right));
        backAtStart = play.world.player().x < before && play.world.player().x == startX;
    }
    CHECK(backAtStart);
    CHECK(play.world.outcome() == Outcome::kPlaying && play.world.carried().lives == lives);
}

// No-Clip flies: up and down move the player with nothing pulling, through the wall and the floor, and the level's
// edges keep them in; turned off, they fall again.
void testNoClip() {
    Play play(testLevel());
    play.world.setPowers({false, true});
    const int floorY = play.world.player().y;
    play.run(30, holding(&Controls::up));
    CHECK(play.world.player().y == floorY - 30 * 2 * kUnit);
    play.run(20); // nothing pulls
    CHECK(play.world.player().y == floorY - 30 * 2 * kUnit);
    play.run(400, holding(&Controls::right)); // through the wall at column 20
    CHECK(play.world.player().x == 40 * kTileUnits - kPlayerHalfWidth);
    play.run(1000, holding(&Controls::down));
    CHECK(play.world.player().y == 16 * kTileUnits);
    CHECK(play.world.outcome() == Outcome::kPlaying);

    // Back on the ground in the middle of the level, turned off: it stands, then walks as ever.
    Play landing(testLevel());
    landing.world.setPowers({false, true});
    landing.run(40, holding(&Controls::up));
    landing.world.setPowers({});
    landing.run(120);
    CHECK(landing.world.player().state == PlayerState::kGround);
    CHECK(landing.world.player().y == 12 * kTileUnits);
}

// Through spikes with No-Clip, the player dies as ever; with God Mode too, not.
void testNoClipHurts() {
    Play play(testLevel());
    play.world.setPowers({false, true});
    play.run(200, holding(&Controls::right));
    CHECK(play.world.player().state == PlayerState::kDead || play.world.outcome() == Outcome::kDied);
    Play both(testLevel());
    both.world.setPowers({true, true});
    both.run(200, holding(&Controls::right));
    CHECK(both.world.outcome() == Outcome::kPlaying && both.world.player().state != PlayerState::kDead);
}

// The powers are the front end's to give each tick: a level's saved state doesn't have them, and the same ticks
// without them play the same as before there were powers.
void testState() {
    Play play(testLevel());
    play.world.setPowers({true, true});
    play.run(10, holding(&Controls::up));
    Play back(testLevel());
    CHECK(back.world.loadState(play.world.saveState()));
    CHECK(back.world.powers() == Powers{});
    CHECK(back.world.player().y == play.world.player().y);
    World copy = play.world;
    CHECK(copy.powers() == (Powers{true, true}));
}

// inWall: in the stone wall, a player is; standing on the floor, on a slope or on a ledge's top, not.
void testInWall() {
    Level level = testLevel();
    level.setTile(kFrontPlane, 5, 11, tile::kSlopeUp);
    level.setTile(kFrontPlane, 12, 11, tile::kPlank);
    Play play(level);
    CHECK(!play.world.inWall(0));
    Player &p = play.world.player();
    p.x = 20 * kTileUnits + kTileUnits / 2;
    p.y = 8 * kTileUnits;
    CHECK(play.world.inWall(0));
    p.x = 5 * kTileUnits + kTileUnits / 2;
    p.y = 12 * kTileUnits - kTileUnits / 2;
    CHECK(!play.world.inWall(0));
    p.x = 12 * kTileUnits + kTileUnits / 2;
    p.y = 12 * kTileUnits;
    CHECK(!play.world.inWall(0));
}

// giveKeys gives a key of each colour, keeping those held.
void testGiveKeys() {
    Play play(testLevel());
    for (const int held : play.world.keys())
        CHECK(held == 0);
    play.world.giveKeys();
    for (const int held : play.world.keys())
        CHECK(held == 1);
    play.world.giveKeys();
    for (const int held : play.world.keys())
        CHECK(held == 1);
}

// The collision boxes: the player's body in white, where it is in the view.
void testBoxes() {
    Level level = testLevel();
    level.objects.push_back(object("walker", 14, 11));
    Play play(level);
    Surface s;
    s.create(320, 200, PixelFormat::kRGBA32);
    Camera camera;
    drawCollisionBoxes(s, play.world, camera);
    const Box body = play.world.player().box();
    const uint8_t *at = s.row(body.top / kUnit) + size_t(body.left / kUnit) * 4;
    CHECK(at[0] == 255 && at[1] == 255 && at[2] == 255);
    const Actor *walker = nullptr;
    for (const Actor &a : play.world.actors())
        if (a.type == ActorType::kWalker)
            walker = &a;
    if (!walker)
        return test::fail("the walker isn't in the level");
    const Box box = walker->box();
    const uint8_t *red = s.row(box.top / kUnit) + size_t(box.left / kUnit) * 4;
    CHECK(red[0] == 255 && red[1] == 85 && red[2] == 85);
}

} // namespace

static const reluva::test::Suite kSuite("platformer.unit.powers",
                                        {
                                            {"god mode", [](const std::filesystem::path &) { testGodMode(); }},
                                            {"god fall", [](const std::filesystem::path &) { testGodFall(); }},
                                            {"no clip", [](const std::filesystem::path &) { testNoClip(); }},
                                            {"no clip hurts", [](const std::filesystem::path &) { testNoClipHurts(); }},
                                            {"state", [](const std::filesystem::path &) { testState(); }},
                                            {"in wall", [](const std::filesystem::path &) { testInWall(); }},
                                            {"give keys", [](const std::filesystem::path &) { testGiveKeys(); }},
                                            {"boxes", [](const std::filesystem::path &) { testBoxes(); }},
                                        });
