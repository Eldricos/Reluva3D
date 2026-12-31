// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata with several players in one world: their starts, each one's own
// input, monsters choosing between them, co-op's and deathmatch's rules,
// coming back after dying, frags and the limits, saving every player, and
// how the others are drawn and read from their pads.

#include "common/serializer.h"
#include "common/stream.h"
#include "engines/strata/app/pads.h"
#include "engines/strata/app/view.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/sprites.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/game/world_rules.h"

#include "tests/support/test.h"

#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

// Rooms side by side from x 0, each 128 deep, `gap` apart, played by several.
struct Play {
    Palette palette;
    TextureSet textures{palette};
    ThingCatalog things;
    Level level;
    GameRules rules;
    std::unique_ptr<World> world;

    Play(std::initializer_list<float> widths, float gap, std::initializer_list<Thing> placed, GameRules r) : rules(r) {
        std::string error;
        edit::SectorStyle s;
        s.sector.ceilZ = 128;
        s.sector.floorTex = textures.find("FLOOR_TILE");
        s.sector.ceilTex = textures.find("CEIL_TILE");
        s.wall = textures.find("TECH");
        float x = 0;
        for (float w : widths) {
            CHECK(edit::drawRectangle(level, {x, 0}, {x + w, 128}, s, error) != kNone);
            x += w + gap;
        }
        level.things = placed;
        level.rebuild();
        start();
    }

    void start(uint32_t seed = 1234) {
        world = std::make_unique<World>(level, things, textures, kStandard, rules, std::vector<Inventory>{}, seed);
        world->deafMonsters = true;
    }

    // Every player's input `in` for `player`, the others' none.
    void run(int ticks, int player = 0, TickInput in = {}) const {
        std::vector<TickInput> inputs(size_t(world->players()));
        inputs[size_t(player)] = in;
        for (int i = 0; i < ticks; ++i)
            world->tick(inputs);
    }

    const Actor &player(int i) const { return world->player(i); }
};

Thing thing(const char *type, float x, float y, float angle, int tag = 0) {
    Thing t;
    t.type = type;
    t.pos = {x, y};
    t.angle = angle;
    t.tag = tag;
    return t;
}

GameRules coop(int players) {
    return {PlayMode::kCoop, players};
}

GameRules deathmatch(int players) {
    return {PlayMode::kDeathmatch, players};
}

// Player 0 firing the autorifle at `target`, turning to face them, until they die, or ten seconds.
bool shootDead(Play &p, int target) {
    p.world->giveAll();
    TickInput pick;
    pick.weapon = kRifle;
    p.run(kTicRate, 0, pick);
    for (int i = 0; i < 10 * kTicRate && p.player(target).health > 0; ++i) {
        TickInput fire;
        fire.fire = true;
        fire.turn = wrapAngle(angleOf(p.player(target).pos - p.player(0).pos) - p.player(0).angle);
        p.run(1, 0, fire);
    }
    return p.player(target).health <= 0;
}

// Each player at their own start; one without, beside the first player's, never on top of anyone.
void testStarts(const std::filesystem::path &) {
    Play p({512}, 0, {thing("player1", 64, 64, 0), thing("player2", 400, 64, 180)}, coop(3));
    CHECK(p.world->players() == 3);
    CHECK(length(p.player(0).pos - Vec2{64, 64}) < 0.01f);
    CHECK(length(p.player(1).pos - Vec2{400, 64}) < 0.01f);
    CHECK(p.player(1).angle > 3.0f);
    const float apart = length(p.player(2).pos - p.player(0).pos);
    CHECK(apart >= rules::kPlayerRadius * 2 && apart < 100);
    CHECK(p.player(2).sector != kNone);
    // The starts are places: no actor stands where player2's is but player 2.
    int at = 0;
    for (const Actor &a : p.world->actors())
        if (!(a.flags & actorflag::kRemoved) && length(a.pos - Vec2{400, 64}) < 1)
            ++at;
    CHECK(at == 1);
}

// Each input moves its own player and no one else.
void testOwnInput(const std::filesystem::path &) {
    Play p({512}, 0, {thing("player1", 64, 32, 0), thing("player2", 64, 96, 0)}, coop(2));
    TickInput walk;
    walk.forward = 1;
    walk.run = true;
    p.run(40, 1, walk);
    CHECK(p.player(1).pos.x > 150);
    CHECK(p.player(0).pos.x < 65);
    CHECK(p.world->inventory(1).weapons[kPistol]);
}

