// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: what walks and stands on a world map, the
// wanderers that send the player back or play a level and the blockers
// that stand in the way, saved with the map, and what Check says of them
// (docs/engines/platformer/systems/objects.md#wanderers-and-blockers).

#include "engines/platformer/formats/save.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"

#include "tests/support/test.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;

namespace {

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}) {
    return {type, x, y, 1, 1, std::move(props)};
}

// A map 30 x 20 of open ground, the player's start at (3, 3).
Level mapLevel() {
    Level map;
    map.kind = LevelKind::kMap;
    map.create(30, 20);
    map.objects.push_back(object("start", 3, 3));
    return map;
}

// A tile's middle across, and its foot, where a thing on it stands.
int middle(int tx) {
    return tx * kTileUnits + kTileUnits / 2;
}
int foot(int ty) {
    return (ty + 1) * kTileUnits;
}

Controls press(bool Controls::*key) {
    Controls in;
    in.*key = true;
    return in;
}

struct Play {
    Project project;
    World world;

    explicit Play(const Level &level, const std::set<std::string> &done = {}, int players = 1)
        : world(level, "map.lvl", builtinTiles(), project, kNormal, Carried{}, {}, done, players) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks && world.outcome() == Outcome::kPlaying; ++i)
            world.tick(in);
    }
    const Player &p() const { return world.player(); }
    const Actor *find(ActorType type) const {
        for (const Actor &a : world.actors())
            if (a.alive && a.type == type)
                return &a;
        return nullptr;
    }
};

// A wanderer walks from tile middle to tile middle, 32 ticks a tile at 8 units a tick, and turns back from the tile
// before a wall, so that it keeps between the two.
void testWalk() {
    Level map = mapLevel();
    map.setTile(kFrontPlane, 14, 5, tile::kMapTree);
    map.objects.push_back(object("wanderer", 10, 5, {{"dir", "right"}}));
    Play play(map);
    CHECK(play.world.wanderers());
    const Actor *w = play.find(ActorType::kWanderer);
    if (!w)
        return test::fail("no wanderer");
    play.run(1);
    CHECK(w->x == middle(10) && w->y == foot(5));
    play.run(3 * 32);
    CHECK(w->x == middle(13) && w->dx == -1);
    int least = w->x;
    int most = w->x;
    for (int i = 0; i < 400; ++i) {
        play.run(1);
        least = std::min(least, w->x);
        most = std::max(most, w->x);
        CHECK(w->y == foot(5));
    }
    // Back to its home and beyond, as far as the map's open ground goes; never into the tree.
    CHECK(most == middle(13) && least < middle(10));

    // Walled in both ways, it stands; at a speed of 0 it stands as well.
    Level walled = mapLevel();
    walled.setTile(kFrontPlane, 9, 5, tile::kMapTree);
    walled.setTile(kFrontPlane, 11, 5, tile::kMapTree);
    walled.objects.push_back(object("wanderer", 10, 5, {{"dir", "left"}}));
    walled.objects.push_back(object("wanderer", 20, 5, {{"speed", "0"}}));
    Play stuck(walled);
    stuck.run(100);
    for (const Actor &a : stuck.world.actors())
        if (a.type == ActorType::kWanderer)
            CHECK(a.y == foot(5) && (a.x == middle(10) || a.x == middle(20)));

    // A hand-edited speed past the editor's 64 is held to it, so that it can't step past a tile's middle into the
    // tree beyond.
    map.objects.back().props["speed"] = "1000";
    Play fast(map);
    const Actor *quick = fast.find(ActorType::kWanderer);
    if (!quick)
        return test::fail("no wanderer");
    CHECK(quick->speed == 64);
    for (int i = 0; i < 400; ++i) {
        fast.run(1);
        CHECK(quick->x >= 0 && quick->x < 14 * kTileUnits);
    }
}

// Arrows on a map turn a wanderer round a loop of its own, back to where it began; a stop arrow stands it there.
void testArrows() {
    Level map = mapLevel();
    map.objects.push_back(object("wanderer", 5, 5, {{"dir", "right"}}));
    map.objects.push_back(object("arrow", 8, 5, {{"dir", "down"}}));
    map.objects.push_back(object("arrow", 8, 9, {{"dir", "left"}}));
    map.objects.push_back(object("arrow", 5, 9, {{"dir", "up"}}));
    map.objects.push_back(object("arrow", 5, 5, {{"dir", "right"}}));
    Play play(map);
    const Actor *w = play.find(ActorType::kWanderer);
    if (!w)
        return test::fail("no wanderer");
    play.run(1 + 3 * 32 + 4 * 32);
    CHECK(w->x == middle(8) && w->y == foot(9) && w->dx == -1 && w->dy == 0);
    play.run(3 * 32 + 4 * 32);
    CHECK(w->x == middle(5) && w->y == foot(5) && w->dx == 1);

    map.objects.push_back(object("arrow", 7, 5, {{"dir", "stop"}}));
    Play stops(map);
    stops.run(500);
    const Actor *s = stops.find(ActorType::kWanderer);
    CHECK(s && s->x == middle(7) && s->y == foot(5));
}

