// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the objects a game's game.ini's objects may give its levels, item boxes, devices and bonus
// words, and the collections that count enemies beaten, boxes opened and devices destroyed; as play, saved levels,
// two players, the difficulties, the art, Check and the editor have them; and a game without them as it was
// (docs/engines/platformer/systems/objects.md#boxes-devices-and-letters).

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

// A level 40 x 16 with a grass floor whose top is row 12, the player's start at column 3, an exit at column 36, and
// a door of stone at column 20, d1, for what's tested to open.
Level flatLevel() {
    Level level;
    level.create(40, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 20, y, tile::kStone);
    level.objects.push_back(object("start", 3, 11));
    level.objects.push_back(object("exit", 36, 10, {}, 1, 2));
    level.objects.push_back(object("door", 20, 9, {{"id", "d1"}}, 1, 3));
    return level;
}

// A game with all three of game.ini's objects, and a bomb.
Project objectGame() {
    Project p;
    p.objects = kExtraBox | kExtraDevice | kExtraLetter;
    ItemType bomb;
    bomb.name = "bomb";
    bomb.fuse = 30;
    bomb.radius = 2;
    p.items = {bomb};
    return p;
}

struct Play {
    Project project;
    World world;

    explicit Play(const Level &level, const Project &p = objectGame(), int skill = kNormal, int players = 1)
        : project(p), world(level, "objectives.lvl", builtinTiles(), project, skill, Carried{}, {}, {}, players) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
    // A shot, and long enough for it to reach across the level.
    void shoot() {
        Controls in;
        in.shoot = true;
        world.tick(in);
        run(40);
    }
    void jump() {
        Controls in;
        in.jump = true;
        run(12, in);
        run(60);
    }
    void walkTo(int tx) {
        Controls in;
        in.right = true;
        for (int i = 0; i < 2000 && world.player().x < tx * kTileUnits + kTileUnits / 2; ++i)
            world.tick(in);
        world.tick({});
    }
    const Actor *find(ActorType type) const {
        for (const Actor &a : world.actors())
            if (a.alive && a.type == type)
                return &a;
        return nullptr;
    }
    // The actor made from the level's object of that number, the first of them.
    const Actor *of(int object) const {
        for (const Actor &a : world.actors())
            if (a.object == object)
                return &a;
        return nullptr;
    }
    // A box's pickup: the actor after it.
    const Actor *pickup(int object) const {
        const Actor *box = of(object);
        return box && box->dx > 0 ? box + box->dx : nullptr;
    }
    bool doorShut() const { return world.level().tile(kFrontPlane, 20, 10) != 0; }
};

int countOf(const std::vector<Sfx> &sounds, Sfx sfx) {
    return int(std::count(sounds.begin(), sounds.end(), sfx));
}

bool all(const std::string &) {
    return true;
}

std::vector<std::string> lines(const std::vector<Problem> &problems) {
    std::vector<std::string> out;
    for (const Problem &p : problems)
        out.push_back(p.text);
    return out;
}

bool has(const std::vector<std::string> &found, const std::string &part) {
    return std::any_of(found.begin(), found.end(),
                       [&](const std::string &line) { return line.find(part) != std::string::npos; });
}

// game.ini's objects: none written for a game without them, each read back as written, a name it hasn't refused;
// each offers its objects and no others.
void testProject() {
    CHECK(writeProject(Project{}).find("objects=") == std::string::npos);
    Project p;
    p.objects = kExtraBox | kExtraLetter;
    const std::string written = writeProject(p);
    CHECK(written.find("\nobjects=box,letter\n") != std::string::npos);
    Project back;
    CHECK(!parseProject(written, back) && back == p);
    CHECK(parseProject("[game]\nengine=platformer\nobjects=box barrel\n", back));
    CHECK(!parseProject("[game]\nengine=platformer\nobjects=device\n", back) && back.objects == kExtraDevice);
    const Project none;
    for (const char *type : {"box", "device", "word", "letter"})
        CHECK(!objectOffered(type, none) && objectOffered(type, objectGame()));
    CHECK(objectOffered("box", p) && !objectOffered("device", p) && objectOffered("letter", p));
}