// A monster seeing two players goes after the nearer.
void testNearestPlayer(const std::filesystem::path &) {
    Play p({768}, 0, {thing("player1", 64, 64, 0), thing("player2", 500, 64, 180), thing("grunt", 700, 64, 180)},
           coop(2));
    p.world->deafMonsters = false;
    for (int i = 0; i < 2 * kTicRate; ++i)
        p.run(1);
    const Actor *grunt = nullptr;
    for (const Actor &a : p.world->actors())
        if (!(a.flags & actorflag::kRemoved) && p.things[a.def].name == "grunt")
            grunt = &a;
    CHECK(grunt && grunt->target == 1);
}

// A deathmatch: a kill is a frag, a death no player caused takes one off, and the frag limit ends the map. Players
// with names, as in a network game, are called by them.
void testFrags(const std::filesystem::path &) {
    GameRules r = deathmatch(2);
    r.fragLimit = 2;
    Play p({512}, 0, {thing("player1", 64, 64, 0), thing("player2", 300, 64, 180)}, r);
    CHECK(shootDead(p, 1));
    CHECK(p.world->frags(0) == 1 && p.world->frags(1) == 0);
    CHECK(p.world->playerState(0).message == "You fragged Player 2.");
    CHECK(p.world->playerState(1).message == "Player 1 fragged you.");
    CHECK(p.world->exit() == Exit::kNone);

    // Coming back: Use, once it's been a second.
    TickInput use;
    use.use = true;
    p.run(kTicRate + 2);
    p.run(1, 1, use);
    CHECK(p.player(1).health == 100);
    // The body stays, in its player's colour.
    int bodies = 0;
    for (const Actor &a : p.world->actors())
        if (!(a.flags & actorflag::kRemoved) && (a.flags & actorflag::kCorpse) && p.things[a.def].name == "player1" &&
            a.tag == 1)
            ++bodies;
    CHECK(bodies == 1);

    Play floor({256}, 0, {thing("player1", 64, 64, 0), thing("player2", 200, 64, 180)}, deathmatch(2));
    floor.level.sectors[0].damage = 50;
    floor.start();
    floor.run(10 * kTicRate);
    CHECK(floor.player(0).health <= 0);
    CHECK(floor.world->frags(0) == -1);

    // Two frags: the limit.
    p.world->setNames({"Ann", "Bo"});
    CHECK(p.world->nameOf(2) == "Player 3");
    p.run(kTicRate);
    CHECK(shootDead(p, 1));
    CHECK(p.world->frags(0) == 2);
    CHECK(p.world->playerState(0).message == "You fragged Bo.");
    CHECK(p.world->playerState(1).message == "Ann fragged you.");
    CHECK(p.world->exit() == Exit::kNormal);
}

// Co-op comes back at the player's own start; deathmatch at a deathmatch start.
void testRespawnPlaces(const std::filesystem::path &) {
    for (const PlayMode mode : {PlayMode::kCoop, PlayMode::kDeathmatch}) {
        Play p({768}, 0,
               {thing("player1", 64, 64, 0), thing("player2", 300, 64, 180), thing("dm_start", 600, 64, 90),
                thing("dm_start", 700, 64, 90)},
               {mode, 2});
        // A deathmatch starts at its own starts too, one a player.
        const auto placed = [&] {
            const Vec2 at = p.player(1).pos;
            if (mode == PlayMode::kCoop)
                return length(at - Vec2{300, 64}) < 0.01f;
            return length(at - Vec2{600, 64}) < 0.01f || length(at - Vec2{700, 64}) < 0.01f;
        };
        CHECK(placed());
        CHECK(length(p.player(0).pos - p.player(1).pos) > 50);
        CHECK(shootDead(p, 1));
        p.run(kTicRate + 2);
        TickInput use;
        use.use = true;
        p.run(1, 1, use);
        CHECK(p.player(1).health == 100);
        CHECK(placed());
    }
}

