// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the items a game may make for its players to carry and use, bombs, cards, health and
// boosts, as game.ini, play, saved games, Check, demos and the status bar have them; and a game without them as it
// was (docs/engines/platformer/systems/objects.md#items-to-carry).

#include "engines/platformer/formats/demo.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#if RELUVA_PLATFORMER_EDITOR
#include "engines/platformer/editor/editor.h"
#include "tests/engines/platformer/unit/editing.h"
#endif

#include <algorithm>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;
#if RELUVA_PLATFORMER_EDITOR
using reluva::platformer::editing::Editing;
#endif

namespace {

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}, int w = 1,
                   int h = 1) {
    return {type, x, y, w, h, std::move(props)};
}

// A level 60 x 16 with a grass floor whose top is row 12, the player's start at column 3, and an exit far off.
Level flatLevel() {
    Level level;
    level.create(60, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back(object("start", 3, 11));
    level.objects.push_back(object("exit", 55, 10, {}, 1, 2));
    return level;
}

// The engine's tiles, but its stone only a bomb breaks.
const TileSet &blastTiles() {
    static const TileSet kTiles = [] {
        TileSet t = builtinTiles();
        t.info[tile::kStone].solid = side::kAll;
        t.info[tile::kStone].kind = TileKind::kBlast;
        return t;
    }();
    return kTiles;
}

// A game with a bomb that reaches 3 tiles after half a second, a pass card, a kept key card, a flask and a charm of
// speed; and an enemy type that stays put, two hits to stun.
Project itemGame() {
    Project p;
    ItemType bomb;
    bomb.name = "bomb";
    bomb.fuse = 30;
    bomb.radius = 3;
    bomb.max = 3;
    bomb.amount = 2;
    ItemType pass;
    pass.name = "pass";
    pass.use = ItemUse::kCard;
    ItemType key;
    key.name = "key";
    key.use = ItemUse::kCard;
    key.kept = true;
    ItemType flask;
    flask.name = "flask";
    flask.use = ItemUse::kHeal;
    flask.heal = 2;
    ItemType charm;
    charm.name = "charm";
    charm.use = ItemUse::kBoost;
    charm.boost = kBoostSpeed;
    charm.seconds = 2;
    p.items = {bomb, pass, key, flask, charm};
    EnemyType lump = enemyDefaults(EnemyMove::kWalk, "lump");
    lump.speed = 0;
    lump.shots = 2;
    p.enemies.push_back(lump);
    return p;
}

struct Play {
    Project project;
    World world;

    Play(const Level &level, const Project &p, int players = 1, const TileSet &tiles = builtinTiles())
        : project(p), world(level, "test.lvl", tiles, project, kNormal, Carried{}, {}, {}, players) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
    // A control pressed for a tick, then let go for one.
    void tap(bool Controls::*key) {
        Controls in;
        in.*key = true;
        world.tick(in);
        world.tick({});
    }
    int count(ActorType type) const {
        return int(std::count_if(world.actors().begin(), world.actors().end(),
                                 [&](const Actor &a) { return a.alive && a.type == type; }));
    }
    const Actor *find(ActorType type) const {
        for (const Actor &a : world.actors())
            if (a.alive && a.type == type)
                return &a;
        return nullptr;
    }
    // The actor made from the level's object of that number.
    const Actor *of(int object) const {
        for (const Actor &a : world.actors())
            if (a.object == object)
                return &a;
        return nullptr;
    }
    int items(int which) const { return world.carried().items[size_t(which)]; }
};

Controls press(bool Controls::*key) {
    Controls in;
    in.*key = true;
    return in;
}

bool all(const std::string &) {
    return true;
}

bool has(const std::vector<Problem> &problems, const std::string &part) {
    return std::any_of(problems.begin(), problems.end(),
                       [&](const Problem &p) { return p.line().find(part) != std::string::npos; });
}

int countOf(const std::vector<Sfx> &sounds, Sfx sfx) {
    return int(std::count(sounds.begin(), sounds.end(), sfx));
}

// game.ini's items: none written for a game without them; each read back as written, its use always said; a name,
// a value and one too many refused; a part that does nothing for its use named.
void testProject() {
    const std::string plain = writeProject(Project{});
    CHECK(plain.find("[item") == std::string::npos);
    Project p = itemGame();
    p.items[0].label = "Cherry Bomb";
    p.items[0].unused = {"colour=red"};
    const std::string written = writeProject(p);
    CHECK(written.find("\n[item bomb]\nlabel=Cherry Bomb\nuse=bomb\nmax=3\namount=2\nfuse=30\nradius=3\n") !=
          std::string::npos);
    CHECK(written.find("\n[item key]\nuse=card\nkept=on\n") != std::string::npos);
    CHECK(written.find("\n[item charm]\nuse=boost\nboost=speed\nseconds=2\n") != std::string::npos);
    Project back;
    CHECK(!parseProject(written, back) && back == p);
    CHECK(itemIndex(back, "flask") == 3 && itemIndex(back, "gem") == -1);
    for (const char *bad : {"[item two words]\n", "[item a]\n[item a]\n", "[item a]\nuse=hook\n", "[item a]\nmax=0\n",
                            "[item a]\nradius=9\n", "[item a]\nkept=yes\n"})
        CHECK(parseProject(std::string("[game]\nengine=platformer\n") + bad, back));
    std::string many = "[game]\nengine=platformer\n";
    for (int i = 0; i <= kMaxItems; ++i)
        many += "[item i" + std::to_string(i) + "]\n";
    CHECK(parseProject(many, back));
    // A card's fuse does nothing; an unknown part is kept, and named.
    ItemType card = p.items[1];
    card.fuse = 10;
    card.unused = {"fuze=3"};
    const std::vector<std::string> problems = itemTypeProblems(card);
    CHECK(problems.size() == 2 && problems[0].find("sets fuse, which does nothing") != std::string::npos);
    CHECK(problems[1].find("no part called fuze (fuse?)") != std::string::npos);
    CHECK(itemTypeProblems(itemGame().items[0]).empty());
    CHECK(itemPartUsed(p.items[0], "radius") && !itemPartUsed(p.items[0], "kept") && itemPartUsed(card, "max"));
}

// A bomb put down with Use Item: its fuse burns a tick at a time, and as it ends it blows up round itself, breaking
// the breakable and blast tiles it reaches, hitting the enemies, working a switch a shot works; none past its reach.
void testBomb() {
    Level level = flatLevel();
    level.setTile(kFrontPlane, 4, 11, tile::kCrackedBrick); // in reach
    level.setTile(kFrontPlane, 2, 10, tile::kStone);        // a blast tile, in reach
    level.setTile(kFrontPlane, 7, 11, tile::kCrackedBrick); // past it
    for (int y = 8; y < 11; ++y)
        level.setTile(kFrontPlane, 12, y, tile::kDoorPlain);
    level.objects.push_back(object("item", 3, 11, {{"item", "bomb"}}));
    const int lump = int(level.objects.size());
    level.objects.push_back(object("enemy", 5, 11, {{"kind", "lump"}}));
    const int far = int(level.objects.size());
    level.objects.push_back(object("enemy", 20, 11, {{"kind", "lump"}}));
    const int shot = int(level.objects.size());
    level.objects.push_back(object("switch", 2, 11, {{"target", "door"}, {"by", "shot"}}));
    const int up = int(level.objects.size());
    level.objects.push_back(object("switch", 1, 11, {{"target", "door"}, {"by", "up"}}));
    level.objects.push_back(object("door", 12, 8, {{"id", "door"}}, 1, 3));
    Play play(level, itemGame(), 1, blastTiles());
    play.run(1);
    CHECK(play.items(0) == 2 && play.world.carried().item[0] == 0 && play.world.itemOf(0) == &play.project.items[0]);
    play.world.takeSounds();
    play.world.tick(press(&Controls::item));
    const std::vector<Sfx> down = play.world.takeSounds();
    CHECK(countOf(down, Sfx::kBombDown) == 1 && play.items(0) == 1);
    const Actor *bomb = play.find(ActorType::kBomb);
    CHECK(bomb && bomb->timer == 30 && bomb->x == play.world.player().x && bomb->ground);
    // Tick by tick, till the last before it goes: nothing broken yet.
    for (int t = 29; t >= 1; --t) {
        play.world.tick({});
        bomb = play.find(ActorType::kBomb);
        CHECK(bomb && bomb->timer == t);
    }
    CHECK(play.world.level().tile(kFrontPlane, 4, 11) == tile::kCrackedBrick);
    CHECK(play.of(lump)->state != kStunned);
    play.world.takeSounds();
    play.world.tick({});
    CHECK(!play.find(ActorType::kBomb) && play.find(ActorType::kBlast));
    CHECK(play.world.level().tile(kFrontPlane, 4, 11) == 0 && play.world.level().tile(kFrontPlane, 2, 10) == 0);
    CHECK(play.world.level().tile(kFrontPlane, 7, 11) == tile::kCrackedBrick);
    // Three hits to a type of two: stunned; the one far off isn't touched.
    CHECK(play.of(lump)->state == kStunned && play.of(far)->state != kStunned && play.of(far)->health == 2);
    CHECK(play.of(shot)->on && !play.of(up)->on);
    CHECK(play.world.level().tile(kFrontPlane, 12, 9) == 0);
    // A sound of each once, however much it broke.
    const std::vector<Sfx> blast = play.world.takeSounds();
    CHECK(countOf(blast, Sfx::kBlast) == 1 && countOf(blast, Sfx::kBreak) == 1 && countOf(blast, Sfx::kStun) == 1);
    // Harmless to the player, who stood on it.
    CHECK(play.world.player().state == PlayerState::kGround);
    play.run(kBlastTicks);
    CHECK(!play.find(ActorType::kBlast));

    // A shot breaks the breakable but not the blast tile.
    Level wall = flatLevel();
    wall.setTile(kFrontPlane, 6, 11, tile::kStone);
    wall.setTile(kFrontPlane, 6, 10, tile::kStone);
    Play shooter(wall, Project{}, 1, blastTiles());
    shooter.run(1);
    shooter.run(60, press(&Controls::shoot));
    CHECK(shooter.world.level().tile(kFrontPlane, 6, 11) == tile::kStone && !shooter.find(ActorType::kShot));
}

// Thrown, a bomb flies ahead and up from the hands, lands and stays; a wall turns it back. Into a pit it's gone.
void testThrow() {
    Project game = itemGame();
    game.items[0].throwSpeed = 32;
    game.items[0].fuse = 120;
    Level level = flatLevel();
    Play play(level, game);
    play.world.carried().items[0] = 2;
    play.world.carried().item[0] = 0;
    play.world.tick(press(&Controls::item));
    const Actor *bomb = play.find(ActorType::kBomb);
    CHECK(bomb && bomb->vx == 32 && bomb->vy == -16 && !bomb->ground);
    play.run(80);
    bomb = play.find(ActorType::kBomb);
    CHECK(bomb && bomb->ground && bomb->vx == 0 && bomb->x > play.world.player().x + kTileUnits);
    const int landed = bomb ? bomb->x : 0;
    play.run(10);
    CHECK(play.find(ActorType::kBomb) && play.find(ActorType::kBomb)->x == landed);

    Level walled = flatLevel();
    for (int y = 0; y < 12; ++y)
        walled.setTile(kFrontPlane, 4, y, tile::kStone);
    Play back(walled, game);
    back.world.carried().items[0] = 1;
    back.world.carried().item[0] = 0;
    back.world.tick(press(&Controls::item));
    back.run(60);
    CHECK(back.find(ActorType::kBomb) && back.find(ActorType::kBomb)->x < 4 * kTileUnits);
}

// A bomb's blast hurts the players it reaches only as its item says: with health, as a hit, out of reach after;
// without, it kills. One put down and run from is safe.
void testSelfDamage() {
    Project game = itemGame();
    game.items[0].selfDamage = 2;
    game.health = 5;
    Play hurt(flatLevel(), game);
    hurt.world.carried().items[0] = 2;
    hurt.world.carried().item[0] = 0;
    hurt.world.tick(press(&Controls::item));
    hurt.run(30);
    CHECK(hurt.world.player().health == 3 && hurt.world.player().safeTicks > 0);

    game.health = 0;
    Play killed(flatLevel(), game);
    killed.world.carried().items[0] = 1;
    killed.world.carried().item[0] = 0;
    killed.world.tick(press(&Controls::item));
    killed.run(30);
    CHECK(killed.world.player().state == PlayerState::kDead);

    game.items[0].fuse = 60;
    Play ran(flatLevel(), game);
    ran.world.carried().items[0] = 1;
    ran.world.carried().item[0] = 0;
    ran.world.tick(press(&Controls::item));
    ran.run(60, press(&Controls::right));
    CHECK(ran.world.player().state != PlayerState::kDead && ran.find(ActorType::kBlast));
}

// A door or a holder that asks for a card opens touched by a player who carries one, which is used up unless it's
// kept; without one it stays shut, whatever key gems are held; one that asks for what isn't a card, or for an item
// the game doesn't make, never opens.
void testCards() {
    Level level = flatLevel();
    level.objects.push_back(object("item", 5, 11, {{"item", "pass"}}));
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 9, y, tile::kDoorPlain);
    const int door = int(level.objects.size());
    level.objects.push_back(object("door", 9, 9, {{"item", "pass"}, {"color", "red"}}, 1, 3));
    Play play(level, itemGame());
    play.run(200, press(&Controls::right));
    CHECK(!play.of(door)->on && play.items(1) == 0 && play.world.carried().item[0] == -1);
    CHECK(play.world.player().x > 10 * kTileUnits);

    // No card, but a red gem: shut.
    Level shut = level;
    shut.objects.erase(shut.objects.begin() + 2);
    shut.objects.push_back(object("key", 5, 11, {{"color", "red"}}));
    Play blocked(shut, itemGame());
    blocked.run(200, press(&Controls::right));
    CHECK(blocked.of(door - 1)->on && blocked.world.keys()[0] == 1 && blocked.world.player().x < 9 * kTileUnits);

    // A kept card opens two, and is still carried.
    Level two = flatLevel();
    two.objects.push_back(object("item", 5, 11, {{"item", "key"}}));
    for (int y = 9; y < 12; ++y) {
        two.setTile(kFrontPlane, 9, y, tile::kDoorPlain);
        two.setTile(kFrontPlane, 14, y, tile::kDoorPlain);
    }
    two.objects.push_back(object("door", 9, 9, {{"item", "key"}}, 1, 3));
    two.objects.push_back(object("door", 14, 9, {{"item", "key"}}, 1, 3));
    Play kept(two, itemGame());
    kept.run(300, press(&Controls::right));
    CHECK(kept.world.player().x > 15 * kTileUnits && kept.items(2) == 1);

    // A holder that asks for one works its target with it.
    Level holder = flatLevel();
    holder.objects.push_back(object("item", 5, 11, {{"item", "pass"}}));
    const int filled = int(holder.objects.size());
    holder.objects.push_back(object("holder", 8, 11, {{"item", "pass"}, {"target", "way"}}));
    for (int y = 9; y < 12; ++y)
        holder.setTile(kFrontPlane, 12, y, tile::kDoorPlain);
    holder.objects.push_back(object("door", 12, 9, {{"id", "way"}}, 1, 3));
    Play fill(holder, itemGame());
    fill.run(150, press(&Controls::right));
    CHECK(fill.of(filled)->on && fill.items(1) == 0 && fill.world.level().tile(kFrontPlane, 12, 10) == 0);

    // A door asking for a bomb stays shut, the bomb kept.
    Level bombDoor = flatLevel();
    bombDoor.objects.push_back(object("item", 5, 11, {{"item", "bomb"}}));
    for (int y = 9; y < 12; ++y)
        bombDoor.setTile(kFrontPlane, 9, y, tile::kDoorPlain);
    bombDoor.objects.push_back(object("door", 9, 9, {{"item", "bomb"}}, 1, 3));
    Play wrong(bombDoor, itemGame());
    wrong.run(200, press(&Controls::right));
    CHECK(wrong.items(0) == 2 && wrong.world.player().x < 9 * kTileUnits);

    // One asking for an item game.ini doesn't make, in a game with items or without, stays shut to its colour's gem
    // too; and a holder likewise, its target shut.
    for (const bool items : {true, false}) {
        Level gone = flatLevel();
        gone.objects.push_back(object("key", 5, 11, {{"color", "red"}}));
        for (int y = 9; y < 12; ++y) {
            gone.setTile(kFrontPlane, 9, y, tile::kDoorPlain);
            gone.setTile(kFrontPlane, 14, y, tile::kDoorPlain);
        }
        gone.objects.push_back(object("door", 9, 9, {{"item", "lost"}, {"color", "red"}}, 1, 3));
        Play lost(gone, items ? itemGame() : Project{});
        lost.run(200, press(&Controls::right));
        CHECK(lost.world.keys()[0] == 1 && lost.world.player().x < 9 * kTileUnits);
        gone.objects.back() = object("holder", 7, 11, {{"item", "lost"}, {"color", "red"}, {"target", "way"}});
        gone.objects.push_back(object("door", 9, 9, {{"id", "way"}}, 1, 3));
        Play unworked(gone, items ? itemGame() : Project{});
        unworked.run(200, press(&Controls::right));
        CHECK(unworked.world.keys()[0] == 1 && unworked.world.level().tile(kFrontPlane, 9, 10) != 0);
        const std::vector<std::string> saved = unworked.world.saveState();
        Play again(gone, items ? itemGame() : Project{});
        CHECK(again.world.loadState(saved));
    }
}