// A box is a wall till it's opened: walked into, stood on, a shot stops at it. Hit from below by the head, it opens,
// once, with a sound, works its target, and its pickup hops out and is taken.
void testHead() {
    Level level = flatLevel();
    level.objects.push_back(object("box", 3, 9, {{"holds", "points"}, {"value", "500"}, {"target", "d1"}}));
    level.objects.push_back(object("box", 8, 11, {{"holds", "life"}}));
    Play play(level);
    const int box = 3;
    CHECK(play.of(box)->type == ActorType::kBox && play.pickup(box)->state == kItemInBox);
    CHECK(play.pickup(box)->kind == int(ItemKind::kPoints) && play.pickup(box)->value == 500);
    // Walking right stops at the other box, a wall.
    play.walkTo(12);
    CHECK(play.world.player().x == 8 * kTileUnits - kPlayerHalfWidth);
    CHECK(play.of(4)->on);
    Play head(level);
    head.world.takeSounds();
    head.jump();
    CHECK(!head.of(box)->on && !head.doorShut());
    const std::vector<Sfx> sounds = head.world.takeSounds();
    CHECK(countOf(sounds, Sfx::kBoxOpen) == 1 && countOf(sounds, Sfx::kBump) == 1);
    // It fell back on the player under it, and is taken.
    CHECK(!head.pickup(box)->alive && head.world.carried().score == 500);
    head.jump();
    CHECK(head.world.carried().score == 500);
}

// Shot, a box of one hit opens; its pickup hops out from where it was and lands on the floor, the same every time,
// and isn't taken till touched. One of three hits takes three, and one only the head opens knocks at a shot.
void testShot() {
    Level level = flatLevel();
    level.objects.push_back(object("box", 10, 11, {{"holds", "ammo"}, {"amount", "7"}}));
    Play play(level);
    play.world.takeSounds();
    Controls in;
    in.shoot = true;
    play.world.tick(in);
    int top = 1 << 30;
    for (int i = 0; i < 60; ++i) {
        play.world.tick({});
        if (const Actor *item = play.pickup(3); item->state == kItemFalling)
            top = std::min(top, item->y);
    }
    const Actor *item = play.pickup(3);
    CHECK(!play.of(3)->on && item->alive && item->state == kItemFalling);
    CHECK(item->ground && item->y == 12 * kTileUnits && item->x == 10 * kTileUnits + kTileUnits / 2);
    // It rose more than half a tile from where the box was.
    CHECK(top < 12 * kTileUnits - kTileUnits / 2);
    CHECK(item->value == 7);
    const int ammo = play.world.carried().ammo;
    play.walkTo(10);
    CHECK(!play.pickup(3)->alive && play.world.carried().ammo == ammo + 7);

    Level tough = flatLevel();
    tough.objects.push_back(object("box", 10, 11, {{"holds", "drop"}, {"hits", "3"}}));
    tough.objects.push_back(object("box", 6, 10, {{"holds", "drop"}, {"open", "head"}}));
    Play three(tough);
    three.shoot();
    three.shoot();
    CHECK(three.of(3)->on && three.of(3)->health == 1);
    three.world.takeSounds();
    three.shoot();
    CHECK(!three.of(3)->on && countOf(three.world.takeSounds(), Sfx::kBoxOpen) == 1);
    // The head's own: a shot only knocks, and stops.
    Level head = flatLevel();
    head.objects.push_back(object("box", 10, 11, {{"open", "head"}, {"holds", "drop"}}));
    Play knocked(head);
    knocked.world.takeSounds();
    knocked.shoot();
    CHECK(knocked.of(3)->on && countOf(knocked.world.takeSounds(), Sfx::kBump) == 1);
}