// Several players: a weapon and a key stay for the others; a deathmatch's items come back after 30 seconds.
void testPickupsStay(const std::filesystem::path &) {
    Play p({512}, 0,
           {thing("player1", 64, 64, 0), thing("player2", 64, 110, 0), thing("autorifle", 120, 64, 0),
            thing("key_red", 160, 64, 0), thing("autorifle", 120, 110, 0)},
           coop(2));
    TickInput walk;
    walk.forward = 1;
    walk.run = true;
    p.run(40, 0, walk);
    CHECK(p.world->inventory(0).weapons[kRifle]);
    CHECK(p.world->playerState(0).keys[0]);
    int left = 0;
    for (const Actor &a : p.world->actors())
        if (!(a.flags & actorflag::kRemoved) && p.things[a.def].name == "key_red")
            ++left;
    CHECK(left == 1);
    // Not taken twice: the ammo the weapon gives.
    const int ammo = p.world->playerState(0).ammo[kBullets];
    p.run(40, 0, walk);
    CHECK(p.world->playerState(0).ammo[kBullets] == ammo);

    Play dm({512}, 0, {thing("player1", 64, 64, 0), thing("player2", 64, 110, 0), thing("clip", 120, 64, 0)},
            deathmatch(2));
    dm.run(20, 0, walk);
    const auto clips = [&] {
        int n = 0;
        for (const Actor &a : dm.world->actors())
            if (!(a.flags & actorflag::kRemoved) && dm.things[a.def].name == "clip")
                ++n;
        return n;
    };
    CHECK(clips() == 0);
    dm.run(rules::kComebackTics - 30);
    CHECK(clips() == 0);
    dm.run(30);
    CHECK(clips() == 1);
}

// A deathmatch's time limit ends the map.
void testTimeLimit(const std::filesystem::path &) {
    GameRules r = deathmatch(2);
    r.timeLimit = 1;
    Play p({512}, 0, {thing("player1", 64, 64, 0), thing("player2", 300, 64, 180)}, r);
    p.run(60 * kTicRate - 2);
    CHECK(p.world->exit() == Exit::kNone);
    p.run(2);
    CHECK(p.world->exit() == Exit::kNormal);
}

// Without monsters, a deathmatch has none; co-op always has its own.
void testNoMonsters(const std::filesystem::path &) {
    GameRules r = deathmatch(2);
    r.monsters = false;
    Play p({512}, 0, {thing("player1", 64, 64, 0), thing("player2", 300, 64, 180), thing("grunt", 400, 64, 0)}, r);
    for (const Actor &a : p.world->actors())
        CHECK((a.flags & actorflag::kRemoved) || p.things[a.def].name != "grunt");
}

// Every player saved and loaded, the rules too, and the two worlds going on the same.
void testSaveSeveral(const std::filesystem::path &) {
    GameRules r = deathmatch(3);
    r.fragLimit = 9;
    Play a({768}, 0, {thing("player1", 64, 64, 0), thing("player2", 300, 64, 180), thing("grunt", 600, 64, 180)}, r);
    CHECK(shootDead(a, 1));
    TickInput walk;
    walk.forward = 1;
    walk.turn = 0.01f;
    a.run(40, 2, walk);
    MemoryWriteStream out;
    Serializer save(nullptr, &out);
    a.world->sync(save);
    CHECK(!save.err());

    // The same map, played alone until the save says otherwise.
    Play b({768}, 0, {thing("player1", 64, 64, 0), thing("player2", 300, 64, 180), thing("grunt", 600, 64, 180)},
           GameRules());
    MemoryReadStream in(out.data());
    Serializer load(&in, nullptr);
    b.world->sync(load);
    CHECK(!load.err());
    CHECK(b.world->players() == 3 && b.world->rules() == r);
    for (int i = 0; i < 3; ++i)
        CHECK(b.world->frags(i) == a.world->frags(i) && b.world->player(i).health == a.world->player(i).health);
    a.run(200, 2, walk);
    b.run(200, 2, walk);
    CHECK(a.world->actors().size() == b.world->actors().size());
    for (size_t i = 0; i < a.world->actors().size() && i < b.world->actors().size(); ++i)
        // A free slot's leftovers aren't saved.
        if (!(a.world->actors()[i].flags & actorflag::kRemoved))
            CHECK(length(a.world->actors()[i].pos - b.world->actors()[i].pos) < 0.001f &&
                  a.world->actors()[i].state == b.world->actors()[i].state);
}