// A pickup gives its count, or its item's own, up to the most carried; with that many it's left where it is. The
// first carried is chosen; Next Item goes round those carried; Use Item with none, or a card, does nothing but say so.
void testPickupsAndControls() {
    Level level = flatLevel();
    level.objects.push_back(object("item", 5, 11, {{"item", "bomb"}}));
    level.objects.push_back(object("item", 6, 11, {{"item", "bomb"}}));
    const int third = int(level.objects.size());
    level.objects.push_back(object("item", 7, 11, {{"item", "flask"}, {"amount", "4"}}));
    const int left = int(level.objects.size());
    level.objects.push_back(object("item", 8, 11, {{"item", "bomb"}, {"amount", "1"}}));
    Play play(level, itemGame());
    CHECK(play.world.itemOf(0) == nullptr);
    play.world.takeSounds();
    play.world.tick(press(&Controls::item));
    CHECK(countOf(play.world.takeSounds(), Sfx::kBump) == 1);
    play.run(80, press(&Controls::right));
    // 2, then 1 more to its most of 3; the flask's 4; the last bomb left in the level.
    CHECK(play.items(0) == 3 && play.items(3) == 4 && !play.of(third)->alive && play.of(left)->alive);
    CHECK(play.world.carried().item[0] == 0);
    play.tap(&Controls::nextItem);
    CHECK(play.world.carried().item[0] == 3);
    play.tap(&Controls::nextItem);
    CHECK(play.world.carried().item[0] == 0);
    // Healing whole does nothing; in a game without health, nor does it ever.
    play.tap(&Controls::nextItem);
    play.world.takeSounds();
    play.tap(&Controls::item);
    CHECK(play.items(3) == 4 && countOf(play.world.takeSounds(), Sfx::kBump) == 1);
    // A card's use is touching what asks for it.
    play.world.carried().items[1] = 1;
    play.world.carried().item[0] = 1;
    play.tap(&Controls::item);
    CHECK(play.items(1) == 1);

    // With health: a flask gives health back, up to full; a charm its boost.
    Project game = itemGame();
    game.health = 5;
    Play healed(flatLevel(), game);
    healed.world.carried().items[3] = 2;
    healed.world.carried().items[4] = 1;
    healed.world.carried().item[0] = 3;
    healed.world.tick({});
    const_cast<Player &>(healed.world.player()).health = 2;
    healed.tap(&Controls::item);
    CHECK(healed.world.player().health == 4 && healed.items(3) == 1);
    healed.tap(&Controls::item);
    CHECK(healed.world.player().health == 5 && healed.items(3) == 0 && healed.world.carried().item[0] == 4);
    healed.tap(&Controls::item);
    CHECK(healed.world.player().boost == kBoostSpeed && healed.world.player().boostTicks > 0);
    CHECK(healed.items(4) == 0 && healed.world.carried().item[0] == -1);
}