// Landed on with the pogo stick, a box opens, and the player falls on through where it was; one that stays is a
// block after, its pickup landing on its top; a bomb's blast opens one in its reach.
void testPogoAndBomb() {
    Level level = flatLevel();
    level.objects[0] = object("start", 3, 10);
    level.objects.push_back(object("box", 3, 11, {{"holds", "drop"}, {"open", "pogo"}}));
    Play play(level);
    play.run(20);
    CHECK(play.of(3)->on && play.world.player().y == 11 * kTileUnits);
    Controls in;
    in.pogo = true;
    play.world.tick(in);
    int lowest = 0;
    for (int i = 0; i < 120; ++i) {
        play.world.tick({});
        lowest = std::max(lowest, play.world.player().y);
    }
    CHECK(!play.of(3)->on && lowest == 12 * kTileUnits);

    Level stays = flatLevel();
    stays.objects.push_back(object("box", 10, 11, {{"holds", "drop"}, {"after", "stays"}}));
    Play kept(stays);
    kept.shoot();
    kept.run(60);
    CHECK(!kept.of(3)->on && kept.pickup(3)->ground && kept.pickup(3)->y == 11 * kTileUnits);
    kept.walkTo(12);
    CHECK(kept.world.player().x == 10 * kTileUnits - kPlayerHalfWidth);

    Level bombed = flatLevel();
    bombed.objects.push_back(object("box", 5, 11, {{"holds", "drop"}, {"open", "bomb"}}));
    Play blast(bombed);
    blast.world.carried().items[0] = 1;
    blast.world.carried().item[0] = 0;
    blast.shoot();
    CHECK(blast.of(3)->on);
    Controls use;
    use.item = true;
    blast.world.tick(use);
    blast.run(40);
    CHECK(!blast.of(3)->on);
}

// A level saved with a pickup in the air, out of its box, plays on the same once loaded.
void testSavedMidPop() {
    Level level = flatLevel();
    level.objects.push_back(object("box", 10, 11, {{"holds", "key"}, {"color", "blue"}, {"hits", "2"}}));
    Play play(level);
    play.shoot();
    Play other(level);
    CHECK(other.world.loadState(play.world.saveState()) && other.of(3)->health == 1);
    Controls in;
    in.shoot = true;
    play.world.tick(in);
    for (int i = 0; i < 40 && play.of(3)->on; ++i)
        play.world.tick({});
    play.run(4);
    CHECK(play.pickup(3)->state == kItemFalling && !play.pickup(3)->ground);
    const std::vector<std::string> mid = play.world.saveState();
    Play again(level);
    CHECK(again.world.loadState(mid));
    CHECK(again.pickup(3)->state == kItemFalling && again.pickup(3)->y == play.pickup(3)->y);
    play.run(60);
    again.run(60);
    CHECK(again.world.saveState() == play.world.saveState());
    CHECK(play.pickup(3)->ground && play.pickup(3)->value == 1);
    // Loaded, the box opened is no wall: the player walks through where it was.
    again.walkTo(12);
    CHECK(again.world.keys()[1] == 1 && again.world.player().x >= 12 * kTileUnits);
}

// A device takes its hits, a sound each, then is destroyed: it gives its points, works its target, and shots pass
// it by. One only a bomb harms stops shots, unharmed; one that harms hurts the player touching it.
void testDevice() {
    Level level = flatLevel();
    level.objects.push_back(object("device", 9, 10, {{"hits", "3"}, {"target", "d1"}, {"points", "700"}}, 2, 2));
    Play play(level);
    play.world.takeSounds();
    play.shoot();
    play.shoot();
    CHECK(play.of(3)->on && play.of(3)->health == 1 && play.doorShut());
    CHECK(countOf(play.world.takeSounds(), Sfx::kDeviceHit) == 2);
    play.shoot();
    CHECK(!play.of(3)->on && !play.doorShut() && play.world.carried().score == 700);
    CHECK(countOf(play.world.takeSounds(), Sfx::kDeviceDown) == 1);
    // Down, it stops no shot: one goes on to the wall past it.
    play.shoot();
    CHECK(play.of(3)->health == 0);

    Level bomb = flatLevel();
    bomb.objects.push_back(object("device", 9, 10, {{"hits", "1"}, {"by", "bomb"}}, 2, 2));
    Play proof(bomb);
    proof.shoot();
    CHECK(proof.of(3)->on);

    Level harms = flatLevel();
    harms.objects.push_back(object("device", 6, 10, {{"touch", "harms"}}, 2, 2));
    Play hurt(harms);
    hurt.walkTo(7);
    CHECK(hurt.world.outcome() == Outcome::kDied);
}

