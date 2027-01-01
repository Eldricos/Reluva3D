// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Demos: their files read back as written and refused damaged, and a map's play recorded and played back to
// the same world, byte for byte, through cheats and restarts after death, of one player or several, from the
// map's start or from part way through it.

#include "common/random.h"
#include "common/serializer.h"
#include "common/stream.h"
#include "engines/strata/app/recording.h"
#include "engines/strata/app/saves.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/starter/demo.h"
#include "tests/support/test.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

std::vector<uint8_t> bytesOf(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void writeBytes(const std::filesystem::path &file, const std::vector<uint8_t> &bytes) {
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

// Everything the world keeps, as a save has it: two worlds alike are alike in every byte of it.
std::vector<uint8_t> stateOf(World &world) {
    MemoryWriteStream out;
    Serializer s(nullptr, &out);
    world.sync(s);
    return out.data();
}

bool sameBits(float a, float b) {
    return std::memcmp(&a, &b, sizeof a) == 0;
}

// A project on disk to record in, the demo's or one room, with its content loaded as the game loads it.
struct Recorded {
    Palette palette;
    TextureSet textures{palette};
    ThingCatalog things;
    Project project;
    std::unique_ptr<Level> level;
    std::unique_ptr<World> world;

    Recorded(const std::filesystem::path &dir, bool empty) {
        CHECK(!writeStarterProject(dir, empty));
        CHECK(!Project::load(dir, project));
    }

    RecordingRun run() { return RecordingRun(project, textures, things, level, world); }
};

RecordingHeader headerFor(const Recorded &r, const std::string &map) {
    RecordingHeader h;
    h.project = r.project.title;
    h.map = map;
    h.skill = kHardened;
    h.seed = 0x1234567;
    return h;
}

// A tick of play that goes about a map: walking, turning, firing, using and changing weapons by turns.
TickInput wander(Rng &rng, int t) {
    TickInput in;
    in.forward = float(random::below(rng, 3)) - 0.5f;
    in.strafe = (t / 90) % 3 == 0 ? 0.5f : 0.0f;
    in.turn = random::between(rng, -0.05f, 0.05f);
    in.look = t % 200 < 3 ? 0.01f : 0.0f;
    in.run = t % 400 < 200;
    in.fire = random::below(rng, 6) == 0;
    in.use = t % 50 == 0;
    in.jump = t % 333 == 0;
    in.weapon = t % 240 == 0 ? (t / 240) % kWeapons : -1;
    in.cycle = t % 500 == 250 ? 1 : 0;
    in.centre = t % 300 == 299;
    return in;
}

// A recording's file holds its every field and every bit of its floats; one changed in any way that can't be
// read, cut short, made longer, of another kind or a newer version, isn't read.
void testFiles(const std::filesystem::path &tmp) {
    Recording r;
    r.header.project = "Outpost";
    r.header.map = "e1m1";
    r.header.content = 0xdeadbeef;
    r.header.skill = kRelentless;
    r.header.seed = 77;
    r.header.inventory.health = 37;
    r.header.inventory.weapons[size_t(kLauncher)] = true;
    r.header.inventory.weapon = kLauncher;
    r.header.inventory.pack = {{"field_kit", 3}, {"shield_charge", 1}};
    r.header.autoaim = false;
    for (const float f : {0.0f, -0.0f, 1e-40f, 0.1f, -1.0f, std::numeric_limits<float>::infinity()}) {
        RecordedTick t;
        t.input.forward = f;
        t.input.strafe = -f;
        t.input.turn = f / 3;
        t.input.look = 0.001f;
        t.input.run = true;
        t.input.centre = f < 0;
        t.input.weapon = kRifle;
        t.input.cycle = -1;
        t.input.useItem = f > 0;
        t.input.itemCycle = f > 0 ? 1 : f < 0 ? -1 : 0;
        t.input.crouch = f > 0;
        t.cheats = cheat::kGod | cheat::kKillAll;
        r.ticks.push_back(t);
    }
    const auto file = tmp / "a" / "one.sdem";
    CHECK(!writeRecording(file, r));
    Recording back;
    CHECK(!readRecording(file, back));
    CHECK(back.header.project == "Outpost" && back.header.map == "e1m1" && back.header.content == 0xdeadbeef);
    CHECK(back.header.skill == kRelentless && back.header.seed == 77 && !back.header.autoaim);
    CHECK(back.header.inventory.health == 37 && back.header.inventory.weapon == kLauncher);
    CHECK(back.header.inventory.pack == r.header.inventory.pack);
    CHECK(back.ticks.size() == r.ticks.size());
    for (size_t i = 0; i < r.ticks.size() && i < back.ticks.size(); ++i) {
        const TickInput &a = r.ticks[i].input;
        const TickInput &b = back.ticks[i].input;
        CHECK(sameBits(a.forward, b.forward) && sameBits(a.strafe, b.strafe) && sameBits(a.turn, b.turn) &&
              sameBits(a.look, b.look));
        CHECK(b.run && !b.fire && b.centre == a.centre && b.weapon == kRifle && b.cycle == -1);
        CHECK(b.useItem == a.useItem && b.itemCycle == a.itemCycle && b.crouch == a.crouch);
        CHECK(back.ticks[i].cheats == (cheat::kGod | cheat::kKillAll));
    }

    const std::vector<uint8_t> bytes = bytesOf(file);
    const auto refused = [&](const std::vector<uint8_t> &b) {
        writeBytes(tmp / "bad.sdem", b);
        Recording out;
        return bool(readRecording(tmp / "bad.sdem", out));
    };
    for (size_t n = 0; n < bytes.size(); ++n)
        if (!refused({bytes.begin(), bytes.begin() + std::ptrdiff_t(n)}))
            test::fail("a recording cut to " + std::to_string(n) + " bytes was read");
    std::vector<uint8_t> b = bytes;
    b.push_back(0);
    CHECK(refused(b));
    b = bytes;
    b[0] = 'X';
    CHECK(refused(b));
    b = bytes;
    b[8] = 5;
    CHECK(refused(b));
    b = bytes;
    b[8] = 0;
    CHECK(refused(b));
    // The last tick's weapon, then its cycle, its cheats and its second byte of buttons, out of range.
    for (const size_t from : {4u, 3u, 2u, 1u}) {
        b = bytes;
        b[b.size() - from] = 0x40;
        CHECK(refused(b));
    }
    // The last tick's buttons both the pack's next and the one before.
    b = bytes;
    b[b.size() - 5] = 0xc0;
    CHECK(refused(b));

    // Versions 3, from before several players, 2, from before crouching, and 1, from before the pack was kept,
    // still play: of one player, without crouching, and with no pack. 3 is 4 without the rules, names and start
    // before the ticks' count (21 bytes, for one player and no start); each tick of 2 is that of 3 without its
    // last byte.
    Recording packless = r;
    packless.header.inventory.pack.clear();
    for (RecordedTick &t : packless.ticks)
        t.input.crouch = false;
    CHECK(!writeRecording(tmp / "v4.sdem", packless));
    std::vector<uint8_t> v3 = bytesOf(tmp / "v4.sdem");
    const size_t added = v3.size() - packless.ticks.size() * 21 - 4 - 21;
    v3.erase(v3.begin() + std::ptrdiff_t(added), v3.begin() + std::ptrdiff_t(added + 21));
    v3[8] = 3;
    writeBytes(tmp / "v3.sdem", v3);
    Recording three;
    CHECK(!readRecording(tmp / "v3.sdem", three));
    CHECK(three.header.rules == GameRules() && three.header.others.empty() && three.header.start.empty());
    CHECK(three.ticks.size() == r.ticks.size() && three.ticks.back().input.crouch == false);
    const size_t ticks = v3.size() - packless.ticks.size() * 21;
    std::vector<uint8_t> v2(v3.begin(), v3.begin() + std::ptrdiff_t(ticks));
    for (size_t i = 0; i < packless.ticks.size(); ++i)
        v2.insert(v2.end(), v3.begin() + std::ptrdiff_t(ticks + i * 21),
                  v3.begin() + std::ptrdiff_t(ticks + i * 21 + 20));
    v2[8] = 2;
    writeBytes(tmp / "v2.sdem", v2);
    Recording two;
    CHECK(!readRecording(tmp / "v2.sdem", two));
    CHECK(two.ticks.size() == r.ticks.size() && two.ticks.back().input.weapon == r.ticks.back().input.weapon);
    std::vector<uint8_t> v1 = v2;
    // The pack's count goes just before the autoaim, the ticks' count and the ticks.
    const size_t pack = v1.size() - packless.ticks.size() * 20 - 4 - 1 - 4;
    v1.erase(v1.begin() + std::ptrdiff_t(pack), v1.begin() + std::ptrdiff_t(pack + 4));
    v1[8] = 1;
    writeBytes(tmp / "v1.sdem", v1);
    Recording old;
    CHECK(!readRecording(tmp / "v1.sdem", old));
    CHECK(old.header.inventory.pack.empty() && old.ticks.size() == r.ticks.size() && !old.header.autoaim);
    Recording out;
    CHECK(readRecording(tmp / "nowhere.sdem", out));
}

// Each demo map played a minute and a half by a wanderer that fires, uses and changes weapons, with cheats on
// the way, then played back from its file: the same world, byte for byte, the ticks all played; at the end,
// nothing more. From another seed, another world.
void testReplays(const std::filesystem::path &tmp) {
    Recorded r(tmp / "p", false);
    for (const std::string &map : r.project.maps()) {
        RecordingRun rec = r.run();
        CHECK(!rec.record(headerFor(r, map)));
        Rng rng;
        rng.state = 99;
        for (int t = 0; t < 90 * kTicRate; ++t) {
            uint8_t cheats = 0;
            if (t == 10)
                cheats = cheat::kGod;
            if (t == 2000)
                cheats = cheat::kGiveAll | cheat::kReveal;
            if (t == 4000)
                cheats = cheat::kKillAll | cheat::kGod;
            applyCheats(*r.world, cheats);
            rec.tick(wander(rng, t), cheats);
            if (r.world->exit() != Exit::kNone)
                break;
        }
        const std::vector<uint8_t> recorded = stateOf(*r.world);
        const size_t ticks = rec.at();
        const auto file = tmp / (map + ".sdem");
        CHECK(!writeRecording(file, rec.recording()));

        Recording back;
        CHECK(!readRecording(file, back));
        std::unique_ptr<Level> level;
        std::unique_ptr<World> world;
        RecordingRun play(r.project, r.textures, r.things, level, world);
        CHECK(!play.play(back));
        CHECK(play.playing());
        while (play.step()) {}
        CHECK(play.at() == ticks);
        CHECK(world && stateOf(*world) == recorded);
        CHECK(!play.step());
        // The same input from another seed goes its own way: the comparison sees it.
        back.header.seed ^= 1;
        CHECK(!play.play(back));
        while (play.step()) {}
        CHECK(stateOf(*world) != recorded);
    }
}

// A recording is of one map, so a travel to another floor ends it as an exit does: played back, it stops on the
// tick that travelled, the travel set off again.
void testTravelEnds(const std::filesystem::path &tmp) {
    Recorded r(tmp / "p", true);
    Level map;
    CHECK(!loadMap(r.project.mapFile("map01"), r.textures, map));
    // The player starts before the room's first wall, facing it: a travel to floor 2.
    Wall &w = map.walls[0];
    const Vec2 a = map.start(w);
    const Vec2 d = map.end(w) - a;
    const Vec2 mid = a + d * 0.5f;
    Vec2 at = mid + Vec2{-d.y, d.x} * (24 / length(d));
    if (map.sectorAt(at) == kNone)
        at = mid - Vec2{-d.y, d.x} * (24 / length(d));
    CHECK(map.sectorAt(at) != kNone);
    for (Thing &t : map.things)
        if (t.type == "player1") {
            t.pos = at;
            t.angle = degrees(angleOf(mid - at));
        }
    w.special = {Trigger::kUseRepeat, Action::kTravel};
    w.tag = 2;
    CHECK(!saveMap(r.project.mapFile("map01"), map, r.textures));

    RecordingRun rec = r.run();
    CHECK(!rec.record(headerFor(r, "map01")));
    TickInput use;
    use.use = true;
    for (int t = 0; t < 10 && r.world->exit() == Exit::kNone; ++t)
        rec.tick(t < 5 ? TickInput() : use, 0);
    CHECK(r.world->exit() == Exit::kTravel && r.world->travelTo() == 2);
    const size_t ticks = rec.at();
    std::unique_ptr<Level> level;
    std::unique_ptr<World> world;
    RecordingRun play(r.project, r.textures, r.things, level, world);
    CHECK(!play.play(rec.recording()));
    while (play.step()) {}
    CHECK(play.at() == ticks && world->exit() == Exit::kTravel);
}

// A player who dies, then presses use, starts the map again, as the game does: the recording goes on through it,
// the new start's draws differing from the first's, and plays back the same.
void testRestarts(const std::filesystem::path &tmp) {
    Recorded r(tmp / "p", true);
    {
        Level l;
        CHECK(!loadMap(r.project.mapFile("map01"), r.textures, l));
        for (Sector &s : l.sectors)
            s.damage = 1000;
        CHECK(!saveMap(r.project.mapFile("map01"), l, r.textures));
    }
    RecordingHeader h = headerFor(r, "map01");
    h.inventory.health = 5;
    RecordingRun rec = r.run();
    CHECK(!rec.record(h));
    for (int t = 0; t < 6 * kTicRate; ++t) {
        TickInput in;
        in.turn = 0.01f;
        in.use = t % 100 > 90;
        rec.tick(in, 0);
    }
    CHECK(rec.starts() >= 3);
    const std::vector<uint8_t> recorded = stateOf(*r.world);
    CHECK(recordingSeed(h.seed, 0) != recordingSeed(h.seed, 1) && recordingSeed(0, 0) != 0);

    std::unique_ptr<Level> level;
    std::unique_ptr<World> world;
    RecordingRun play(r.project, r.textures, r.things, level, world);
    CHECK(!play.play(rec.recording()));
    while (play.step()) {}
    CHECK(play.starts() == rec.starts());
    CHECK(stateOf(*world) == recorded);
}

// Co-op for three and a deathmatch for two, each player wandering their own way, one carrying more: the file
// keeps every player's inputs and what they started with, and plays back to the same world. One saying other
// than its players' number of names, of no players or of a game there isn't, or cut by a byte, isn't read.
void testSeveral(const std::filesystem::path &tmp) {
    Recorded r(tmp / "p", false);
    for (const GameRules rules : {GameRules{PlayMode::kCoop, 3}, GameRules{PlayMode::kDeathmatch, 2}}) {
        RecordingRun rec = r.run();
        RecordingHeader h = headerFor(r, "map01");
        h.rules = rules;
        h.others.resize(size_t(rules.players - 1));
        h.others.back().weapons[size_t(kLauncher)] = true;
        h.others.back().weapon = kLauncher;
        h.others.back().pack = {{"field_kit", 2}};
        CHECK(!rec.record(h));
        CHECK(r.world->players() == rules.players && r.world->inventory(rules.players - 1).weapon == kLauncher);
        std::vector<Rng> rngs(size_t(rules.players));
        for (size_t i = 0; i < rngs.size(); ++i)
            rngs[i].state = uint32_t(7 + i);
        for (int t = 0; t < 40 * kTicRate && r.world->exit() == Exit::kNone; ++t) {
            std::vector<TickInput> inputs;
            for (Rng &rng : rngs)
                inputs.push_back(wander(rng, t));
            rec.tick(inputs, 0);
        }
        const std::vector<uint8_t> recorded = stateOf(*r.world);
        const Vec2 last = r.world->player(rules.players - 1).pos;
        const auto file = tmp / "several.sdem";
        CHECK(!writeRecording(file, rec.recording()));
        Recording back;
        CHECK(!readRecording(file, back));
        CHECK(back.header.rules == rules && back.header.others.size() == size_t(rules.players - 1));
        CHECK(back.header.others.back().pack == h.others.back().pack && back.header.names.empty());
        CHECK(back.ticks.size() == rec.recording().ticks.size() && back.ticks[5].others.size() == h.others.size());
        CHECK(sameBits(back.ticks[5].others.back().turn, rec.recording().ticks[5].others.back().turn));
        std::unique_ptr<Level> level;
        std::unique_ptr<World> world;
        RecordingRun play(r.project, r.textures, r.things, level, world);
        CHECK(!play.play(back));
        while (play.step()) {}
        CHECK(world && stateOf(*world) == recorded && world->player(rules.players - 1).pos == last);

        const std::vector<uint8_t> bytes = bytesOf(file);
        const auto refused = [&](const Recording &bad) {
            CHECK(!writeRecording(tmp / "bad.sdem", bad));
            Recording out;
            return bool(readRecording(tmp / "bad.sdem", out));
        };
        Recording bad = back;
        bad.header.names = {"Ann"};
        CHECK(refused(bad));
        bad.header.names = std::vector<std::string>(size_t(rules.players), "Bo");
        CHECK(!refused(bad));
        bad = back;
        bad.header.rules.mode = PlayMode(3);
        CHECK(refused(bad));
        bad.header.rules = {PlayMode::kSingle, 2};
        CHECK(refused(bad));
        writeBytes(tmp / "cut.sdem", {bytes.begin(), bytes.end() - 1});
        Recording out;
        CHECK(readRecording(tmp / "cut.sdem", out));
    }
}

// A network game's recording starts from the world as it is, a map played a while: played back, it starts there,
// not at the map's start, and goes to the same world. A start made in a save version this doesn't read isn't read.
void testFromHere(const std::filesystem::path &tmp) {
    Recorded r(tmp / "p", false);
    r.level = std::make_unique<Level>();
    CHECK(!loadMap(r.project.mapFile("map01"), r.textures, *r.level));
    const GameRules rules{PlayMode::kCoop, 2};
    r.world = std::make_unique<World>(*r.level, r.things, r.textures, kHardened, rules,
                                      std::vector<Inventory>(2, Inventory()), 55);
    std::vector<Rng> rngs(2);
    rngs[0].state = 3;
    rngs[1].state = 4;
    const auto inputs = [&](int t) { return std::vector<TickInput>{wander(rngs[0], t), wander(rngs[1], t)}; };
    for (int t = 0; t < 10 * kTicRate; ++t)
        r.world->tick(inputs(t));
    const std::vector<uint8_t> atStart = stateOf(*r.world);
    const uint32_t startTime = r.world->time();
    RecordingRun rec = r.run();
    RecordingHeader h = headerFor(r, "map01");
    h.rules = rules;
    h.others.resize(1);
    h.names = {"Ann", "Bo"};
    rec.recordFromHere(h);
    CHECK(!rec.recording().header.start.empty() && rec.recording().header.startVersion == kSaveVersion);
    for (int t = 0; t < 20 * kTicRate; ++t)
        rec.tick(inputs(t), 0);
    const std::vector<uint8_t> recorded = stateOf(*r.world);
    const auto file = tmp / "here.sdem";
    CHECK(!writeRecording(file, rec.recording()));
    Recording back;
    CHECK(!readRecording(file, back));
    CHECK(back.header.start == rec.recording().header.start && back.header.names == h.names);
    std::unique_ptr<Level> level;
    std::unique_ptr<World> world;
    RecordingRun play(r.project, r.textures, r.things, level, world);
    CHECK(!play.play(back));
    CHECK(world && world->time() == startTime && stateOf(*world) == atStart);
    while (play.step()) {}
    CHECK(world && stateOf(*world) == recorded && play.at() == size_t(20 * kTicRate));

    Recording newer = back;
    newer.header.startVersion = kSaveVersion + 1;
    CHECK(!writeRecording(tmp / "newer.sdem", newer));
    Recording out;
    CHECK(readRecording(tmp / "newer.sdem", out));
}

// A recording made in another project, or of a map or things.ini changed since, isn't played, as it would go
// its own way; one of a map gone isn't either.
void testRefused(const std::filesystem::path &tmp) {
    Recorded r(tmp / "p", true);
    RecordingRun rec = r.run();
    CHECK(!rec.record(headerFor(r, "map01")));
    for (int t = 0; t < 30; ++t)
        rec.tick(TickInput(), 0);
    std::unique_ptr<Level> level;
    std::unique_ptr<World> world;
    RecordingRun play(r.project, r.textures, r.things, level, world);
    CHECK(!play.play(rec.recording()));

    Recording other = rec.recording();
    other.header.project = "Somewhere Else";
    CHECK(play.play(other));
    std::ofstream(r.project.dir / kThingsFile) << "[grunt]\nhealth=1\n";
    CHECK(play.play(rec.recording()));
    std::filesystem::remove(r.project.dir / kThingsFile);
    CHECK(!play.play(rec.recording()));
    std::ofstream(r.project.mapFile("map01"), std::ios::app) << "\n";
    CHECK(play.play(rec.recording()));
    std::filesystem::remove(r.project.mapFile("map01"));
    CHECK(play.play(rec.recording()));
}

static const test::Suite kSuite("strata.unit.recordings",
                                {
                                    {"files", [](const std::filesystem::path &tmp) { testFiles(tmp); }},
                                    {"replays", [](const std::filesystem::path &tmp) { testReplays(tmp); }},
                                    {"restarts", [](const std::filesystem::path &tmp) { testRestarts(tmp); }},
                                    {"travel ends", [](const std::filesystem::path &tmp) { testTravelEnds(tmp); }},
                                    {"refused", [](const std::filesystem::path &tmp) { testRefused(tmp); }},
                                    {"several", [](const std::filesystem::path &tmp) { testSeveral(tmp); }},
                                    {"from here", [](const std::filesystem::path &tmp) { testFromHere(tmp); }},
                                });

} // namespace