// Walks the way given till a wanderer sends the player back, by its sound. @return Whether one did.
bool sentBack(World &world, const Controls &one, const Controls &two = {}) {
    world.takeSounds();
    for (int i = 0; i < 200; ++i) {
        world.tick(one, two);
        const std::vector<Sfx> sounds = world.takeSounds();
        if (std::find(sounds.begin(), sounds.end(), Sfx::kTeleport) != sounds.end())
            return true;
    }
    return false;
}

// Met, a wanderer with no level sends the player back: to the last entrance stood on, or where they came onto the
// map; and for a moment after, as when put on a map with wanderers, nothing meets them.
void testSendBack() {
    Level map = mapLevel();
    map.objects.push_back(object("wanderer", 9, 3, {{"speed", "0"}}));
    Play play(map);
    CHECK(play.p().safeTicks == kRespawnSafeTicks);
    play.run(kRespawnSafeTicks);
    CHECK(play.p().safeTicks == 0);
    CHECK(sentBack(play.world, press(&Controls::right)));
    CHECK(play.p().x == middle(3) && play.p().y == foot(3) && play.p().state == PlayerState::kMap);
    CHECK(play.p().safeTicks == kRespawnSafeTicks);
    // Out of reach meanwhile, the player walks through it.
    play.run(kRespawnSafeTicks - 1, press(&Controls::right));
    CHECK(play.p().x > middle(9));

    // Stood on an entrance on the way, it's there they go back to.
    map.objects.push_back(object("entrance", 6, 3, {{"level", "a.lvl"}}));
    Play entrance(map);
    entrance.run(kRespawnSafeTicks);
    CHECK(sentBack(entrance.world, press(&Controls::right)));
    CHECK(entrance.p().x == middle(6) && entrance.p().y == foot(3));

    // A map without wanderers puts the player on it as ever.
    Play none(mapLevel());
    CHECK(!none.world.wanderers() && none.p().safeTicks == 0);
}

// One with a level plays it, met, as an entrance does; once the level is done, it's gone. Tried in the editor, the
// player is left on it a moment out of its reach.
void testEncounter() {
    Level map = mapLevel();
    map.objects.push_back(object("wanderer", 6, 3, {{"speed", "0"}, {"level", "a.lvl"}}));
    Play play(map);
    play.run(kRespawnSafeTicks);
    play.run(40, press(&Controls::right));
    CHECK(play.world.outcome() == Outcome::kEnter && play.world.enterLevel() == "a.lvl");
    play.world.cancelEnter();
    CHECK(play.world.outcome() == Outcome::kPlaying && play.p().safeTicks == kRespawnSafeTicks);
    play.run(10);
    CHECK(play.world.outcome() == Outcome::kPlaying);

    Play done(map, {"a.lvl"});
    CHECK(!done.world.wanderers() && !done.find(ActorType::kWanderer));
    CHECK(done.p().safeTicks == 0);
}

// Taken by a map's teleporter, the player lands out of reach a moment, as wherever else they're put, even with a
// wanderer standing on the target; on a map without wanderers, as ever.
void testTeleportSafe() {
    Level map = mapLevel();
    map.objects.push_back(object("teleport", 3, 3, {{"id", "a"}, {"target", "b"}}));
    map.objects.push_back(object("teleport", 20, 3, {{"id", "b"}}));
    map.objects.push_back(object("wanderer", 20, 3, {{"speed", "0"}}));
    Play play(map);
    play.run(kRespawnSafeTicks);
    CHECK(play.p().safeTicks == 0);
    play.run(1, press(&Controls::jump));
    CHECK(play.p().x == middle(20) && play.p().y == foot(3));
    CHECK(play.p().safeTicks == kRespawnSafeTicks);
    play.run(10);
    CHECK(play.p().x == middle(20) && play.p().y == foot(3));

    Level plain = mapLevel();
    plain.objects.push_back(object("teleport", 3, 3, {{"id", "a"}, {"target", "b"}}));
    plain.objects.push_back(object("teleport", 20, 3, {{"id", "b"}}));
    Play none(plain);
    none.run(1, press(&Controls::jump));
    CHECK(none.p().x == middle(20) && none.p().safeTicks == 0);
}