// A collection counts enemies beaten, boxes opened and devices destroyed as it does items taken; one fallen out of
// the level counts as beaten; with Shows Count each shows how many.
void testCounted() {
    Level level = flatLevel();
    level.objects.push_back(object("walker", 9, 11, {{"set", "all"}, {"dir", "left"}}));
    level.objects.push_back(object("box", 12, 11, {{"set", "all"}}));
    level.objects.push_back(object("device", 15, 10, {{"set", "all"}, {"hits", "1"}}, 2, 2));
    level.objects.push_back(object("counter", 1, 1, {{"id", "all"}, {"target", "d1"}, {"count", "on"}}));
    Play play(level);
    play.world.setPowers({true, false});
    CHECK(play.of(6)->value == 3);
    play.shoot();
    CHECK(play.of(3)->state == kStunned && play.doorShut());
    play.shoot();
    CHECK(!play.of(4)->on && play.doorShut());
    play.shoot();
    CHECK(!play.of(5)->on && !play.doorShut() && !play.of(6)->on);

    // Fallen out: a walker over a hole in the floor.
    Level hole = flatLevel();
    for (int x = 26; x < 35; ++x)
        for (int y = 12; y < hole.height; ++y)
            hole.setTile(kFrontPlane, x, y, 0);
    hole.objects.push_back(object("walker", 30, 4, {{"set", "pit"}}));
    hole.objects.push_back(object("counter", 1, 1, {{"id", "pit"}, {"target", "d1"}}));
    Play fell(hole);
    CHECK(fell.doorShut());
    fell.run(200);
    CHECK(!fell.doorShut());
}

// A word's letters taken in its order give its bonus, an extra life and work its target, and it's spelt; out of
// order, each still gives its points, but the word nothing. Kept in a saved level.
void testLetters() {
    const auto spelling = [](const std::vector<int> &columns) {
        Level level = flatLevel();
        level.objects.push_back(object(
            "word", 1, 1,
            {{"id", "w"}, {"word", "sky"}, {"bonus", "5000"}, {"each", "100"}, {"life", "on"}, {"target", "d1"}}));
        for (size_t i = 0; i < columns.size(); ++i)
            level.objects.push_back(
                object("letter", columns[i], 11, {{"word", "w"}, {"index", std::to_string(i + 1)}}));
        return level;
    };
    Play play(spelling({6, 8, 10}));
    const Actor *word = play.find(ActorType::kWord);
    CHECK(word && word->text == "SKY" && word->on);
    CHECK(play.of(4)->text == "S" && play.of(6)->text == "Y");
    play.walkTo(9);
    CHECK(play.world.lettersTaken(*word) == std::vector<bool>({true, true, false}));
    // Saved part way, it's spelt the same once loaded.
    Play loaded(spelling({6, 8, 10}));
    CHECK(loaded.world.loadState(play.world.saveState()));
    const int lives = play.world.carried().lives;
    play.world.takeSounds();
    play.walkTo(11);
    CHECK(!play.find(ActorType::kWord) || !play.of(3)->on);
    CHECK(play.of(3)->state == 0 && !play.doorShut() && play.world.carried().lives == lives + 1);
    CHECK(play.world.carried().score == 300 + 5000 && countOf(play.world.takeSounds(), Sfx::kWord) == 1);
    loaded.walkTo(11);
    CHECK(loaded.world.saveState() == play.world.saveState());

    Play wrong(spelling({10, 8, 6}));
    wrong.walkTo(11);
    CHECK(!wrong.of(3)->on && wrong.of(3)->state == 1 && wrong.doorShut());
    CHECK(wrong.world.carried().score == 300 && wrong.world.carried().lives == 3);
    // A letter past its word's end, or of no word, isn't there.
    Level stray = spelling({6, 8, 10});
    stray.objects.push_back(object("letter", 14, 11, {{"word", "w"}, {"index", "4"}}));
    stray.objects.push_back(object("letter", 15, 11, {{"index", "1"}}));
    Play strays(stray);
    CHECK(!strays.of(7) && !strays.of(8));
}