// Saved mid-fuse, the world plays on the same, the bomb going off on the same tick; what's carried and chosen is
// saved with it, and it's this game.ini's alone. A saved game keeps the items by name.
void testState() {
    Level level = flatLevel();
    level.setTile(kFrontPlane, 4, 11, tile::kCrackedBrick);
    level.objects.push_back(object("enemy", 5, 11, {{"kind", "lump"}}));
    Play play(level, itemGame());
    play.world.carried().items = {3, 1, 0, 2};
    play.world.carried().item[0] = 0;
    play.world.tick(press(&Controls::item));
    play.run(12);
    const std::vector<std::string> state = play.world.saveState();
    bool saysItems = false;
    for (const std::string &line : state)
        saysItems = saysItems || (line.rfind("carried", 0) == 0 && line.find(" items=2,1,0,2") != std::string::npos);
    CHECK(saysItems);
    Play again(level, itemGame());
    CHECK(again.world.loadState(state) && again.find(ActorType::kBomb) && again.find(ActorType::kBomb)->timer == 18);
    CHECK(again.world.carried() == play.world.carried());
    for (int i = 0; i < 40; ++i) {
        play.world.tick({});
        again.world.tick({});
    }
    CHECK(again.world.saveState() == play.world.saveState());
    CHECK(again.world.level().tile(kFrontPlane, 4, 11) == 0);
    // A bomb of an item the game doesn't make isn't read.
    std::vector<std::string> bad = state;
    for (std::string &line : bad)
        if (line.find("type=" + std::to_string(int(ActorType::kBomb))) != std::string::npos)
            line += " kind=9";
    Play refused(level, itemGame());
    CHECK(!refused.world.loadState(bad));
    // Nor one saved with other items in game.ini, which the state has by place: one of them taken out, or a weapon
    // added.
    Project fewer = itemGame();
    fewer.items.erase(fewer.items.begin() + 1);
    Play changed(level, fewer);
    CHECK(!changed.world.loadState(state));
    Project armed = itemGame();
    armed.weapons.push_back(Weapon{});
    armed.weapons.back().name = "fan";
    Play rearmed(level, armed);
    CHECK(!rearmed.world.loadState(state));

    Progress p;
    p.map = "world.lvl";
    const std::string plain = writeProgress(p);
    CHECK(plain.find("item") == std::string::npos);
    p.items = {{"bomb", 2}, {"pass", 1}};
    p.item = {"bomb", "pass"};
    const std::string text = writeProgress(p);
    CHECK(text.find("\nitems=bomb:2,pass:1\nitem=bomb\nitem2=pass\n") != std::string::npos);
    Progress back;
    CHECK(!parseProgress(text, back) && back == p);
    CHECK(parseProgress("[saved game]\nmap=world.lvl\nitems=bomb\n", back));
}