// A blocker is a wall to the player until it has what it needs, as a gate's needs are; beside it a jump shows its
// message, or bumps.
void testBlocker() {
    Level map = mapLevel();
    map.objects.push_back(object("blocker", 6, 3, {{"level", "a.lvl"}, {"text", "Not yet."}}));
    Play play(map);
    CHECK(!play.world.wanderers() && play.p().safeTicks == 0);
    play.run(60, press(&Controls::right));
    CHECK(play.p().x == 6 * kTileUnits - kMapHalfWidth && play.p().y == foot(3));
    play.world.tick(press(&Controls::jump));
    CHECK(play.world.takeMessage() == "Not yet.");
    // From above, it stops the feet at its top.
    Play down(map);
    down.world.placePlayer(middle(6), foot(0));
    down.run(60, press(&Controls::down));
    CHECK(down.p().y == 3 * kTileUnits && down.p().x == middle(6));
    down.world.tick(press(&Controls::jump));
    CHECK(down.world.takeMessage() == "Not yet.");
    // Without a message, a bump.
    map.objects.back().props.erase("text");
    Play quiet(map);
    quiet.run(60, press(&Controls::right));
    quiet.world.takeSounds();
    quiet.world.tick(press(&Controls::jump));
    const std::vector<Sfx> sounds = quiet.world.takeSounds();
    CHECK(quiet.world.takeMessage().empty() && sounds == std::vector<Sfx>{Sfx::kBump});

    // With what it needs, it's gone; one that needs nothing never goes.
    Play open(map, {"a.lvl"});
    open.run(60, press(&Controls::right));
    CHECK(!open.find(ActorType::kBlocker) && open.p().x > 7 * kTileUnits);
    Level never = mapLevel();
    never.objects.push_back(object("blocker", 6, 3));
    Play shut(never, {"a.lvl"});
    CHECK(shut.find(ActorType::kBlocker));
    // Put on one, the player walks out of it.
    Play on(map);
    on.world.placePlayer(middle(6), foot(3));
    on.run(30, press(&Controls::right));
    CHECK(on.p().x > 7 * kTileUnits);
}

// A two-player game walks the map as one, either player's controls steering it, and is met as one.
void testTwoPlayers() {
    Level map = mapLevel();
    map.objects.push_back(object("wanderer", 9, 3, {{"speed", "0"}}));
    Play play(map, {}, 2);
    CHECK(play.world.players() == 1);
    for (int i = 0; i < kRespawnSafeTicks; ++i)
        play.world.tick({}, {});
    CHECK(sentBack(play.world, {}, press(&Controls::right)));
    CHECK(play.p().x == middle(3) && play.p().safeTicks == kRespawnSafeTicks);
}

// Saved as a map's state, the wanderers are where they were, and play on the same; the same world played twice is
// the same tick for tick.
void testState() {
    Level map = mapLevel();
    map.objects.push_back(object("wanderer", 10, 5, {{"dir", "down"}, {"speed", "5"}}));
    map.objects.push_back(object("wanderer", 12, 2, {{"dir", "right"}, {"level", "a.lvl"}}));
    map.objects.push_back(object("arrow", 10, 12, {{"dir", "right"}}));
    map.objects.push_back(object("entrance", 4, 3, {{"level", "a.lvl"}}));
    Play play(map);
    play.run(77, press(&Controls::right));
    play.run(40, press(&Controls::down));
    const std::vector<std::string> saved = play.world.saveState();
    Play loaded(map);
    CHECK(loaded.world.loadState(saved));
    CHECK(loaded.world.saveState() == saved);
    Play again(map);
    again.run(77, press(&Controls::right));
    again.run(40, press(&Controls::down));
    CHECK(again.world.saveState() == saved);
    for (int i = 0; i < 300; ++i) {
        const Controls in = press(i % 90 < 45 ? &Controls::left : &Controls::up);
        play.world.tick(in);
        loaded.world.tick(in);
    }
    CHECK(loaded.world.saveState() == play.world.saveState());

    // In a saved game it's its own section, for a game saved on a map alone.
    Progress p;
    p.map = "map.lvl";
    p.mapState = saved;
    Progress back;
    CHECK(!parseProgress(writeProgress(p), back) && back.mapState == saved);
    CHECK(writeProgress(p).find("\n[map state]\n") != std::string::npos);
    p.level = "a.lvl";
    CHECK(writeProgress(p).find("[map state]") == std::string::npos);
    Progress none;
    none.map = "map.lvl";
    CHECK(writeProgress(none).find("[map state]") == std::string::npos);
}