// A box, a device and a letter the difficulty leaves out aren't there, and a word spelt there needs only the letters
// there are; two players share what's opened, the second's head opening a box.
void testSkillAndTwo() {
    Level level = flatLevel();
    level.objects.push_back(object("box", 3, 9, {{"holds", "drop"}, {"skill", "hard"}}));
    level.objects.push_back(object("device", 9, 10, {{"skill", "hard"}}, 2, 2));
    level.objects.push_back(object("word", 1, 1, {{"id", "w"}, {"word", "AB"}, {"target", "d1"}}));
    level.objects.push_back(object("letter", 6, 11, {{"word", "w"}, {"index", "1"}}));
    level.objects.push_back(object("letter", 8, 11, {{"word", "w"}, {"index", "2"}, {"skill", "hard"}}));
    Play normal(level);
    CHECK(!normal.find(ActorType::kBox) && !normal.find(ActorType::kDevice));
    normal.walkTo(7);
    CHECK(!normal.doorShut());
    Play hard(level, objectGame(), kHard);
    CHECK(hard.find(ActorType::kBox) && hard.find(ActorType::kDevice));
    // A word whose letters are all left out isn't there, nor shown.
    Level none = flatLevel();
    none.objects.push_back(object("word", 1, 1, {{"id", "w"}, {"word", "A"}}));
    none.objects.push_back(object("letter", 6, 11, {{"word", "w"}, {"skill", "hard"}}));
    Play bare(none);
    CHECK(!bare.find(ActorType::kWord));
    CHECK(Play(none, objectGame(), kHard).find(ActorType::kWord));

    Level two = flatLevel();
    two.objects.push_back(object("box", 3, 9, {{"holds", "drop"}, {"target", "d1"}}));
    Play both(two, objectGame(), kNormal, 2);
    Controls jump;
    jump.jump = true;
    for (int i = 0; i < 12; ++i)
        both.world.tick({}, jump);
    CHECK(!both.of(3)->on && !both.doorShut());
}

// A game without the objects places none of them; and one with them, in a level without any, plays as one without:
// tick for tick, and saved the same.
void testWithout() {
    Level level = flatLevel();
    level.objects.push_back(object("box", 3, 9, {{"holds", "drop"}}));
    level.objects.push_back(object("word", 1, 1, {{"id", "w"}}));
    level.objects.push_back(object("letter", 6, 11, {{"word", "w"}}));
    Play plain(level, Project{});
    CHECK(!plain.find(ActorType::kBox) && !plain.find(ActorType::kWord) && !plain.find(ActorType::kItem));
    plain.jump();
    CHECK(plain.world.player().y == 12 * kTileUnits);

    Level bare = flatLevel();
    bare.objects.push_back(object("walker", 12, 11));
    Play without(bare, Project{});
    Play with(bare, objectGame());
    with.project.items.clear();
    without.walkTo(8);
    with.walkTo(8);
    without.shoot();
    with.shoot();
    CHECK(without.world.saveState() == with.world.saveState());
}

// The art: each frame there, none moving the frames before it; a word's strip drawn along the bottom in a level
// with one, nothing there in one without.
void testArt() {
    const SpriteSheet &sheet = builtinSprites();
    for (const char *name : {"box", "box.empty", "item.letter", "device", "word"}) {
        const SpriteFrame *f = sheet.find(name);
        CHECK(f && f->w <= 16 && f->h <= 16);
    }
    const SpriteFrame *bomb = sheet.find("bomb1");
    const SpriteFrame *box = sheet.find("box");
    CHECK(bomb && box && (box->y > bomb->y || (box->y == bomb->y && box->x > bomb->x)));
    Level level = flatLevel();
    level.objects.push_back(object("word", 1, 1, {{"id", "w"}, {"word", "AB"}}));
    level.objects.push_back(object("letter", 6, 11, {{"word", "w"}, {"index", "1"}}));
    const auto strip = [](const World &world) {
        Surface s;
        s.create(320, 200, PixelFormat::kRGBA32);
        canvas::fill(s, 0, 0, 320, 200, {1, 2, 3});
        drawWordStrip(s, world);
        const uint8_t *p = s.row(190) + size_t(150) * 4;
        return p[0] != 1;
    };
    Play with(level);
    Play without(flatLevel());
    CHECK(strip(with.world) && !strip(without.world));
    // The world drawn with a shut box, one breaking and a device, as it is.
    Level things = flatLevel();
    things.objects.push_back(object("box", 6, 11, {{"holds", "drop"}}));
    things.objects.push_back(object("box", 10, 11, {{"holds", "drop"}}));
    things.objects.push_back(object("device", 13, 10, {}, 2, 2));
    Play drawn(things);
    drawn.shoot();
    const Art art;
    Camera camera;
    Surface s;
    s.create(320, 200, PixelFormat::kRGBA32);
    drawWorld(s, drawn.world, art, camera);
    const uint8_t *crate = s.row(11 * kTileSize + 8) + size_t(6 * kTileSize + 8) * 4;
    const Color sky = drawn.world.level().sky;
    CHECK(crate[0] != sky.r || crate[1] != sky.g || crate[2] != sky.b);
}