// Two players carry the same items, each choosing their own to use; what one uses is gone for both.
void testTwoPlayers() {
    Level level = flatLevel();
    level.objects.push_back(object("item", 5, 11, {{"item", "bomb"}}));
    Play play(level, itemGame(), 2);
    play.run(40, press(&Controls::right));
    CHECK(play.items(0) == 2 && play.world.carried().item == (std::array<int, 2>{0, 0}));
    play.world.carried().items[1] = 1;
    play.world.tick({}, press(&Controls::nextItem));
    play.world.tick({}, {});
    CHECK(play.world.carried().item == (std::array<int, 2>{0, 1}));
    play.world.tick(press(&Controls::item), {});
    CHECK(play.items(0) == 1 && play.count(ActorType::kBomb) == 1);
    play.world.tick({}, press(&Controls::item));
    CHECK(play.items(1) == 1);
    const std::vector<std::string> state = play.world.saveState();
    Play again(level, itemGame(), 2);
    CHECK(again.world.loadState(state) && again.world.carried() == play.world.carried());
}

// A game without items: their objects aren't in its levels, and their controls do nothing; its world saves with no
// word of them.
void testPlain() {
    Level level = flatLevel();
    level.objects.push_back(object("item", 5, 11, {{"item", "bomb"}}));
    level.objects.push_back(object("walker", 12, 11, {{"dir", "left"}}));
    Play pressed(level, Project{});
    Play still(level, Project{});
    CHECK(pressed.count(ActorType::kItem) == 0);
    for (int i = 0; i < 90; ++i) {
        Controls in = press(&Controls::right);
        Controls same = in;
        in.item = i % 2 == 0;
        in.nextItem = i % 3 == 0;
        pressed.world.tick(in);
        still.world.tick(same);
    }
    const std::vector<std::string> a = pressed.world.saveState();
    const std::vector<std::string> b = still.world.saveState();
    CHECK(a.size() == b.size());
    for (size_t i = 0; i < a.size() && i < b.size(); ++i)
        if (a[i].rfind("controls", 0) != 0)
            CHECK(a[i] == b[i]);
    for (const std::string &line : b)
        for (const char *key : {" item=", " items=", "next_item"})
            CHECK(line.find(key) == std::string::npos);
    CHECK(!objectOffered("item", Project{}) && objectOffered("item", itemGame()));
}