// Each player carries their own onto the next map; one dead starts it afresh.
void testOwnInventory(const std::filesystem::path &) {
    Play p({512}, 0, {thing("player1", 64, 64, 0), thing("player2", 300, 64, 180)}, deathmatch(2));
    CHECK(shootDead(p, 1));
    CHECK(p.world->inventory(0).weapons[kRifle]);
    CHECK(!p.world->inventory(1).weapons[kRifle] && p.world->inventory(1).health == 100);
    Play next({512}, 0, {thing("player1", 64, 64, 0)}, coop(2));
    next.world = std::make_unique<World>(next.level, next.things, next.textures, kStandard, coop(2),
                                         std::vector<Inventory>{p.world->inventory(0), p.world->inventory(1)}, 1);
    CHECK(next.world->inventory(0).weapons[kRifle] && !next.world->inventory(1).weapons[kRifle]);
}

// The others are drawn in their colours, the viewer not at all; a body in its player's.
void testPlayersDrawn(const std::filesystem::path &) {
    CHECK(playerFrame("PLAYER_WALK1", 0) == "PLAYER_WALK1");
    CHECK(playerFrame("PLAYER_WALK1", 2) == "PLAYER3_WALK1");
    CHECK(playerFrame("GRUNT_WALK1", 2) == "GRUNT_WALK1");
    Play p({512}, 0, {thing("player1", 64, 64, 0), thing("player2", 300, 64, 180)}, coop(2));
    Palette palette;
    const SpriteSet sprites(palette);
    std::vector<SpriteInstance> out;
    worldSprites(*p.world, sprites, 0, p.player(0).pos, out, 0);
    CHECK(out.size() == 1 && out[0].id == 1);
    CHECK(out.size() == 1 && out[0].frame == &sprites.view("PLAYER2_STAND", 1, out[0].flip));
    worldSprites(*p.world, sprites, 0, p.player(1).pos, out, 1);
    CHECK(out.size() == 1 && out[0].id == 0);
}

// A pad's tick: the sticks walk and turn, a press counts once.
void testPadInput(const std::filesystem::path &) {
    GamepadState pad;
    pad.axes[1] = -1;
    pad.axes[2] = 0.1f; // within the dead zone
    pad.buttons = 1u << kPadRightShoulder | 1u << kPadWest;
    uint32_t held = 0;
    TickInput in = padInput(pad, held, true);
    CHECK(in.forward > 0.99f && in.turn == 0 && in.run && in.use && in.cycle == 1);
    in = padInput(pad, held, true);
    CHECK(in.cycle == 0 && in.use);
    pad.axes[4] = 1;
    pad.axes[5] = 1;
    CHECK(!padInput(pad, held, true).run);
    CHECK(padInput(pad, held, true).fire);
    pad.buttons |= 1u << kPadStart;
    CHECK(padStart(pad, held) && !padStart(pad, pad.buttons));
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.multiplayer",
           {
               {"starts", [](const std::filesystem::path &tmp) { testStarts(tmp); }},
               {"own input", [](const std::filesystem::path &tmp) { testOwnInput(tmp); }},
               {"nearest player", [](const std::filesystem::path &tmp) { testNearestPlayer(tmp); }},
               {"frags", [](const std::filesystem::path &tmp) { testFrags(tmp); }},
               {"respawn places", [](const std::filesystem::path &tmp) { testRespawnPlaces(tmp); }},
               {"pickups stay", [](const std::filesystem::path &tmp) { testPickupsStay(tmp); }},
               {"time limit", [](const std::filesystem::path &tmp) { testTimeLimit(tmp); }},
               {"no monsters", [](const std::filesystem::path &tmp) { testNoMonsters(tmp); }},
               {"save several", [](const std::filesystem::path &tmp) { testSaveSeveral(tmp); }},
               {"own inventory", [](const std::filesystem::path &tmp) { testOwnInventory(tmp); }},
               {"players drawn", [](const std::filesystem::path &tmp) { testPlayersDrawn(tmp); }},
               {"pad input", [](const std::filesystem::path &tmp) { testPadInput(tmp); }},
           });