// What Check says: a box holding nothing and working nothing, its pickup's value one it can't have, its weapon one
// the game hasn't, or the game without boxes; a word whose letters are missing, doubled, past its end, or of no
// word; a guard in a collection; a device only a bomb harms in a game without bombs. A level using them well has none.
void testCheck() {
    Level good = flatLevel();
    good.objects.push_back(object("box", 6, 11, {{"holds", "points"}, {"value", "500"}, {"target", "d1"}}));
    good.objects.push_back(object("word", 1, 1, {{"id", "w"}, {"word", "AB"}}));
    good.objects.push_back(object("letter", 6, 11, {{"word", "w"}, {"index", "1"}}));
    good.objects.push_back(object("letter", 7, 11, {{"word", "w"}, {"index", "2"}}));
    good.objects.push_back(object("walker", 9, 11, {{"set", "c"}}));
    good.objects.push_back(object("counter", 2, 1, {{"id", "c"}, {"text", "Done"}}));
    CHECK(lines(checkLevel(good, all)).empty());

    Level level = flatLevel();
    level.objects.push_back(object("box", 6, 11, {{"after", "stays"}}));
    level.objects.push_back(object("box", 7, 11, {{"holds", "points"}, {"value", "300"}}));
    level.objects.push_back(object("box", 12, 11));
    level.objects.push_back(object("word", 1, 1, {{"id", "w"}, {"word", "ABC"}}));
    level.objects.push_back(object("letter", 6, 11, {{"word", "w"}, {"index", "1"}}));
    level.objects.push_back(object("letter", 7, 11, {{"word", "w"}, {"index", "1"}}));
    level.objects.push_back(object("letter", 8, 11, {{"word", "w"}, {"index", "5"}}));
    level.objects.push_back(object("letter", 9, 11, {}));
    level.objects.push_back(object("letter", 10, 11, {{"word", "d1"}}));
    level.objects.push_back(object("guard", 11, 11, {{"set", "c"}}));
    level.objects.push_back(object("counter", 2, 1, {{"id", "c"}, {"text", "Done"}}));
    const std::vector<std::string> found = lines(checkLevel(level, all));
    CHECK(has(found, "The Item Box at 6,11 holds nothing, works no target, is in no Collection and stays once opened"));
    // An empty one that breaks is a wall to break.
    CHECK(!has(found, "The Item Box at 12,11"));
    CHECK(has(found, "The Item Box at 7,11's Points can't have Points \"300\": the game uses 100"));
    CHECK(has(found, "The Bonus Word at 1,1 has no Bonus Letter for its letter 2, B, so it can't be spelt"));
    CHECK(has(found, "The Bonus Word at 1,1 has 2 Bonus Letters for its letter 1, A"));
    CHECK(has(found, "The Bonus Letter at 8,11 is letter 5, but its word, ABC, has 3, so it isn't in the level"));
    CHECK(has(found, "The Bonus Letter at 9,11 has no Word, so it isn't in the level"));
    CHECK(has(found, "The Bonus Letter at 10,11's Word d1 isn't a Bonus Word, so it isn't in the level"));
    CHECK(has(found, "The Guard at 11,11 is in the Collection c, but it's never beaten"));

    // What only the game knows.
    Project game = objectGame();
    game.items.clear();
    Level odd = flatLevel();
    odd.objects.push_back(object("box", 6, 11, {{"holds", "weapon"}, {"weapon", "zap"}}));
    odd.objects.push_back(object("device", 9, 10, {{"by", "bomb"}}, 2, 2));
    const auto hasFile = [](const std::string &) { return true; };
    const std::vector<std::string> inGame = lines(checkGame(game, {{"level1.lvl", odd}}, hasFile));
    CHECK(has(inGame, "The Item Box at 6,11's Weapon is of the weapon zap, which game.ini doesn't make"));
    CHECK(has(inGame, "The Device at 9,10 is harmed by a bomb alone, but game.ini makes no item whose use is bomb"));
    const std::vector<std::string> plain = lines(checkGame(Project{}, {{"level1.lvl", odd}}, hasFile));
    CHECK(
        has(plain, "The Item Box at 6,11 is in a game whose game.ini's objects hasn't box, so it isn't in the level"));
}