// Check names an item game.ini doesn't make, a door asking for one no level gives or that isn't a card, and parts
// that do nothing; a door asking for a card has no word of key gems; bombs with nothing to break are no problem.
void testCheck() {
    Level level = flatLevel();
    level.objects.push_back(object("item", 5, 11, {{"item", "bom"}}));
    level.objects.push_back(object("item", 6, 11));
    level.objects.push_back(object("item", 7, 11, {{"item", "bomb"}}));
    for (int y = 9; y < 12; ++y)
        for (int x : {9, 11, 13, 15})
            level.setTile(kFrontPlane, x, y, tile::kDoorPlain);
    level.objects.push_back(object("door", 9, 9, {{"item", "pass"}}, 1, 3));
    level.objects.push_back(object("door", 11, 9, {{"item", "bomb"}}, 1, 3));
    level.objects.push_back(object("door", 13, 9, {{"item", "gate"}}, 1, 3));
    level.objects.push_back(object("holder", 15, 11, {{"item", "pass"}, {"target", "way"}}));
    level.objects.push_back(object("door", 15, 9, {{"id", "way"}}, 1, 3));
    Project game = itemGame();
    game.items[3].fuse = 5;
    const std::vector<Problem> problems = checkGame(game, {{"a.lvl", level}}, all);
    CHECK(has(problems, "bom, which game.ini doesn't make, so it isn't in the level (bomb?)"));
    CHECK(has(problems, "Item to Carry at 6,11 has no Item"));
    CHECK(has(problems, "Door at 9,9 asks for pass, but no Item to Carry in the game gives it"));
    CHECK(has(problems, "Gem Holder at 15,11 asks for pass, but no Item to Carry"));
    CHECK(has(problems, "Door at 11,9 asks for bomb, whose use is bomb, not card"));
    CHECK(has(problems, "Door at 13,9 asks for gate, which game.ini doesn't make"));
    CHECK(has(problems, "The item flask sets fuse"));
    CHECK(has(problems, "flask heals, which does nothing in a game without health"));
    CHECK(!has(problems, "key gem"));
    CHECK(!has(problems, "Item to Carry at 7,11"));
    // Given in another level, the card is no problem.
    Level other = flatLevel();
    other.objects.push_back(object("item", 5, 11, {{"item", "pass"}}));
    CHECK(!has(checkGame(game, {{"a.lvl", level}, {"b.lvl", other}}, all), "asks for pass, but"));
    // A door asking for a card in a game without items.
    CHECK(has(checkGame(Project{}, {{"a.lvl", level}}, all), "Door at 9,9 asks for pass, which game.ini doesn't make"));
    Project hurts = itemGame();
    hurts.items[0].selfDamage = 1;
    CHECK(has(checkGame(hurts, {{"b.lvl", other}}, all), "its blast kills them"));
}

