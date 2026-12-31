// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: bosses, game.ini's enemy types with an attack
// pattern, phases by the shots left, a weak spot and other types carried
// (docs/engines/platformer/formats/game-ini.md#bosses): read and written,
// played tick by tick, kept by a saved game, set in the editor, checked,
// and drawn.

#include "engines/platformer/formats/project.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#if RELUVA_PLATFORMER_EDITOR
#include "tests/engines/platformer/unit/editing.h"
#endif

#include <algorithm>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;
#if RELUVA_PLATFORMER_EDITOR
using reluva::platformer::editing::Editing;
#endif

namespace {

constexpr int kFloor = 12 * kTileUnits; // the top of flatLevel's floor

// A level 40 x 16 with a grass floor whose top is row 12, the player's start at column `start`, and an exit.
Level flatLevel(int start = 3) {
    Level level;
    level.create(40, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back({"start", start, 11, 1, 1, {}});
    level.objects.push_back({"exit", 38, 10, 1, 2, {}});
    return level;
}

// A game's enemy of the kind at the tile.
LevelObject own(const std::string &kind, int x, int y, std::map<std::string, std::string> props = {}) {
    props["kind"] = kind;
    return {"enemy", x, y, 1, 1, std::move(props)};
}

Project withTypes(const std::string &sections) {
    Project project;
    const Error e = parseProject("[game]\nengine=platformer\n" + sections, project);
    CHECK(!e);
    if (e)
        reluva::test::fail(e.message);
    return project;
}

struct Play {
    Project project;
    World world;

    Play(const Level &level, const Project &p, int skill = kNormal)
        : project(p), world(level, "boss.lvl", builtinTiles(), project, skill, carried()) {}

    static Carried carried() {
        Carried c;
        c.ammo = 99;
        return c;
    }
    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
    // One shot ahead, and till it's reached whatever it's going to.
    void shoot() {
        Controls in;
        in.shoot = true;
        world.tick(in);
        for (int i = 0; i < 100 && count(ActorType::kShot) > 0; ++i)
            run(1);
        run(10);
    }
    // The level's own enemy (not one made in play), the first or the one after.
    Actor &enemy(int which = 0) {
        for (const Actor &a : world.actors())
            if (a.type == ActorType::kEnemy && a.object >= 0 && which-- == 0)
                return const_cast<Actor &>(a);
        reluva::test::fail("no such enemy");
        return const_cast<Actor &>(world.actors().front());
    }
    int count(ActorType type, bool made = false) const {
        return int(std::count_if(world.actors().begin(), world.actors().end(),
                                 [&](const Actor &a) { return a.alive && a.type == type && (!made || a.object < 0); }));
    }
};

// game.ini's boss parts: read, written back the same, only those set written; out of range refused.
void testReadWrite() {
    const std::string boss = "[enemy boss]\nmove=walk\nshots=12\nscale=2\npattern=walk 60, shoot 3, rest 20\n"
                             "summons=2\nphase2=8\nphase2_as=angry\nphase3=4\nphase3_as=wild\nweak_x=4\nweak_y=0\n"
                             "weak_w=8\nweak_h=6\nattached=eye 4 2, eye 20 2\nguarded=on\n";
    const Project project = withTypes(boss + "\n[enemy angry]\nmove=charge\n\n[enemy wild]\n\n[enemy eye]\n");
    const EnemyType &t = project.enemies[0];
    CHECK(t.scale == 2 && t.pattern == "walk 60, shoot 3, rest 20" && t.summons == 2 && t.phase2 == 8 &&
          t.phase2As == "angry" && t.phase3 == 4 && t.phase3As == "wild" && t.weakX == 4 && t.weakW == 8 &&
          t.weakH == 6 && t.attached == "eye 4 2, eye 20 2" && t.guarded);
    Project again;
    CHECK(!parseProject(writeProject(project), again) && again == project);
    CHECK(writeProject(project).find("pattern=walk 60, shoot 3, rest 20\n") != std::string::npos);
    // A walker's defaults, unset, aren't written.
    CHECK(writeProject(withTypes("[enemy plain]\n")).find("pattern") == std::string::npos);
    for (const char *bad : {"scale=5", "phase2=51", "weak_w=65", "summons=0", "guarded=maybe"}) {
        Project p;
        CHECK(parseProject(std::string("[game]\nengine=platformer\n[enemy b]\n") + bad + "\n", p));
    }

    const std::vector<PatternStep> steps = parsePattern("walk 10, rest 5 , shoot 3,charge 6, hop 30, summon imp");
    CHECK((steps == std::vector<PatternStep>{{PatternAction::kWalk, 10, ""},
                                             {PatternAction::kRest, 5, ""},
                                             {PatternAction::kShoot, 3, ""},
                                             {PatternAction::kCharge, 6, ""},
                                             {PatternAction::kHop, 30, ""},
                                             {PatternAction::kSummon, 1, "imp"}}));
    std::vector<std::string> said;
    CHECK(parsePattern("fly 3, walk, shoot 12, summon, rest 9000, rest 2", &said).size() == 1);
    CHECK(said.size() == 5);
    const std::vector<Attachment> carried = parseAttached("eye 4 2, bad, claw -8 20", &said);
    CHECK((carried == std::vector<Attachment>{{"eye", 4, 2}, {"claw", -8, 20}}) && said.size() == 6);
}

// A pattern played tick by tick: walking, resting, a spread of darts, a charge, a hop; then round again.
void testPattern() {
    const Project project = withTypes("[enemy boss]\nshots=20\nhop=40\ncharge_speed=32\naim=player\ndart_speed=32\n"
                                      "pattern=walk 10, rest 5, shoot 3, charge 6, hop 30\n");
    Level level = flatLevel();
    level.objects.push_back(own("boss", 25, 11, {{"dir", "right"}}));
    Play play(level, project);
    const int x0 = play.enemy().x;
    play.run(10);
    CHECK(play.enemy().x == x0 + 80 && play.enemy().dx == 1 && play.enemy().dy == 0);
    play.run(5);
    CHECK(play.enemy().x == x0 + 80 && play.enemy().dx == 2);
    CHECK(play.count(ActorType::kDart) == 0);
    play.run(1);
    // At the player's side, fanned: the outer two a quarter of their speed up and down.
    std::vector<int> ups;
    for (const Actor &a : play.world.actors())
        if (a.alive && a.type == ActorType::kDart) {
            CHECK(a.vx == -32);
            ups.push_back(a.vy);
        }
    CHECK((ups == std::vector<int>{-8, 0, 8}));
    // The charge turns it to the player, and rushes.
    play.run(1);
    CHECK(play.enemy().dir == -1 && play.enemy().state == kCharging && play.enemy().x == x0 + 80 - 32);
    play.run(5);
    CHECK(play.enemy().x == x0 + 80 - 6 * 32 && play.enemy().state == kMoving && play.enemy().dx == 4);
    play.run(1);
    CHECK(play.enemy().y < kFloor && !play.enemy().ground);
    play.run(29);
    CHECK(play.enemy().ground && play.enemy().y == kFloor && play.enemy().dx == 0 && play.enemy().dy == 0);
    const int x1 = play.enemy().x;
    play.run(1);
    CHECK(play.enemy().x == x1 - 8);

    // Saved part way and played on, it does the same.
    Play saved(level, project);
    saved.run(19);
    Play loaded(level, project);
    CHECK(loaded.world.loadState(saved.world.saveState()));
    saved.run(80);
    loaded.run(80);
    CHECK(loaded.world.saveState() == saved.world.saveState());

    // An enemy without a pattern is as before: its pattern fields untouched.
    Level plain = flatLevel();
    plain.objects.push_back(own("plain", 25, 11, {{"dir", "right"}}));
    Play none(plain, withTypes("[enemy plain]\n"));
    none.run(50);
    CHECK(none.enemy().dx == 0 && none.enemy().dy == 0);
}

// A dropper's pattern waits while it hangs, drops or climbs: no step fires from the ceiling; landed, it runs.
void testDropperWaits() {
    const Project project = withTypes("[enemy drop]\nshots=20\nmove=drop\naim=player\npattern=shoot 1, rest 10\n");
    Level level = flatLevel();
    level.objects.push_back(own("drop", 25, 4));
    Play far(level, project);
    far.run(120);
    CHECK(far.enemy().state == kHanging && far.count(ActorType::kDart) == 0);
    CHECK(far.enemy().dx == 0 && far.enemy().dy == 0);
    // Over the player it drops, and only once down does its pattern shoot.
    Level over = flatLevel(25);
    over.objects.push_back(own("drop", 25, 4));
    Play near(over, project);
    bool shotUp = false;
    bool shotDown = false;
    for (int i = 0; i < 300; ++i) {
        const int state = near.enemy().state;
        const bool up = state == kHanging || state == kDropping || state == kRising;
        const int darts = near.count(ActorType::kDart);
        near.run(1);
        if (near.count(ActorType::kDart) > darts)
            (up ? shotUp : shotDown) = true;
    }
    CHECK(!shotUp && shotDown);
}

// Summoned: one of the type each time, up to its most alive at once, made in play and kept by a saved game.
void testSummon() {
    const Project project = withTypes("[enemy boss]\nshots=20\nspeed=0\npattern=summon imp, rest 20\nsummons=2\n"
                                      "\n[enemy imp]\nspeed=0\ntouch=safe\n");
    Level level = flatLevel();
    level.objects.push_back(own("boss", 25, 11));
    Play play(level, project);
    play.run(1);
    CHECK(play.count(ActorType::kEnemy, true) == 1);
    play.run(21);
    CHECK(play.count(ActorType::kEnemy, true) == 2);
    play.run(42);
    CHECK(play.count(ActorType::kEnemy, true) == 2);
    Play loaded(level, project);
    CHECK(loaded.world.loadState(play.world.saveState()));
    CHECK(loaded.count(ActorType::kEnemy, true) == 2 && loaded.world.saveState() == play.world.saveState());
}

// What a boss summoned falls stunned as it's beaten, as what it carries does, saved in the fight or not; another's
// summons, and one from a save made before they were linked, stay.
void testSummonsFall() {
    const Project project = withTypes("[enemy boss]\nshots=2\nspeed=0\npattern=summon imp, rest 20\nsummons=2\n"
                                      "\n[enemy imp]\nspeed=0\ntouch=safe\n\n[enemy caller]\nspeed=0\nshots=0\n"
                                      "pattern=summon sprite, rest 20\n\n[enemy sprite]\nspeed=0\ntouch=safe\n");
    Level level = flatLevel();
    level.objects.push_back(own("boss", 8, 11));
    level.objects.push_back(own("caller", 35, 11));
    // Of the boss's imps (kind 1) or the caller's sprites (kind 3).
    const auto summoned = [](const Play &p, int kind, int state) {
        return int(std::count_if(p.world.actors().begin(), p.world.actors().end(), [&](const Actor &a) {
            return a.alive && a.type == ActorType::kEnemy && a.object < 0 && a.kind == kind && a.state == state;
        }));
    };
    Play play(level, project);
    play.run(22);
    CHECK(summoned(play, 1, kMoving) == 2 && summoned(play, 3, kMoving) == 2);
    Play loaded(level, project);
    CHECK(loaded.world.loadState(play.world.saveState()));
    for (Play *p : {&play, &loaded}) {
        p->shoot();
        p->shoot();
        CHECK(p->enemy(0).state == kStunned);
        CHECK(summoned(*p, 1, kStunned) == 2 && summoned(*p, 1, kMoving) == 0);
        CHECK(summoned(*p, 3, kStunned) == 0 && summoned(*p, 3, kMoving) >= 2);
    }
    CHECK(loaded.world.saveState() == play.world.saveState());

    // Saved before summons were linked: none of them is the boss's, so none falls.
    Play old(level, project);
    old.run(22);
    std::vector<std::string> lines = old.world.saveState();
    for (std::string &line : lines)
        if (const size_t at = line.find(" holds="); at != std::string::npos)
            line.erase(at, line.find(' ', at + 1) - at);
    Play before(level, project);
    CHECK(before.world.loadState(lines));
    before.shoot();
    before.shoot();
    CHECK(before.enemy(0).state == kStunned && summoned(before, 1, kMoving) == 2);
}

// Phases by the shots left: at each it moves as its phase's type, its pattern begun again; placed with fewer shots,
// it starts in the phase.
void testPhases() {
    const Project project = withTypes("[enemy boss]\nspeed=4\nshots=6\nphase2=4\nphase2_as=fast\nphase3=2\n"
                                      "phase3_as=still\n\n[enemy fast]\nspeed=12\n\n[enemy still]\nspeed=0\n");
    Level level = flatLevel(12);
    level.objects.push_back(own("boss", 22, 11, {{"dir", "right"}}));
    Play play(level, project);
    const auto step = [&] {
        const int x = play.enemy().x;
        play.run(1);
        return play.enemy().x - x;
    };
    CHECK(step() == 4);
    play.shoot();
    CHECK(play.enemy().health == 5 && step() == 4);
    play.shoot();
    CHECK(play.enemy().health == 4 && step() == 12);
    play.shoot();
    play.shoot();
    CHECK(play.enemy().health == 2 && step() == 0);

    Level placed = flatLevel();
    placed.objects.push_back(own("boss", 22, 11, {{"dir", "right"}, {"shots", "3"}}));
    Play later(placed, project);
    const int x = later.enemy().x;
    later.run(1);
    CHECK(later.enemy().x - x == 12);
    // The type it's drawn as is its phase's too.
    CHECK(&enemyPhase(project, project.enemies[0], 4) == &project.enemies[1] &&
          &enemyPhase(project, project.enemies[0], 5) == &project.enemies[0]);
}

// A weak spot: only shots there hurt; elsewhere they're turned away. It's measured as it faces right, mirrored as it
// faces left.
void testWeakSpot() {
    // 32 pixels high, so a shot meets it 16 to 22 pixels from its top.
    const std::string types = "[enemy big]\nspeed=0\nshots=3\nwidth=32\nheight=32\n";
    const auto healthAfterShot = [&](const std::string &weak, const char *dir) {
        Level level = flatLevel();
        level.objects.push_back(own("big", 12, 11, {{"dir", dir}}));
        Play play(level, withTypes(types + weak));
        play.world.takeSounds();
        play.shoot();
        return play.enemy().health;
    };
    CHECK(healthAfterShot("", "right") == 2);
    CHECK(healthAfterShot("weak_w=32\nweak_h=8\n", "right") == 3);
    CHECK(healthAfterShot("weak_y=16\nweak_w=32\nweak_h=8\n", "right") == 2);
    // The near side, facing right; facing left, the far side.
    CHECK(healthAfterShot("weak_y=16\nweak_w=8\nweak_h=8\n", "right") == 2);
    CHECK(healthAfterShot("weak_y=16\nweak_w=8\nweak_h=8\n", "left") == 3);

    // A turned-away shot stops, with a bump.
    Level level = flatLevel();
    level.objects.push_back(own("big", 12, 11));
    Play play(level, withTypes(types + "weak_w=32\nweak_h=8\n"));
    play.world.takeSounds();
    Controls in;
    in.shoot = true;
    play.world.tick(in);
    bool bumped = false;
    for (int i = 0; i < 40; ++i) {
        play.run(1);
        const std::vector<Sfx> sounds = play.world.takeSounds();
        bumped = bumped || std::count(sounds.begin(), sounds.end(), Sfx::kBump) > 0;
    }
    CHECK(bumped && play.count(ActorType::kShot) == 0);
}

// What a boss carries: placed on it, going with it and turned with it; shot first, as it's in front; broken off once
// its shots are taken, with its points; guarding it till then. Beaten, the boss leaves the rest to fall stunned.
void testAttached() {
    const Project project = withTypes("[enemy boss]\nspeed=0\nshots=2\nwidth=32\nheight=32\nguarded=on\n"
                                      "attached=eye 0 19, plate 31 19\n"
                                      "\n[enemy eye]\nmove=fixed\nshots=2\npoints=300\nwidth=8\nheight=8\n"
                                      "\n[enemy plate]\nmove=fixed\nwidth=4\nheight=8\n");
    Level level = flatLevel();
    level.objects.push_back(own("boss", 12, 11, {{"dir", "right"}, {"target", "d1"}}));
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 20, y, tile::kStone);
    level.objects.push_back({"door", 20, 9, 1, 3, {{"id", "d1"}}});
    Play play(level, project);
    // By their order among the level's own, which made in play never changes.
    const auto at = [&](int which) -> Actor & { return play.enemy(which); };
    CHECK(at(1).state == kAttached && at(2).state == kAttached && at(1).dx == 1 && at(2).dx == 2);
    // Its middle at the place, from the boss's left as it faces right.
    const int left = at(0).x - at(0).halfWidth;
    CHECK(at(1).x == left && at(1).y == at(0).y - 32 * kUnit + 19 * kUnit + 4 * kUnit);
    CHECK(at(2).x == left + 31 * kUnit);
    // Turned, they're mirrored.
    at(0).dir = -1;
    play.run(1);
    CHECK(at(1).x == at(0).x + at(0).halfWidth && at(1).dir == -1);
    at(0).dir = 1;
    play.run(1);

    // Shots hit the eye in front; while it's there the boss is guarded.
    play.shoot();
    CHECK(at(1).health == 1 && at(0).health == 2);
    const int64_t score = play.world.carried().score;
    play.shoot();
    CHECK(!at(1).alive && play.world.carried().score == score + 300);
    play.shoot();
    CHECK(at(0).health == 1);
    play.shoot();
    CHECK(at(0).state == kStunned);
    play.run(2);
    CHECK(at(2).state == kStunned);
    // Its target is worked as the boss is beaten, as an arena's is.
    CHECK(play.world.level().tile(kFrontPlane, 20, 10) == 0);

    // Guarded only by what can be broken off: with the eye unbreakable, and out of the shots' way on top, the boss is
    // hurt at once.
    Project unbreakable = project;
    unbreakable.enemies[1].shots = 0;
    unbreakable.enemies[0].attached = "eye 10 2, plate 31 19";
    Play open(level, unbreakable);
    open.shoot();
    CHECK(open.enemy(0).health == 1);

    // A carried type's phases are left out: shot down into one, it stays on its boss, drawn as itself.
    Project phased = project;
    phased.enemies[1].phase2 = 1;
    phased.enemies[1].phase2As = "plate";
    Play held(level, phased);
    held.shoot();
    held.run(5);
    CHECK(held.enemy(1).health == 1 && held.enemy(1).state == kAttached && held.enemy(1).dx == 1);
    CHECK(held.enemy(1).x == held.enemy(0).x - held.enemy(0).halfWidth && held.enemy(0).health == 2);

    // Saved with what it carries, the level plays on the same.
    Play saved(level, project);
    saved.shoot();
    Play loaded(level, project);
    CHECK(loaded.world.loadState(saved.world.saveState()));
    saved.run(30);
    loaded.run(30);
    CHECK(loaded.world.saveState() == saved.world.saveState());
}

// Its own frames drawn at its type's scale, and as its phase's type, but for one carried.
void testDrawn() {
    Project project = withTypes("[enemy boss]\nspeed=0\nshots=4\nphase2=2\nphase2_as=other\n\n[enemy other]\n"
                                "speed=0\nlooks=charger\n");
    Level level = flatLevel();
    level.objects.push_back(own("boss", 12, 11));
    Art art;
    art.setEnemyTypes(project.enemies);
    Surface plain;
    plain.create(320, 200, PixelFormat::kRGBA32);
    Surface big = plain;
    Surface phase = plain;
    Play one(level, project);
    drawWorld(plain, one.world, art, Camera{});
    project.enemies[0].scale = 3;
    Play three(level, project);
    drawWorld(big, three.world, art, Camera{});
    CHECK(big.pixels != plain.pixels);
    project.enemies[0].scale = 1;
    Play later(level, project);
    later.enemy().health = 2;
    drawWorld(phase, later.world, art, Camera{});
    CHECK(phase.pixels != plain.pixels);
    // Carried, it has no phases: drawn as its own type whatever its shots left.
    Surface carried = plain;
    later.enemy().state = kAttached;
    drawWorld(carried, later.world, art, Camera{});
    CHECK(carried.pixels == plain.pixels);
}

std::vector<std::string> gameProblems(const Project &project) {
    Level level = flatLevel();
    std::vector<std::string> out;
    for (const Problem &p : checkGame(project, {{"a.lvl", level}}, [](const std::string &) { return true; }))
        if (p.level.empty())
            out.push_back(p.text);
    return out;
}

bool has(const std::vector<std::string> &found, const std::string &line) {
    const bool there = std::find(found.begin(), found.end(), line) != found.end();
    if (!there)
        reluva::test::fail("not said: " + line);
    return there;
}

// What Check says of bosses' parts.
void testCheck() {
    const std::vector<std::string> found = gameProblems(
        withTypes("[enemy boss]\nshots=6\npattern=fly 3, summon impp, summon heavy, hop 20\nphase2=8\nphase2_as=angri\n"
                  "phase3=3\nweak_x=10\nweak_w=8\nweak_h=4\nattached=gun 2 2, nobody 1 1\n"
                  "\n[enemy imp]\n\n[enemy heavy]\nattached=imp 0 0\n\n[enemy gun]\nmove=fixed\npattern=rest 5\n"
                  "\n[enemy bird]\nmove=fly\nshots=2\nguarded=on\nsummons=4\npattern=hop 10\n\n[enemy angry]\n"));
    CHECK(has(found, "game.ini: The enemy type boss's pattern: the step \"fly 3\" isn't one: a step is walk, charge, "
                     "hop, shoot, summon or rest, and its number, so it's left out"));
    CHECK(has(found, "game.ini: The enemy type boss has phase2 at 8 shots left, but it takes 6, so it starts in "
                     "phase 2"));
    CHECK(has(found, "game.ini: The enemy type boss has phase3 at 3 shots left, but phase3_as names no type, so it "
                     "stays as it is"));
    CHECK(has(found, "game.ini: The enemy type boss's weak spot goes past its body, 12 x 14 pixels, so shots there "
                     "miss it"));
    CHECK(has(found, "game.ini: The enemy type boss's pattern hops, but its hop is 0, so it doesn't leave the "
                     "ground"));
    CHECK(has(found, "game.ini: The enemy type boss in phase 2 is angri, which game.ini doesn't make (angry?), so "
                     "it stays as it is"));
    CHECK(has(found, "game.ini: The enemy type boss summons impp, which game.ini doesn't make (imp?), so the step "
                     "does nothing"));
    CHECK(has(found, "game.ini: The enemy type boss summons heavy, which comes without what it carries"));
    CHECK(has(found, "game.ini: The enemy type boss carries nobody, which game.ini doesn't make, so it isn't there"));
    CHECK(has(found, "game.ini: The enemy type boss carries gun, whose own pattern, phases and attached are left "
                     "out: carried, it only rides, shoots and is shot"));
    CHECK(has(found, "game.ini: The enemy type bird sets guarded, which does nothing for one that carries nothing "
                     "(attached is empty)"));
    CHECK(has(found, "game.ini: The enemy type bird sets summons, which does nothing for one whose pattern summons "
                     "nothing"));
    CHECK(has(found, "game.ini: The enemy type bird's pattern hops, but it never comes down to the ground to hop "
                     "from"));
    // A pattern of only one-tick steps fires every tick, a phase's type's as any.
    const std::vector<std::string> hasty =
        gameProblems(withTypes("[enemy boss]\nshots=6\npattern=walk 30, shoot 2\nphase2=3\nphase2_as=rage\n"
                               "\n[enemy rage]\npattern=shoot 2, summon imp\n\n[enemy caller]\npattern=summon imp\n"
                               "\n[enemy gunner]\npattern=shoot 1, shoot 3\n\n[enemy imp]\n"));
    CHECK(has(hasty, "game.ini: The enemy type rage's pattern only shoots and summons, each step a tick long, so it "
                     "shoots and summons every tick: a rest step (rest 30) would space them"));
    CHECK(has(hasty, "game.ini: The enemy type caller's pattern only summons, each step a tick long, so it summons "
                     "every tick: a rest step (rest 30) would space them"));
    CHECK(has(hasty, "game.ini: The enemy type gunner's pattern only shoots, each step a tick long, so it shoots "
                     "every tick: a rest step (rest 30) would space them"));
    CHECK(hasty.size() == 3);
    // A boss whose parts are all as they should be has nothing said of it.
    const std::vector<std::string> good = gameProblems(
        withTypes("[enemy boss]\nshots=6\nhop=30\naim=player\npattern=walk 60, shoot 3, hop 20, summon imp\n"
                  "phase2=3\nphase2_as=imp\nweak_w=12\nweak_h=4\nattached=imp 2 2\nguarded=on\n\n[enemy imp]\n"));
    CHECK(good.empty());
}

#if RELUVA_PLATFORMER_EDITOR
// The Game panel's enemy types: the Boss page's parts set, typed text among them, and kept in game.ini.
void testEditor(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(ed.addEnemyType("boss") && ed.addEnemyType("imp"));
    CHECK(ed.setEnemyTypePart(0, "pattern", "  walk 60, summon imp ") && ed.setEnemyTypePart(0, "phase2", "3"));
    CHECK(ed.setEnemyTypePart(0, "phase2_as", "imp") && ed.setEnemyTypePart(0, "attached", "imp 2 2"));
    CHECK(!ed.setEnemyTypePart(0, "phase2", "60"));
    CHECK(ed.project().enemies[0].pattern == "walk 60, summon imp");
    ed.undo();
    CHECK(ed.project().enemies[0].attached.empty());
    ed.redo();
    CHECK(ed.save());
    Project saved;
    CHECK(!loadProject(e.target.path, saved));
    CHECK(saved.enemies == ed.project().enemies && saved.enemies[0].phase2As == "imp");

    // On the Game panel's Enemies page, showing the type made last, its Parts turned back from Moving to Boss: the
    // Pattern row, the first, typed into, and its right button clearing it.
    ed.setLayer(Editor::Layer::kObjects);
    CHECK(ed.step());
    e.sys.click(448, 10); // the toolbar's Game
    CHECK(ed.step());
    for (int i = 0; i < 8; ++i) {
        // Settings: back past Objects, Items, Boosts, Weapons, Health, Episodes and Abilities to Enemies.
        e.sys.click(520, 178, MouseButton::kRight);
        CHECK(ed.step());
    }
    e.sys.click(520, 216, MouseButton::kRight); // Parts
    CHECK(ed.step());
    e.sys.click(520, 229); // Pattern
    CHECK(ed.step());
    e.sys.type("rest 5");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.project().enemies[1].pattern == "rest 5");
    e.sys.click(520, 229, MouseButton::kRight);
    CHECK(ed.step());
    CHECK(ed.project().enemies[1].pattern.empty());
}
#endif

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.bosses", {
                                         {"read write", [](const std::filesystem::path &) { testReadWrite(); }},
                                         {"pattern", [](const std::filesystem::path &) { testPattern(); }},
                                         {"dropper waits", [](const std::filesystem::path &) { testDropperWaits(); }},
                                         {"summon", [](const std::filesystem::path &) { testSummon(); }},
                                         {"summons fall", [](const std::filesystem::path &) { testSummonsFall(); }},
                                         {"phases", [](const std::filesystem::path &) { testPhases(); }},
                                         {"weak spot", [](const std::filesystem::path &) { testWeakSpot(); }},
                                         {"attached", [](const std::filesystem::path &) { testAttached(); }},
                                         {"drawn", [](const std::filesystem::path &) { testDrawn(); }},
                                         {"check", [](const std::filesystem::path &) { testCheck(); }},
#if RELUVA_PLATFORMER_EDITOR
                                         {"editor", [](const std::filesystem::path &tmp) { testEditor(tmp); }},
#endif
                                     });