// Two boxes on one tile: the tile stays a wall till both are open, and the one still shut is the one hit, whether
// the first broke or stays.
void testTwoOnATile() {
    Level level = flatLevel();
    level.objects.push_back(object("box", 10, 11, {{"holds", "drop"}}));
    level.objects.push_back(object("box", 10, 11, {{"holds", "drop"}}));
    Play play(level);
    play.shoot();
    CHECK(!play.of(3)->on && play.of(4)->on);
    CHECK(play.world.tileAt(10, 11).solid != 0);
    play.shoot();
    CHECK(!play.of(4)->on && play.world.tileAt(10, 11).solid == 0);

    Level stays = flatLevel();
    stays.objects.push_back(object("box", 10, 11, {{"holds", "drop"}, {"after", "stays"}}));
    stays.objects.push_back(object("box", 10, 11, {{"holds", "drop"}}));
    Play kept(stays);
    kept.shoot();
    kept.shoot();
    CHECK(!kept.of(3)->on && !kept.of(4)->on && kept.world.tileAt(10, 11).solid != 0);
}

// Those never beaten aren't counted in a collection: a game's enemy never stunned and a guard, set in one, leave it
// to be done by the rest.
void testNeverBeaten() {
    Project game = objectGame();
    EnemyType rock = enemyDefaults(EnemyMove::kWalk, "rock");
    rock.speed = 0;
    rock.shots = 0;
    game.enemies.push_back(rock);
    Level level = flatLevel();
    level.objects.push_back(object("enemy", 14, 11, {{"kind", "rock"}, {"set", "c"}}));
    level.objects.push_back(object("guard", 16, 11, {{"set", "c"}}));
    level.objects.push_back(object("box", 10, 11, {{"set", "c"}}));
    level.objects.push_back(object("counter", 2, 1, {{"id", "c"}, {"target", "d1"}}));
    Play play(level, game);
    CHECK(play.of(6)->value == 1);
    play.shoot();
    CHECK(!play.of(5)->on && !play.doorShut());
    const std::vector<std::string> found = lines(checkGame(game, {{"level1.lvl", level}}, all));
    CHECK(has(found, "sets Collection, which does nothing: its type is never stunned"));
    CHECK(has(found, "The Guard at 16,11 is in the Collection c, but it's never beaten, so it isn't counted"));
}

// A word of small and accented letters: each letter a character, in capitals, as play, the strip, the status window
// and Check have it.
void testAccented() {
    Level level = flatLevel();
    level.objects.push_back(object("word", 1, 1, {{"id", "w"}, {"word", "été"}, {"target", "d1"}}));
    level.objects.push_back(object("letter", 6, 11, {{"word", "w"}, {"index", "1"}}));
    level.objects.push_back(object("letter", 8, 11, {{"word", "w"}, {"index", "3"}}));
    level.objects.push_back(object("letter", 9, 11, {{"word", "w"}, {"index", "4"}}));
    CHECK(splitLetters(wordLetters(level.objects[3])) == std::vector<std::string>({"É", "T", "É"}));
    CHECK(letterOf(level, level.objects[5]) == "É" && letterOf(level, level.objects[6]).empty());
    Play play(level);
    const Actor *word = play.find(ActorType::kWord);
    CHECK(word && word->text == "ÉTÉ" && play.of(4)->text == "É" && !play.of(6));
    play.walkTo(7);
    CHECK(play.world.lettersTaken(*word) == std::vector<bool>({true, false, false}));
    const std::vector<std::string> found = lines(checkLevel(level, all));
    CHECK(has(found, "The Bonus Word at 1,1 has no Bonus Letter for its letter 2, T, so it can't be spelt"));
    CHECK(has(found, "The Bonus Letter at 9,11 is letter 4, but its word, ÉTÉ, has 3"));
    // Sixteen letters, not sixteen bytes.
    LevelObject longWord = object("word", 1, 1, {{"word", "ééééééééééééééééé"}});
    CHECK(splitLetters(wordLetters(longWord)).size() == size_t(kMaxWordLetters));
}