// Use Item and Next Item are a demo's I and N.
void testDemo() {
    Demo demo;
    demo.level = "level1.lvl";
    demo.ticks = {DemoTick(kPressItem | kPressRight), kPressNextItem, 0};
    const std::string text = writeDemo(demo);
    CHECK(text.find("\n1 RI\n1 N\n1 -\n") != std::string::npos);
    Demo back;
    CHECK(!parseDemo(text, back) && back.ticks == demo.ticks);
}

// The art: each new frame on the engine's own sheet, none bigger than an item, those before where they were.
void testArt() {
    const SpriteSheet &sheet = builtinSprites();
    for (const char *name :
         {"item.carry.bomb", "item.carry.card", "item.carry.heal", "item.carry.boost", "bomb0", "bomb1"}) {
        const SpriteFrame *f = sheet.find(name);
        CHECK(f && f->w <= 16 && f->h <= 16);
    }
    CHECK(itemFrame(ItemUse::kCard) == "item.carry.card" && itemFrame(ItemUse::kHeal) == "item.carry.heal");
    const SpriteFrame *first = sheet.find("player.stand");
    CHECK(first && first->x == 0 && first->y == 0);
    const SpriteFrame *last = sheet.find("bomb1");
    CHECK(last && last->y + 32 <= sheet.image.h);
}