std::vector<std::string> lines(const std::vector<Problem> &problems) {
    std::vector<std::string> out;
    for (const Problem &p : problems)
        out.push_back(p.line());
    return out;
}

bool has(const std::vector<std::string> &found, const std::string &line) {
    return std::find(found.begin(), found.end(), line) != found.end();
}

// What Check says: a blocker that needs nothing or what the game can't give, a wanderer's level not in the game,
// either in a level; and an arrow on a map, or the Arrive At of a level played from a wanderer alone, is no
// problem.
void testCheck() {
    Level map = mapLevel();
    map.objects.push_back(object("entrance", 5, 3, {{"level", "a.lvl"}}));
    map.objects.push_back(object("blocker", 7, 3));                            // 2: nothing
    map.objects.push_back(object("blocker", 8, 3, {{"ability", "swim"}}));     // 3: nothing gives it
    map.objects.push_back(object("blocker", 9, 3, {{"needs", "lost-way"}}));   // 4: no exit marks it
    map.objects.push_back(object("blocker", 10, 3, {{"levels_done", "1"}}));   // 5: fine
    map.objects.push_back(object("wanderer", 11, 3, {{"level", "gone.lvl"}})); // 6: no such level
    map.objects.push_back(object("wanderer", 12, 3, {{"level", "a.lvl"}}));    // 7: fine
    map.objects.push_back(object("arrow", 13, 3, {{"dir", "down"}}));          // 8: fine
    map.objects.push_back(object("wanderer", 14, 3, {{"level", "b.lvl"}}));    // 9: fine
    map.objects.push_back(object("teleport", 15, 3, {{"id", "home"}}));        // 10: where b.lvl's exit puts one
    Level a;
    a.create(10, 5);
    a.final = true;
    a.objects.push_back(object("start", 1, 1));
    a.objects.push_back({"exit", 3, 0, 1, 2, {}});
    a.objects.push_back(object("wanderer", 5, 1));
    // Played from the wanderer alone, its exit's Arrive At is on the wanderer's map.
    Level b;
    b.create(10, 5);
    b.objects.push_back(object("start", 1, 1));
    b.objects.push_back({"exit", 3, 0, 1, 2, {{"arrive", "home"}}});
    Project project;
    project.start = "world.lvl";
    project.abilities = kAbilityPogo | kAbilityShoot;
    const std::set<std::string> files = {"levels/world.lvl", "levels/a.lvl", "levels/b.lvl"};
    const std::vector<std::string> found =
        lines(checkGame(project, {{"world.lvl", map}, {"a.lvl", a}, {"b.lvl", b}},
                        [&](const std::string &file) { return files.count(file) > 0; }));
    CHECK(has(found, "world.lvl: The Blocker at 7,3 needs nothing to leave, so it never does"));
    CHECK(has(found, "world.lvl: The Blocker at 8,3 needs the ability swim, which the game doesn't start with and no "
                     "Power-Up gives, so it never leaves"));
    CHECK(has(found, "world.lvl: The Blocker at 9,3 needs lost-way, which no Exit Door marks done"));
    CHECK(has(found, "world.lvl: The Wanderer at 11,3's level gone.lvl isn't in the game"));
    CHECK(has(found, "a.lvl: A Wanderer does nothing in a level at 5,1"));
    CHECK(std::none_of(found.begin(), found.end(),
                       [](const std::string &l) { return l.find("arrives at") != std::string::npos; }));
    CHECK(found.size() == 5);
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.wanderers",
           {
               {"walk", [](const std::filesystem::path &) { testWalk(); }},
               {"arrows", [](const std::filesystem::path &) { testArrows(); }},
               {"send back", [](const std::filesystem::path &) { testSendBack(); }},
               {"encounter", [](const std::filesystem::path &) { testEncounter(); }},
               {"teleport safe", [](const std::filesystem::path &) { testTeleportSafe(); }},
               {"blocker", [](const std::filesystem::path &) { testBlocker(); }},
               {"two players", [](const std::filesystem::path &) { testTwoPlayers(); }},
               {"state", [](const std::filesystem::path &) { testState(); }},
               {"check", [](const std::filesystem::path &) { testCheck(); }},
           });