// Where the player starts in a box, Check says so, as of a wall; and of a box over a solid tile, which stays.
void testBoxedIn() {
    Level level = flatLevel();
    level.objects.push_back(object("box", 3, 11, {{"holds", "drop"}}));
    level.objects.push_back(object("box", 12, 12, {{"holds", "drop"}}));
    const std::vector<std::string> found = lines(roomProblems(level, builtinTiles()));
    CHECK(has(found, "The Player Start at 3,11 has an Item Box where the player stands, so they start in a wall"));
    CHECK(has(found, "The Item Box at 12,12 is over a solid tile, which is still there once it's opened"));
    CHECK(found.size() == 2);
    CHECK(roomProblems(flatLevel(), builtinTiles()).empty());
}

#if RELUVA_PLATFORMER_EDITOR
// The editor: the Game panel's Objects page turns boxes on; a box placed holds what's chosen, and choosing another
// pickup leaves its old one's properties behind.
void testEditor(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(!objectOffered("box", ed.project()));
    ed.setLayer(Editor::Layer::kObjects);
    CHECK(ed.step());
    e.sys.click(448, 10);
    CHECK(ed.step());
    e.sys.click(520, 178, MouseButton::kRight); // Settings: back from Player to Objects, the last
    CHECK(ed.step());
    e.sys.click(520, 187); // Item Boxes
    CHECK(ed.step());
    CHECK(ed.project().objects == kExtraBox && objectOffered("box", ed.project()));
    const int box = ed.placeObject("box", 8, 11);
    CHECK(box >= 0);
    ed.setProp(box, "holds", "ammo");
    ed.setProp(box, "amount", "9");
    ed.setProp(box, "target", "d1");
    CHECK(e.level().objects[size_t(box)].prop("amount") == "9");
    ed.setProp(box, "holds", "points");
    const LevelObject &placed = e.level().objects[size_t(box)];
    CHECK(placed.prop("amount").empty() && placed.prop("holds") == "points" && placed.prop("target") == "d1");
    CHECK(ed.save());
    Project saved;
    CHECK(!loadProject(e.target.path, saved) && saved.objects == kExtraBox);
}
#endif

} // namespace

static const reluva::test::Suite kSuite("platformer.unit.objectives",
                                        {
                                            {"project", [](const std::filesystem::path &) { testProject(); }},
                                            {"head", [](const std::filesystem::path &) { testHead(); }},
                                            {"shot", [](const std::filesystem::path &) { testShot(); }},
                                            {"pogo and bomb", [](const std::filesystem::path &) { testPogoAndBomb(); }},
                                            {"saved mid pop", [](const std::filesystem::path &) { testSavedMidPop(); }},
                                            {"device", [](const std::filesystem::path &) { testDevice(); }},
                                            {"counted", [](const std::filesystem::path &) { testCounted(); }},
                                            {"letters", [](const std::filesystem::path &) { testLetters(); }},
                                            {"skill and two", [](const std::filesystem::path &) { testSkillAndTwo(); }},
                                            {"without", [](const std::filesystem::path &) { testWithout(); }},
                                            {"art", [](const std::filesystem::path &) { testArt(); }},
                                            {"check", [](const std::filesystem::path &) { testCheck(); }},
                                            {"two on a tile", [](const std::filesystem::path &) { testTwoOnATile(); }},
                                            {"never beaten", [](const std::filesystem::path &) { testNeverBeaten(); }},
                                            {"accented", [](const std::filesystem::path &) { testAccented(); }},
                                            {"boxed in", [](const std::filesystem::path &) { testBoxedIn(); }},
#if RELUVA_PLATFORMER_EDITOR
                                            {"editor", [](const std::filesystem::path &tmp) { testEditor(tmp); }},
#endif
                                        });