Color at(const Surface &s, int x, int y) {
    const uint8_t *p = s.row(y) + size_t(x) * 4;
    return {p[0], p[1], p[2]};
}

// The status bar: the item chosen and how many, under the score; nothing there for a game without items, or with
// none carried.
void testStatusBar() {
    const Art art;
    const auto drawn = [&](const World &world) {
        Surface s;
        s.create(320, 200, PixelFormat::kRGBA32);
        canvas::fill(s, 0, 0, 320, 200, {1, 2, 3});
        drawScoreBox(s, world, art);
        return s;
    };
    Play play(flatLevel(), itemGame());
    const Surface none = drawn(play.world);
    CHECK(at(none, 3, 34).r == 1);
    play.world.carried().items[0] = 7;
    play.world.carried().item[0] = 0;
    const Surface shown = drawn(play.world);
    CHECK(at(shown, 3, 34).r == 0 && at(shown, 2, 34).r == 170);
    Play plain(flatLevel(), Project{});
    CHECK(at(drawn(plain.world), 3, 34).r == 1);
}

#if RELUVA_PLATFORMER_EDITOR
// The editor: items made, changed and taken out, each undone, and saved; an Item to Carry placed and its item set; a
// door's card offered only in a game with items; the Game panel's Items page drawn.
void testEditor(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(!objectOffered("item", ed.project()));
    CHECK(ed.addItem("bomb") && !ed.addItem("bomb") && !ed.addItem("two words"));
    CHECK(ed.addItem("pass") && ed.setItemPart(1, "use", "card") && ed.setItemPart(1, "kept", "on"));
    CHECK(objectOffered("item", ed.project()));
    CHECK(ed.setItemPart(0, "radius", "4") && ed.setItemPart(0, "label", "Cherry"));
    CHECK(!ed.setItemPart(0, "radius", "99") && !ed.setItemPart(0, "colour", "red"));
    ed.undo();
    CHECK(ed.project().items[0].label.empty() && ed.project().items[0].radius == 4);
    ed.redo();
    const int placed = ed.placeObject("item", 8, 11);
    CHECK(placed >= 0);
    ed.setProp(placed, "item", "bomb");
    const int door = ed.placeObject("door", 10, 9);
    ed.setProp(door, "item", "pass");
    CHECK(ed.save());
    Project saved;
    CHECK(!loadProject(e.target.path, saved) && saved.items == ed.project().items);
    CHECK(saved.items.size() == 2 && saved.items[0].shownName() == "Cherry" && saved.items[1].kept);
    // Back from Player, the first, past Objects, the last, to Items, drawn.
    ed.setLayer(Editor::Layer::kObjects);
    CHECK(ed.step());
    e.sys.click(448, 10);
    CHECK(ed.step());
    for (int i = 0; i < 2; ++i) {
        e.sys.click(520, 178, MouseButton::kRight);
        CHECK(ed.step());
    }
    // The last made shown; on round to the first, and its Label row typed into.
    e.sys.click(520, 190);
    CHECK(ed.step());
    e.sys.click(520, 218);
    CHECK(ed.step());
    CHECK(ed.typing() && ed.typing()->text() == "Cherry");
    e.sys.key('a', keymod::kCtrl);
    e.sys.type("Big Bomb");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.project().items[0].label == "Big Bomb");
    ed.deleteItem(0);
    CHECK(ed.project().items.size() == 1);
    ed.undo();
    CHECK(ed.project().items.size() == 2);
}
#endif

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.items",
           {
               {"game.ini", [](const std::filesystem::path &) { testProject(); }},
               {"bomb", [](const std::filesystem::path &) { testBomb(); }},
               {"thrown", [](const std::filesystem::path &) { testThrow(); }},
               {"blast hurts", [](const std::filesystem::path &) { testSelfDamage(); }},
               {"cards", [](const std::filesystem::path &) { testCards(); }},
               {"pickups and controls", [](const std::filesystem::path &) { testPickupsAndControls(); }},
               {"saved", [](const std::filesystem::path &) { testState(); }},
               {"two players", [](const std::filesystem::path &) { testTwoPlayers(); }},
               {"without items", [](const std::filesystem::path &) { testPlain(); }},
               {"check", [](const std::filesystem::path &) { testCheck(); }},
               {"demo", [](const std::filesystem::path &) { testDemo(); }},
               {"art", [](const std::filesystem::path &) { testArt(); }},
               {"status bar", [](const std::filesystem::path &) { testStatusBar(); }},
#if RELUVA_PLATFORMER_EDITOR
               {"editor", testEditor},
#endif
           });
