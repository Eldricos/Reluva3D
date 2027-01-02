// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: the native game's skeleton (game/), its
// world made from a map made up here, and a mission made up in machine
// code (mission_dlls.h) run a cycle at a time against the native
// interface: the variables, timers, rules and scripts as Legacy.exe runs
// them (0x419380).

#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/game/flight.h"
#include "engines/stlegacy/game/game.h"
#include "engines/stlegacy/game/mission_host.h"
#include "engines/stlegacy/game/world.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/missions/interface_trace.h"

#include "common/events.h"
#include "common/maths.h"
#include "common/xml.h"
#include "emulation/x86/cpu.h"

#include "tests/engines/stlegacy/fixtures.h"
#include "tests/engines/stlegacy/mission_dlls.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stlegacy;
using namespace reluva::stlegacy::testing;

namespace {

void writeText(const std::filesystem::path &file, const std::string &s) {
    put(file, std::vector<uint8_t>(s.begin(), s.end()));
}

// An install with the made-up map's two definitions and the map as
// sol/made.sol, its mission named but not there.
std::filesystem::path makeGame(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeText(game / "odf" / "ships" / "ship.odf", "classLabel = \"Craft\"\r\nbaseName = \"none\"\r\n");
    writeText(game / "odf" / "stations" / "base.odf", "classLabel = \"starbase\"\r\n");
    const Map map = makeMap(3021, true);
    put(game / "sol" / "made.sol", map.out.data);
    return game;
}

// Answers nothing: every slot not the host's own is left unanswered.
struct NoGame : MissionGame {
    bool answer(MissionHost &, MissionCall &) override { return false; }
};

// Runs the code `write` assembles in the host's process, its interface's
// pointer kept where `si` says.
uint32_t run(MissionHost &host, const std::function<void(Code &, uint32_t si)> &write) {
    const uint32_t si = host.allocate(4);
    host.cpu().write32(si, host.scriptInterface());
    const uint32_t at = host.allocate(0x200);
    Code c(at);
    write(c, si);
    c.ret();
    std::memcpy(host.cpu().toWrite(at, uint32_t(c.bytes().size())), c.bytes().data(), c.bytes().size());
    uint32_t result = 0;
    CHECK(!host.callMission("the test's code", at, {}, result));
    return result;
}

// The map's objects made as the program makes them, by their definition's class.
void testWorld(const std::filesystem::path &tmp) {
    CHECK(objectClassNamed("CRAFT") == ObjectClass::kCraft && objectClassNamed("nebula_obj") == ObjectClass::kNebula);
    CHECK(objectClassNamed("weapon") == ObjectClass::kOther &&
          std::string(objectClassName(ObjectClass::kScrap)) == "scrap");
    const std::filesystem::path game = makeGame(tmp);
    GameFiles files;
    CHECK(!files.open(game));
    std::vector<uint8_t> bytes;
    SolMap map;
    CHECK(!files.read("sol/made.sol", bytes) && !readSol(bytes, map));
    World world;
    world.spawn(files, map);
    CHECK(world.objects().size() == 2);
    const GameObject *ship = world.findLabel("first");
    CHECK(ship && ship->type == ObjectClass::kCraft && ship->classLabel == "Craft" && ship->team == 1);
    // A map's id taken with its sign set (0x485b18).
    CHECK(ship && ship->id == int32_t(0x80000101u) && ship->mapIndex == 0 && ship->transform[0] == 1 &&
          ship->transform[9] == 0 && ship->secondTeam == 1);
    const GameObject *base = world.findLabel("second");
    CHECK(base && base->type == ObjectClass::kStarbase && base->odf == "base.odf" && base->team == 2);
    CHECK(!world.findLabel("First") && !world.findLabel(""));
    // A positive id is never an object's (0x485ec7).
    CHECK(!world.find(0x101) && !world.find(-5) && world.find(int32_t(0x80000102u)) == base);
    CHECK(world.classCounts() == (std::map<std::string, size_t>{{"craft", 1}, {"starbase", 1}}));

    // Without a definition, or a class, nothing is made.
    writeText(game / "odf" / "stations" / "base.odf", "classLabel = starbase\r\n");
    CHECK(!files.open(game));
    world.spawn(files, map);
    CHECK(world.objects().size() == 1 && world.skipped().noClass == 1 && world.skipped().noDefinition == 0);
    std::filesystem::remove(game / "odf" / "ships" / "ship.odf");
    CHECK(!files.open(game));
    world.spawn(files, map);
    CHECK(world.objects().empty() && world.skipped().noDefinition == 1 && world.skipped().noClass == 1);
}

// The table of ids, worked by hand: the low list taken in its slots'
// order, a slot claimed out of it, one given back at its head with its
// count one more, the count past 0x7fff back to 1, and the low list
// taken up to the high slots.
void testIds(const std::filesystem::path &) {
    IdTable t;
    CHECK(t.take() == int32_t(0x80008000u) && t.take() == int32_t(0x80008001u) && t.used() == 2);
    // A map's id: its count kept, its sign set; taken again, or in use, none.
    CHECK(t.claim(0x00010005) == int32_t(0x80010005u) && t.claim(int32_t(0x80000005u)) == 0);
    CHECK(t.claim(int32_t(0x80000001u)) == 0 && t.used() == 3);
    CHECK(t.take() == int32_t(0x80008002u) && t.take() == int32_t(0x80008003u) && t.take() == int32_t(0x80008004u));
    CHECK(t.take() == int32_t(0x80008006u));
    // Given back: the last first, each counted once more; an id not in
    // use, or another count's, changes nothing.
    t.give(int32_t(0x80008001u));
    t.give(int32_t(0x80010005u));
    t.give(int32_t(0x80010005u));
    t.give(int32_t(0x80000002u));
    CHECK(t.used() == 5);
    CHECK(t.take() == int32_t(0x80018005u) && t.take() == int32_t(0x80010001u) && t.take() == int32_t(0x80008007u));
    // A slot past the table's entries is none.
    CHECK(t.claim(0x4000) == 0);

    // Slot 0 given back 0x7ffe times more counts 0x7fff; once more, 1.
    IdTable wrap;
    int32_t id = wrap.take();
    for (int i = 0; i < 0x7ffe; ++i) {
        wrap.give(id);
        id = wrap.take();
    }
    CHECK(id == int32_t(0xbfff8000u));
    wrap.give(id);
    CHECK(wrap.take() == int32_t(0x80008000u));

    // The low list ends where the high slots begin.
    IdTable full;
    int32_t last = 0;
    for (uint32_t i = 0; i < IdTable::kHigh; ++i)
        last = full.take();
    CHECK(last == int32_t(0x80009fffu) && full.take() == 0 && full.used() == IdTable::kHigh);
    full.give(last);
    CHECK(full.take() == int32_t(0x80011fffu));
}

// The campaign's list names the first mission by its first element's file.
void testCampaign(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    std::filesystem::create_directories(game);
    GameFiles files;
    CHECK(!files.open(game));
    CHECK(!firstCampaignMission(files));
    writeText(game / "campaign" / "Legacy" / "Legacy.xml",
              "<Settings sequence=\"true\">\r\n <One date=\"1\"/>\r\n <Two file=\"two.sol\"/>\r\n"
              " <Three file=\"three.sol\"/>\r\n</Settings>\r\n");
    CHECK(!files.open(game));
    CHECK(firstCampaignMission(files) == std::optional<std::string>("two.sol"));
}

// The made-up mission played: its rule true from the start, its action
// run each pass while it stays true (the world's state is 1), the scripts
// it makes run a step a pass and dropped when done.
void testPlay(const std::filesystem::path &tmp) {
    const std::filesystem::path game = makeGame(tmp);
    MadeUp made;
    made.ruleGoes = true;
    made.find = "second";
    writeMission(game, "made", made);
    GameFiles files;
    CHECK(!files.open(game));
    Game g;
    std::vector<std::string> log;
    g.setLog([&](const std::string &line) { log.push_back(line); });
    CHECK(!g.open(files, "made.sol"));
    CHECK(g.world().objects().size() == 2 && g.player() && g.player()->label == "first");
    MissionHost *host = g.mission();
    CHECK(host);
    if (!host)
        return;
    const MissionHost::Counts &c = host->counts();
    CHECK(c.variables == 1 && c.rules == 2 && c.subscriptions == 3 && c.faults == 0);
    // ScriptInit's calls: +0x1d8, team 1's first craft, then the object
    // found by its label, answered by its id: the map's, its sign set.
    CHECK(c.unanswered.empty());
    CHECK(std::find(log.begin(), log.end(), "ScriptInterface +0x1d8(0x1, 0x0) = 0x80000101") != log.end());
    CHECK(std::find(log.begin(), log.end(), "ScriptInterface +0x344(\"second\") = 0x80000102") != log.end());
    const uint32_t myInt = host->variable("MY_INT");
    CHECK(myInt && host->value(myInt) == -1);
    // ALWAYS_EVALUATE, a dirty_int, from its making; and the game's 25
    // variables of the teams and the band, set to 0 as the program's are
    // by the first pass (0x4031c0), and the director's two.
    CHECK(host->changedCount() == 28);

    g.cycle();
    CHECK(c.conditions == 1 && c.actions == 1 && c.scripts == 1 && c.steps == 1 && c.stepsRun == 1);
    CHECK(host->rulesTrue() == 1 && host->scriptsRunning() == 1);
    g.cycle();
    CHECK(c.conditions == 2 && c.actions == 2 && c.scripts == 2 && c.stepsRun == 2 && c.scriptsDone == 1);

    // MY_INT set to 0: both its rules are evaluated, the first now false.
    host->set(myInt, 0);
    CHECK(host->changedCount() == 2);
    g.cycle();
    CHECK(c.conditions == 4 && c.actions == 2 && host->rulesTrue() == 0 && host->changedCount() == 1);
    CHECK(c.scriptsDone == 2 && host->scriptsRunning() == 0);
    CHECK(g.cycles() == 3 && g.time() > 0.0599f && g.time() < 0.0601f);

    // The same again, the same way: the calls' hash.
    Game again;
    CHECK(!again.open(files, "made.sol"));
    for (int i = 0; i < 2; ++i)
        again.cycle();
    if (MissionHost *h = again.mission())
        h->set(h->variable("MY_INT"), 0);
    again.cycle();
    CHECK(again.mission() && again.mission()->hash() == host->hash());
    again.cycle();
    CHECK(again.mission()->hash() != host->hash());
}

// A timer as the game's: started, ticked by each pass, run out to 1,
// which the same pass's walk of the changed variables makes 2, the next
// 0, and the one after takes off the list (0x41b3b0); stopped; and one
// started at under a thousandth, run out at once (0x41b460).
void testTimers(const std::filesystem::path &) {
    NoGame none;
    MissionHost host(none);
    // ALWAYS_EVALUATE, a dirty_int, is always changed.
    const size_t always = host.changedCount();
    CHECK(always == 1);
    const uint32_t kept = host.allocate(8);
    run(host, [&](Code &c, uint32_t si) {
        c.push(c.here() + 0x100); // a name nobody reads
        c.loadEcx(si);
        c.method(0x010);
        c.storeEax(kept);
        c.push(bits(0.05f));
        c.movEcxEax();
        c.method(0x024);
    });
    const uint32_t timer = host.cpu().read32(kept);
    CHECK(host.timersRunning() == 1 && host.value(timer) == 0 && host.timeLeft(timer) == 0.05f);
    host.pass(0.02f);
    host.pass(0.02f);
    CHECK(host.value(timer) == 0 && host.timeLeft(timer) > 0.0099f && host.timeLeft(timer) < 0.0101f);
    host.pass(0.02f);
    CHECK(host.counts().timersExpired == 1 && host.timersRunning() == 0 && host.timeLeft(timer) < 0);
    CHECK(host.value(timer) == 2 && host.changedCount() == always + 1);
    host.pass(0.02f);
    CHECK(host.value(timer) == 0 && host.changedCount() == always + 1);
    host.pass(0.02f);
    CHECK(host.changedCount() == always);

    run(host, [&](Code &c, uint32_t) {
        c.push(bits(10));
        c.loadEcx(kept);
        c.method(0x024);
        c.loadEcx(kept);
        c.method(0x028);
    });
    CHECK(host.timersRunning() == 0 && host.timeLeft(timer) == 0);
    run(host, [&](Code &c, uint32_t) {
        c.push(bits(0.0005f));
        c.loadEcx(kept);
        c.method(0x024);
    });
    CHECK(host.value(timer) == 1 && host.timersRunning() == 0 && host.changedCount() == always + 1);
}

// A string put in the host's process, for a call to take.
uint32_t textIn(MissionHost &host, const std::string &s) {
    const uint32_t at = host.allocate(uint32_t(s.size() + 1));
    std::memcpy(host.cpu().toWrite(at, uint32_t(s.size() + 1)), s.c_str(), s.size() + 1);
    return at;
}

// One call into the interface, its arguments pushed last first: what it
// returns in EAX.
uint32_t ask(MissionHost &host, uint32_t offset, const std::vector<uint32_t> &args) {
    return run(host, [&](Code &c, uint32_t si) {
        for (auto a = args.rbegin(); a != args.rend(); ++a)
            c.push(*a);
        c.loadEcx(si);
        c.method(offset);
    });
}

// The same of a method that returns on the x87 stack.
float askReal(MissionHost &host, uint32_t offset, const std::vector<uint32_t> &args) {
    const uint32_t out = host.allocate(4);
    run(host, [&](Code &c, uint32_t si) {
        for (auto a = args.rbegin(); a != args.rend(); ++a)
            c.push(*a);
        c.loadEcx(si);
        c.method(offset);
        c.fstp(out);
    });
    const uint32_t v = host.cpu().read32(out);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

// The made-up world the object queries ask of: two ships of team 1, 5
// apart, a starbase of team 2, and a rock of team 1 that isn't a craft.
constexpr uint32_t kA = 0x80000001u;
constexpr uint32_t kB = 0x80000002u;
constexpr uint32_t kBase = 0x80000003u;
constexpr uint32_t kRock = 0x80000004u;

bool near(float a, float b) {
    return std::fabs(a - b) <= 1e-4f;
}

bool near3(const std::array<float, 3> &a, float x, float y, float z) {
    return near(a[0], x) && near(a[1], y) && near(a[2], z);
}

std::filesystem::path makeObjectsGame(const std::filesystem::path &tmp) {
    const std::filesystem::path game = makeGame(tmp);
    writeText(game / "odf" / "other" / "rock.odf", "classLabel = \"scrap\"\r\n");
    const Map map = makeMap(3021, true,
                            {{"ship.odf", int32_t(kA), 1, "a", {0, 0, 0}},
                             {"ship.odf", int32_t(kB), 1, "b", {3, 4, 0}},
                             {"base.odf", int32_t(kBase), 2, "c", {0, 0, 12}},
                             {"rock.odf", int32_t(kRock), 1, "d", {1, 0, 0}}});
    put(game / "sol" / "made.sol", map.out.data);
    MadeUp made;
    made.find = "c";
    writeMission(game, "made", made);
    return game;
}

// The slots that ask of the objects' state and set it, against the
// made-up world: each as the program's method answers (native-game.md).
void testObjects(const std::filesystem::path &tmp) {
    const std::filesystem::path game = makeObjectsGame(tmp);
    GameFiles files;
    CHECK(!files.open(game));
    Game g;
    CHECK(!g.open(files, "made.sol"));
    MissionHost *host = g.mission();
    CHECK(host && g.world().objects().size() == 4);
    if (!host)
        return;
    MissionHost &h = *host;
    World &w = g.world();

    // +0x144: there, made and not dead; a positive id never is.
    CHECK(ask(h, 0x144, {kA}) == 1 && ask(h, 0x144, {kRock}) == 1);
    CHECK(ask(h, 0x144, {0x101}) == 0 && ask(h, 0x144, {0x80000009u}) == 0 && ask(h, 0x144, {0}) == 0);
    // +0x0c8: the team, 0 for none.
    CHECK(ask(h, 0x0c8, {kBase}) == 2 && ask(h, 0x0c8, {kA}) == 1 && ask(h, 0x0c8, {0x80000009u}) == 0);
    // +0x14c: left out of counts, or not a live craft; +0x150: not a
    // counted live craft of that team.
    CHECK(ask(h, 0x14c, {kA}) == 0 && ask(h, 0x14c, {kRock}) == 1 && ask(h, 0x14c, {0}) == 1);
    CHECK(ask(h, 0x150, {kA, 1}) == 0 && ask(h, 0x150, {kA, 2}) == 1 && ask(h, 0x150, {kRock, 1}) == 1);
    // +0x0f0: of a team and a definition, in any case, ".odf" added.
    CHECK(ask(h, 0x0f0, {1, textIn(h, "SHIP")}) == 2 && ask(h, 0x0f0, {1, textIn(h, "rock.odf")}) == 1);
    CHECK(ask(h, 0x0f0, {2, textIn(h, "ship")}) == 0 && ask(h, 0x0f0, {2, textIn(h, "base")}) == 1);
    // +0x108: within the radius of an object, its edge in.
    CHECK(ask(h, 0x108, {kA, bits(5.0f), 1, textIn(h, "ship")}) == 2);
    CHECK(ask(h, 0x108, {kA, bits(4.9f), 1, textIn(h, "ship")}) == 1);
    CHECK(ask(h, 0x108, {0x80000009u, bits(100.0f), 1, textIn(h, "ship")}) == 0);
    // +0x138: the distance between the objects the mission's variables hold.
    const uint32_t ids = h.allocate(12);
    h.cpu().write32(ids, kA);
    h.cpu().write32(ids + 4, kB);
    h.cpu().write32(ids + 8, kBase);
    CHECK(askReal(h, 0x138, {ids, ids + 4}) == 5.0f && askReal(h, 0x138, {ids + 8, ids}) == 12.0f);
    CHECK(askReal(h, 0x138, {ids, 0}) == 1e30f);
    // +0x350: where an object is, zeros when it isn't there.
    const uint32_t at = ask(h, 0x350, {kB});
    CHECK(at && h.cpu().read32(at) == bits(3.0f) && h.cpu().read32(at + 4) == bits(4.0f) &&
          h.cpu().read32(at + 8) == 0);
    const uint32_t none = ask(h, 0x350, {0x80000009u});
    CHECK(none && h.cpu().read32(none) == 0 && h.cpu().read32(none + 4) == 0);
    // +0x1d8: a team's crafts in the map's order; the rock isn't one.
    CHECK(ask(h, 0x1d8, {1, 0}) == kA && ask(h, 0x1d8, {1, 1}) == kB && ask(h, 0x1d8, {1, 2}) == 0);
    CHECK(ask(h, 0x1d8, {2, 0}) == kBase && ask(h, 0x1d8, {9, 0}) == 0 && ask(h, 0x1d8, {1, 0xffffffffu}) == 0);

    // The flags the missions set: a craft's only for a craft.
    CHECK(ask(h, 0x21c, {kA, 1}) == kA && w.find(int32_t(kA))->scripted);
    CHECK(ask(h, 0x21c, {kRock, 1}) == 0 && !w.find(int32_t(kRock))->scripted);
    ask(h, 0x3f4, {kA, 1});
    ask(h, 0x3f4, {kRock, 1});
    CHECK(w.find(int32_t(kA))->flag1b6 && !w.find(int32_t(kRock))->flag1b6);
    ask(h, 0x0b8, {kRock, 1});
    ask(h, 0x490, {kRock, 0});
    CHECK(w.find(int32_t(kRock))->noShadow && !w.find(int32_t(kRock))->shown && w.find(int32_t(kA))->shown);

    // A craft dead but not yet removed, as one destroyed is: no longer live.
    w.find(int32_t(kA))->dead = true;
    CHECK(ask(h, 0x144, {kA}) == 0 && ask(h, 0x0c8, {kA}) == 0 && askReal(h, 0x138, {ids, ids + 4}) == 1e30f);
    w.find(int32_t(kA))->dead = false;

    // +0x370: removed, and a craft dead too: gone from the queries, its
    // team's list keeping its place; a rock removed still counted, and
    // found by its label, until the cycle's world's part.
    ask(h, 0x370, {kB});
    ask(h, 0x370, {kRock});
    CHECK(ask(h, 0x144, {kB}) == 0 && ask(h, 0x1d8, {1, 1}) == 0 && ask(h, 0x0c8, {kB}) == 0);
    CHECK(askReal(h, 0x138, {ids, ids + 4}) == 1e30f);
    CHECK(ask(h, 0x0f0, {1, textIn(h, "ship")}) == 1 && ask(h, 0x0f0, {1, textIn(h, "rock")}) == 1);
    CHECK(ask(h, 0x144, {kRock}) == 0 && ask(h, 0x344, {textIn(h, "d")}) == kRock);

    // A scan of the base by the player's craft (a, team 1's first): made
    // once, asked of by +0x604 and +0x608 (who made it), not of a dead
    // object, and forgotten by +0x60c.
    CHECK(ask(h, 0x604, {kBase, 1}) == 0);
    CHECK(g.use(1, int32_t(kBase)) && !g.use(1, int32_t(kBase)) && !g.use(6, int32_t(kBase)));
    CHECK(!g.use(1, int32_t(0x80000009u)));
    CHECK(ask(h, 0x604, {kBase, 1}) == 1 && ask(h, 0x604, {kBase, 0}) == 0 && ask(h, 0x608, {kBase, 1}) == kA);
    w.find(int32_t(kBase))->dead = true;
    CHECK(ask(h, 0x604, {kBase, 1}) == 0 && ask(h, 0x608, {kBase, 1}) == 0);
    w.find(int32_t(kBase))->dead = false;
    ask(h, 0x60c, {kBase, 1});
    CHECK(ask(h, 0x604, {kBase, 1}) == 0 && ask(h, 0x608, {kBase, 1}) == 0 && g.use(1, int32_t(kBase)));
    // +0x660: the options' Tutorial.
    CHECK((ask(h, 0x660, {}) & 0xff) == 1);
    g.tutorial = false;
    CHECK((ask(h, 0x660, {}) & 0xff) == 0);
    // +0x094: the game's clock, moved on by each cycle.
    CHECK(askReal(h, 0x094, {}) == 0);
    g.cycle(0.25f);
    g.cycle(0.5f);
    CHECK(askReal(h, 0x094, {}) == 0.75f);
    // Gone by the first cycle's end: the rock no longer counted, nor found by its label.
    CHECK(ask(h, 0x0f0, {1, textIn(h, "rock")}) == 0 && ask(h, 0x344, {textIn(h, "d")}) == 0);
    CHECK(w.find(int32_t(kRock)) == nullptr && w.objects()[3].gone && w.teamCrafts(1).size() == 1);
    // The cineractive director's variables, neither by the second pass.
    CHECK(h.value(h.variable("isCineractiveDone")) == 0 && h.value(h.variable("isCineractiveCancel")) == 0);
    CHECK(h.value(h.variable("moons_team_3")) == 0 && h.value(h.variable("band_selected")) == 0);
    CHECK(h.counts().faults == 0);
}

// The interface's trace: the native game's, read back and compared with
// itself, then with one changed by a line.
void testTrace(const std::filesystem::path &tmp) {
    const std::filesystem::path game = makeObjectsGame(tmp);
    GameFiles files;
    CHECK(!files.open(game));
    std::string text;
    {
        Game g;
        g.setTrace([&](const std::string &line) { text += line + "\n"; });
        CHECK(!g.open(files, "made.sol"));
        for (int i = 0; i < 3; ++i)
            g.cycle(0.25f);
    }
    CHECK(text.find("object 0x80000002 team 1 craft 1 dead 0 removed 0 at 3 4 0\n") != std::string::npos);
    CHECK(text.find("object 0x80000004 team 1 craft 0 ") != std::string::npos);
    CHECK(text.find("variable +0x028 0x0\n") != std::string::npos);
    CHECK(text.find("+0x344(\"c\") = 0x80000003\n") != std::string::npos);
    CHECK(text.find("pass 3 0.25\n") != std::string::npos);
    const InterfaceTrace trace = readTrace(text);
    CHECK(trace.passes.size() == 3 && trace.objects.size() == 4 && !trace.calls.empty());
    const TraceComparison same = compareTraces(trace, trace);
    CHECK(same.compared == trace.calls.size() && same.matching == same.compared && !same.first.found);
    CHECK(same.passes == 3 && same.passesMatching == 3 && same.sameState == 4 && same.samePlace == 4);
    CHECK(same.sameVariables == same.hostedVariables && same.hostedVariables > 0);

    // Another answer, one object moved and one of another team.
    std::string other = text;
    const auto replace = [&other](const std::string &from, const std::string &to) {
        const size_t at = other.find(from);
        CHECK(at != std::string::npos);
        if (at != std::string::npos)
            other.replace(at, from.size(), to);
    };
    replace("+0x344(\"c\") = 0x80000003", "+0x344(\"c\") = 0x0");
    replace("removed 0 at 3 4 0", "removed 0 at 3 4 0.25");
    replace("removed 0 at 0 0 12", "removed 0 at 0 0 13");
    replace("object 0x80000003 team 2", "object 0x80000003 team 3");
    const TraceComparison c = compareTraces(readTrace(other), trace);
    CHECK(c.first.found && c.first.offset == 0x344 && c.first.pass == 0 && c.otherAnswer == 1);
    CHECK(c.matching == c.compared - 1 && c.samePlace == 2 && c.nearPlace == 3 && c.sameState == 3);
    CHECK(near(float(c.furthest), 1) && c.movedObjects == 0);

    // A craft the program has moved, counted with how near it is; a rock moved isn't.
    const std::string twice = "object 0x80000001 team 1 craft 1 dead 0 removed 0 at 0 0 0\n"
                              "object 0x80000004 team 1 craft 0 dead 0 removed 0 at 1 0 0\npass 1 0.5\n"
                              "object 0x80000001 team 1 craft 1 dead 0 removed 0 at 0 0 5\n"
                              "object 0x80000004 team 1 craft 0 dead 0 removed 0 at 2 0 0\npass 2 0.5\n";
    std::string ours = twice;
    ours.replace(ours.find("at 0 0 5"), 8, "at 0 0 5.25");
    const TraceComparison moved = compareTraces(readTrace(twice), readTrace(ours));
    CHECK(moved.bothObjects == 4 && moved.movedObjects == 1 && moved.movedNear == 1);
    CHECK(near(float(moved.movedFurthest), 0.25f));

    // A float answer within kTraceTolerance counted the same, one further not.
    InterfaceTrace a = readTrace("pass 1 0.5\n+0x138(1, 2) = 10.25\n+0x138(1, 2) = 4\n");
    const TraceComparison inside = compareTraces(a, readTrace("pass 1 0.5\n+0x138(1, 2) = 10.5\n+0x138(1, 2) = 4\n"));
    CHECK(inside.near == 1 && inside.matching == 1 && !inside.first.found && inside.passesMatching == 1);
    const TraceComparison outside =
        compareTraces(a, readTrace("pass 1 0.5\n+0x138(1, 2) = 10.875\n+0x138(1, 2) = 4\n"));
    CHECK(outside.near == 0 && outside.otherAnswer == 1 && outside.first.found);
    const TraceComparison ints =
        compareTraces(readTrace("pass 1 0.5\n+0x144(1) = 0x1\n"), readTrace("pass 1 0.5\n+0x144(1) = 0x0\n"));
    CHECK(ints.near == 0 && ints.otherAnswer == 1);

    // Spawns in turn: the same, then of another definition's case, 0.25
    // off, of another team, and at another pass.
    const auto spawns = [](const std::string &odf, const std::string &team, const std::string &at, bool later) {
        return std::string("pass 1 0.5\n") + (later ? "pass 2 0.5\n" : "") + "+0x358(\"" + odf +
               "\", 0x2, \"p\", 0x0, 0, 0, 0) = 0x80008013\nspawned 0x80008013 team " + team +
               " craft 1 dead 0 removed 0 at " + at + "\n" + (later ? "" : "pass 2 0.5\n");
    };
    const InterfaceTrace hosted = readTrace(spawns("ship", "2", "1 2 3", false));
    CHECK(hosted.spawns.size() == 1 && hosted.spawns[0].odf == "ship" && hosted.spawns[0].pass == 1);
    CHECK(hosted.spawns[0].id == int32_t(0x80008013u) && hosted.spawns[0].state == "team 2 craft 1 dead 0 removed 0");
    const TraceComparison sameSpawn = compareTraces(hosted, hosted);
    CHECK(sameSpawn.hostedSpawns == 1 && sameSpawn.nativeSpawns == 1 && sameSpawn.sameSpawns == 1);
    CHECK(sameSpawn.sameSpawnDefinitions == 1 && sameSpawn.nearSpawns == 1 && sameSpawn.spawnFurthest == 0);
    CHECK(sameSpawn.hostedSpawnHash == sameSpawn.nativeSpawnHash && sameSpawn.hostedSpawnHash != 0xcbf29ce484222325ull);
    const TraceComparison off = compareTraces(hosted, readTrace(spawns("Ship", "2", "1 2 3.25", false)));
    CHECK(off.sameSpawnDefinitions == 1 && off.nearSpawns == 1 && near(float(off.spawnFurthest), 0.25f));
    CHECK(off.hostedSpawnHash == off.nativeSpawnHash);
    const TraceComparison far = compareTraces(hosted, readTrace(spawns("ship", "2", "1 2 4", false)));
    CHECK(far.sameSpawnDefinitions == 1 && far.nearSpawns == 0 && near(float(far.spawnFurthest), 1));
    const TraceComparison base = compareTraces(hosted, readTrace(spawns("base", "2", "1 2 3", false)));
    CHECK(base.sameSpawns == 1 && base.sameSpawnDefinitions == 0 && base.hostedSpawnHash != base.nativeSpawnHash);
    const TraceComparison team = compareTraces(hosted, readTrace(spawns("ship", "3", "1 2 3", false)));
    CHECK(team.sameSpawns == 1 && team.sameSpawnDefinitions == 0);
    const TraceComparison late = compareTraces(hosted, readTrace(spawns("ship", "2", "1 2 3", true)));
    CHECK(late.nativeSpawns == 1 && late.sameSpawns == 0);

    // A trace's answers by pass and place among the slot's calls.
    const TraceAnswers answers =
        traceAnswers(readTrace("+0x4d4(0x1) = 0x0\npass 1 0.5\n+0x4a8(\"a\") = 0x7\n+0x4a8(\"b\") = 0x8\n"
                               "+0x144(0x1) = 0x1\n"),
                     {0x4a8, 0x4d4});
    uint32_t answer = 0;
    CHECK(answers.find(0, 0x4d4, 0, answer) && answer == 0 && answers.find(1, 0x4a8, 1, answer) && answer == 8);
    CHECK(!answers.find(1, 0x4a8, 2, answer) && !answers.find(1, 0x144, 0, answer) &&
          !answers.find(2, 0x4a8, 0, answer));
}

// A path's records as the map writes them (0x406790): its address, its
// name's length and bytes, its points, a vector each from 3002 or else
// one array, and its three values.
void addPath(Map &m, int version, const std::string &name, const std::vector<std::array<float, 3>> &points) {
    m.record(kSolRaw, Bytes().u32(0x1234));
    m.i(int32_t(name.size() + 1));
    Bytes text;
    text.raw(name).u8(0);
    m.record(kSolBytes, text);
    m.i(int32_t(points.size()));
    if (version >= 3002) {
        for (const std::array<float, 3> &p : points)
            m.vec(p[0], p[1], p[2]);
    } else {
        Bytes all;
        for (const std::array<float, 3> &p : points)
            all.floats({p[0], p[1], p[2]});
        m.record(kSolVector, all);
    }
    m.record(kSolRaw, Bytes().u32(7));
    m.f(0.5f);
    m.i(3);
}

// [AiPaths] after the mission's records: 64 bytes, an integer and the count.
void addPaths(Map &m, int version, int32_t count) {
    m.record(kSolRaw, Bytes().raw(std::string(64, '\0')));
    m.i(0).i(count);
    addPath(m, version, "way", {{0, 0, 4}, {3, 0, 8}});
    addPath(m, version, "spot", {{10, 0, 0}});
}

constexpr uint32_t kFlyer = 0x80000005u;
constexpr uint32_t kMoon = 0x80000006u;
constexpr uint32_t kPlanetLike = 0x80000007u;

// A made-up game for motion: makeObjectsGame's objects and a flyer, whose
// model's box is x 4 to 5, y 5 and z 6 to 7 (a triangle turned on its
// node), 50 long by its definition, with a warp drive as its second
// system; a starbase that keeps craft from warping near it; the map's
// paths "way" and "spot".
std::filesystem::path makeMotionGame(const std::filesystem::path &tmp) {
    const std::filesystem::path game = makeGame(tmp);
    writeText(game / "odf" / "other" / "rock.odf", "classLabel = \"scrap\"\r\n");
    writeText(game / "odf" / "other" / "moon.odf", "classLabel = \"planet\"\r\nrotationSpeed = 0.5\r\n");
    writeText(game / "odf" / "ships" / "flyer.odf",
              "classLabel = \"Craft\"\r\nbaseName = \"hull\"\r\nrealLength = 50\r\n"
              "PhysicsFile = \"flyer_physics.odf\"\r\nenginesLevel = 30\r\nenginesMinLevel = 10\r\n"
              "enginesMaxLevel = 50\r\nshieldPad = 2\r\nweapon1 = \"flyer_gun.odf\"\r\n"
              "weapon2 = \"flyer_warp.odf\"\r\n");
    writeText(game / "odf" / "other" / "flyer_gun.odf", "classLabel = \"beam\"\r\n");
    writeText(game / "odf" / "other" / "flyer_warp.odf", "classLabel = \"Warp\"\r\n");
    writeText(game / "odf" / "stations" / "base.odf",
              "classLabel = \"starbase\"\r\nwarpSuppressionRadiusMultiplier = 2\r\n");
    // Made-up figures: the loader's other spellings for the forward
    // acceleration and the turn rate (0x4c4000), and a bank angle in degrees.
    writeText(game / "odf" / "other" / "flyer_physics.odf",
              "maxShipSpeed = 8\r\nminShipSpeed = 4\r\nforwardAccel = 6\r\nmaxBackwardAccel = 12\r\n"
              "turnOmega = 2\r\nmaxPitchOmega = 1\r\nturnOmegaFractionAtRest = 0.5\r\n"
              "turnOmegaMaxSpeedFraction = 0.25\r\npitchOmegaFractionAtRest = 1\r\nturnAlpha = 4\r\n"
              "pitchAlpha = 3\r\nmaxBankAngle = 30\r\nminSpeedFractionForBank = 0.2\r\n"
              "maxSpeedFractionForBank = 0.6\r\nforwardControlDistance = 100\r\n");
    writeText(game / "odf" / "other" / "planet_like.odf", "classLabel = \"planet\"\r\nradius = 10\r\n");
    writeText(game / "config.cfg", "cfg_minEnginePower = 0.25\r\ncfg_WARP_SPEED_MODIFIER = 5\r\n");
    writeText(game / "input.map", "pitch_right {\r\n+ keyboard D\r\n- keyboard Control\r\n}\r\n"
                                  "throttle_up {\r\n+ keyboard Equal\r\n}\r\nother {\r\n+ keyboard X\r\n}\r\n");
    writeText(game / "Data" / "myconfig.cfg", "cfg_WARP_SPEED_MODIFIER = 3\r\n");
    // Made-up rules: an angle by arithmetic, one from the file included, the reverse chance left out.
    writeText(game / "RTS_CFG.h", "#include \"more_cfg.h\"\r\nfloat ANCHOR_PURSUIT_POINT_ANGLE = (3.0/4);\r\n"
                                  "float MAP_EDGE_BUFFER = 20.0;\r\n");
    writeText(game / "more_cfg.h", "float ANCHOR_PURSUIT_FORCE = 5.0;\r\n");
    Bytes model = makeModel(2.06f, 0);
    Bytes from;
    from.floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 4, 5, 6});
    Bytes to;
    to.floats({1, 0, 0, 0, 0, 1, 0, -1, 0, 4, 5, 6});
    const auto at = std::search(model.data.begin(), model.data.end(), from.data.begin(), from.data.end());
    CHECK(at != model.data.end());
    if (at != model.data.end())
        std::copy(to.data.begin(), to.data.end(), at);
    put(game / "M3D" / "hull.m3d", model.data);
    Map map = makeMap(3021, true,
                      {{"ship.odf", int32_t(kA), 1, "a", {0, 0, 0}},
                       {"ship.odf", int32_t(kB), 1, "b", {3, 4, 0}},
                       {"base.odf", int32_t(kBase), 2, "c", {0, 0, 12}},
                       {"rock.odf", int32_t(kRock), 1, "d", {1, 0, 0}},
                       {"flyer.odf", int32_t(kFlyer), 1, "e", {20, 0, 0}},
                       {"moon.odf", int32_t(kMoon), 1, "f", {0, 50, 0}},
                       {"planet_like.odf", int32_t(kPlanetLike), 2, "g", {0, 0, 60}}});
    addPaths(map, 3021, 2);
    put(game / "sol" / "made.sol", map.out.data);
    MadeUp made;
    made.find = "c";
    writeMission(game, "made", made);
    return game;
}

// The AI's paths read from a map, of each version's layout, and a map
// whose paths' records are cut short read without them.
void testPaths(const std::filesystem::path &) {
    for (const int version : {3021, 3000}) {
        Map m = makeMap(version, true);
        addPaths(m, version, 2);
        SolMap map;
        CHECK(!readSol(m.out.data, map) && map.pathsRead && map.paths.size() == 2);
        if (map.paths.size() != 2)
            continue;
        const SolPath &way = map.paths[0];
        CHECK(way.name == "way" && way.points.size() == 2 && way.points[1] == (std::array<float, 3>{3, 0, 8}));
        CHECK(way.field0 == 7 && way.field4 == 0.5f && way.field8 == 3 && map.paths[1].name == "spot");
        CHECK(map.pathRecords == size_t(version >= 3002 ? 20 : 19));
    }
    Map cut = makeMap(3021, true);
    addPaths(cut, 3021, 3);
    SolMap map;
    CHECK(!readSol(cut.out.data, map) && !map.pathsRead && map.paths.empty() && map.pathRecords == 0);
    CHECK(!readSol(makeMap(3021, false).out.data, map) && !map.pathsRead && map.paths.empty());
}

// A craft's facing and position, and a path flown to its end.
void testMotion(const std::filesystem::path &) {
    std::array<float, 12> t = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    faceAlong(t, {3, 0, 4});
    CHECK(near(t[0], 0.8f) && near(t[2], -0.6f) && near(t[4], 1) && near(t[6], 0.6f) && near(t[8], 0.8f));
    faceAlong(t, {0, 5, 0});
    CHECK(near(t[0], 1) && near(t[5], -1) && near(t[7], 1));
    faceAlong(t, {0, 0, 0});
    CHECK(near(t[7], 1));

    // Its position is its transform's, moved by its centre on its axes.
    GameObject o;
    o.type = ObjectClass::kCraft;
    o.transform = {1, 0, 0, 0, 1, 0, 0, 0, 1, 2, 0, 0};
    faceAlong(o.transform, {3, 0, 4});
    o.centre = {0, 1, -2};
    CHECK(near3(o.position(), 0.8f, 1, -1.6f));

    // Along a path: within the look ahead (6 for a radius of 1) of its
    // first point at once, so making for the second, planned straight
    // from where it is; then braking for it, the order done within a
    // fifth of its sphere, 0.2; given nothing then, it stops.
    World w;
    SolPath way;
    way.points = {{0, 0, 4}, {3, 0, 8}};
    const std::vector<SolPath> paths = {way};
    o = GameObject();
    o.type = ObjectClass::kCraft;
    o.radius = 1;
    o.flightDefinition.found = true;
    o.flightDefinition.maxShipSpeed = 4;
    o.flightDefinition.maxForwardAccel = 4;
    o.flightDefinition.maxBackwardAccel = 8;
    o.flightDefinition.maxTurnOmega = o.flightDefinition.maxPitchOmega = 2;
    o.flightDefinition.turnAtRest = o.flightDefinition.pitchAtRest = 1;
    o.flightDefinition.turnAlpha = o.flightDefinition.pitchAlpha = 8;
    o.flightDefinition.enginesLevel = 1; // over the highest, 0: its highest figures
    o.order.kind = CraftOrder::Kind::kPath;
    w.stepCraft(o, 0.05f, paths);
    CHECK(o.order.point == 1 && o.order.planned && o.order.leg.to == way.points[1]);
    CHECK(o.order.leg.from == (std::array<float, 3>{0, 0, 0}) && o.flight.velocity[2] > 0);
    for (int i = 0; i < 2000 && o.order.kind != CraftOrder::Kind::kNone; ++i)
        w.stepCraft(o, 0.05f, paths);
    CHECK(o.order.kind == CraftOrder::Kind::kNone && !o.flight.steering && o.flight.desiredSpeed == 1e9f);
    CHECK(maths::hypot(o.transform[9] - 3, o.transform[10], o.transform[11] - 8) < 0.21f);
    for (int i = 0; i < 100; ++i)
        w.stepCraft(o, 0.05f, paths);
    CHECK(o.flight.velocity == (std::array<float, 3>{0, 0, 0}) && o.flight.omega == (std::array<float, 3>{0, 0, 0}));

    // Given nothing, at full performance (health 2), nose 0.3 down,
    // going 2 with 10 to slow by, for 0.1: its pitch's rate goes for
    // -0.3 at its alpha, 2, reaching -0.2 and turning it 0.01 up; level
    // about its forward, it stays so; it slows to 1.
    GameObject idle;
    idle.type = ObjectClass::kCraft;
    idle.flightDefinition = o.flightDefinition;
    idle.flightDefinition.pitchAlpha = 2;
    idle.flightDefinition.turnAlpha = 4;
    idle.flightDefinition.bankAlpha = 3;
    idle.flight.engines.health = 2;
    idle.flight.engines.acceleration = 10;
    const float c3 = maths::cos(0.3f);
    const float s3 = maths::sin(0.3f);
    idle.transform = {1, 0, 0, 0, c3, s3, 0, -s3, c3, 0, 0, 0};
    idle.flight.velocity = {0, -2 * s3, 2 * c3};
    w.stepCraft(idle, 0.1f, paths);
    CHECK(near(idle.flight.omega[0], -0.2f) && idle.flight.omega[1] == 0 && idle.flight.omega[2] == 0);
    CHECK(near(maths::asin(-idle.transform[7]), 0.29f) && near(idle.transform[1], 0));
    CHECK(near(maths::hypot(idle.flight.velocity[0], idle.flight.velocity[1], idle.flight.velocity[2]), 1));
    // Rolled 0.2 to the right instead and turning at 1: its roll's rate
    // goes for -0.2 at its alpha, 3, there by 0.1; its turn's slows by
    // its alpha, 4, as it stands, to 0.6.
    idle.transform = {maths::cos(0.2f), maths::sin(0.2f), 0, -maths::sin(0.2f), maths::cos(0.2f), 0, 0, 0, 1, 0, 0, 0};
    idle.flight.omega = {0, 1, 0};
    w.stepCraft(idle, 0.1f, paths);
    CHECK(near(idle.flight.omega[2], -0.2f) && near(idle.flight.omega[1], 0.6f) && near(idle.flight.omega[0], 0));
}

// The engines' figures and the program's approach (0x4be7f0), against
// values worked out by hand.
void testApproach(const std::filesystem::path &) {
    Approach a;
    a.goal = 10;
    a.acceleration = a.deceleration = 2;
    a.top = 100;
    a.slow = a.near = 0.001f;
    float x = 0;
    float v = 0;
    // A second at 2 from rest; then to the halfway mark, 5, at the root of
    // 20 and slowing to stop at 10: 0.22 short of it 4 seconds in.
    CHECK(approach(x, v, a, 1) == 2 && near(x, 1) && near(v, 2));
    CHECK(approach(x, v, a, 3) == -2 && near(x, 9.77709f) && near(v, 0.944272f));
    // Kept at the top, slowed down to it, still at the goal, and the other way.
    x = 0;
    v = 5;
    a.top = 5;
    a.goal = 100;
    CHECK(approach(x, v, a, 2) == 0 && near(x, 10) && near(v, 5));
    x = 0;
    v = 8;
    CHECK(approach(x, v, a, 1) == -2 && near(x, 7) && near(v, 6));
    // Slowed at its own rate: 0.75 s at 4 to 5, then 0.25 at it.
    x = 0;
    v = 8;
    a.deceleration = 4;
    CHECK(approach(x, v, a, 1) == 0 && near(x, 6.125f) && near(v, 5));
    // At 3, 1 short, braking at 6 a second²: speeding up for 0.04 s, then
    // braking to stop there (0.5629 on at 2.2893 after 0.2 s).
    x = 0;
    v = 3;
    a.goal = 1;
    a.deceleration = 6;
    a.top = 100;
    CHECK(approach(x, v, a, 0.2f) == -6 && near(x, 0.562894f) && near(v, 2.289284f));
    x = 0;
    v = 3;
    CHECK(approach(x, v, a, 1) == 0 && near(x, 0.99963f) && v == 0); // stopped, short by the slack the stop allows
    a.deceleration = 2;
    a.top = 5;
    x = 10;
    v = 0;
    a.goal = 10;
    CHECK(approach(x, v, a, 1) == 0 && x == 10 && v == 0);
    x = 0;
    a.goal = -10;
    a.top = 100;
    CHECK(approach(x, v, a, 1) == -2 && near(x, -1) && near(v, -2));

    // Speeds 4 to 8 at engine levels 10 to 50: 6 at 30. As the program
    // has them, a third of the power and full health: 6 x 0.70833 x 0.83333.
    FlightDefinition d;
    d.minShipSpeed = 4;
    d.maxShipSpeed = 8;
    d.enginesLevel = 30;
    d.enginesMinLevel = 10;
    d.enginesMaxLevel = 50;
    Engines e;
    CHECK(near(engineTopSpeed(d, EngineSettings(), e, 10000), 3.541667f));
    EngineSettings full;
    full.minSystemPerformance = 1;
    full.performanceSlope = 0;
    full.minPower = 1;
    CHECK(near(engineTopSpeed(d, full, e, 10000), 6) && near(engineTopSpeed(d, full, e, 5), 5));
    e.throttle = 2; // at warp, twice again
    CHECK(near(engineTopSpeed(d, full, e, 10000), 24));
    e.throttle = 1;
    e.topSpeed = 7; // the mission's
    CHECK(near(engineTopSpeed(d, full, e, 5), 7));
    d.enginesLevel = 5; // under the lowest level, the lowest figure
    e.topSpeed = -1;
    CHECK(near(engineTopSpeed(d, full, e, 10000), 4));
}

// The steering's point and look ahead, and a turn, a climb and a curve
// flown, worked out by hand with made-up figures.
void testFlight(const std::filesystem::path &) {
    FlightState f;
    f.velocity = {3, 4, 0};
    CHECK(near(lookAhead(f, 2), 12) && near(lookAhead(f, 1), 10));
    const PathLeg leg = {{0, 0, 0}, {0, 0, 10}};
    CHECK(near3(pointAhead(leg, {1, 0, 3}, 4), 0, 0, 7) && near3(pointAhead(leg, {1, 0, 3}, 20), 0, 0, 10));
    CHECK(near3(pointAhead(leg, {0, 0, -5}, 4), 0, 0, 4));

    // Full power and health: the figures are the definition's, at engine
    // levels 10 to 50 and 30 halfway between.
    EngineSettings s;
    s.minSystemPerformance = 1;
    s.performanceSlope = 0;
    s.minPower = 1;
    FlightDefinition d;
    d.found = true;
    d.minShipSpeed = 4;
    d.maxShipSpeed = 8;    // 6
    d.maxForwardAccel = 6; // 3
    d.maxBackwardAccel = 12;
    d.maxTurnOmega = 2; // 1, half of it at rest
    d.turnAtRest = 0.5f;
    d.turnSlope = 0.5f / std::sqrt(0.25f + 1e-6f);
    d.maxPitchOmega = 1; // 0.5, all of it at rest
    d.pitchAtRest = 1;
    d.turnAlpha = 4;
    d.pitchAlpha = 3;
    d.forwardControlDistance = 100;
    d.enginesLevel = 30;
    d.enginesMinLevel = 10;
    d.enginesMaxLevel = 50;
    const std::array<float, 12> start = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};

    // Not following a point, it turns straight for it: a quarter turn
    // right at 4 a second², no faster than 0.5 at rest.
    std::array<float, 12> t = start;
    f = FlightState();
    f.steer = {100, 0, 0};
    f.steering = true;
    f.desiredSpeed = 10000;
    fly(t, f, d, s, 0.1f);
    CHECK(near(f.omega[1], 0.4f) && near(t[6], 0.0199987f) && near(t[8], 0.9998f) && near(f.omega[0], 0));
    t = start;
    f.omega = {0, 0, 0};
    fly(t, f, d, s, 0.5f); // 0.125 s to 0.5, then 0.375 at it
    CHECK(near(f.omega[1], 0.5f) && near(t[6], maths::sin(0.21875f)));
    // At a quarter of its top speed the rate's share is 0.5 and the root
    // of a quarter over that of 0.25: all of it. Not making for a goal it
    // is set to keep no speed: for the time 1.5 takes at the acceleration,
    // 0.5, it slows at the deceleration, 6, overshooting to -1.5 and back
    // where it began (0x4bea00).
    t = start;
    f.omega = {0, 0, 0};
    f.velocity = {0, 0, 1.5f};
    fly(t, f, d, s, 0.5f);
    CHECK(near(f.omega[1], 1) && near(t[6], maths::sin(0.375f)) && near(t[11], 0) && near(f.velocity[2], -1.5f));
    // A climb: nose up an eighth of a turn, at 3 a second², up to 0.5.
    t = start;
    f = FlightState();
    f.steer = {0, 100, 100};
    f.steering = true;
    f.desiredSpeed = 10000;
    fly(t, f, d, s, 0.1f);
    CHECK(near(f.omega[0], -0.3f) && near(f.omega[1], 0) && near(t[7], 0.0149994f) && near(t[8], 0.9998875f));
    CHECK(near(t[5], -0.0149994f));

    // Following a point 10 right and 100 ahead: a curve of 34 over 100.5²
    // (0.0033663) bending right, turned into at 4 a second² up to its
    // rate for half the way at 1.1 times (0.18607), towards 0.275 of the
    // curve over the way (0.093036): 0.014279 turned; and 3 a second² from
    // rest, under 6 and the 55.27 that rate follows the curve at.
    t = start;
    f = FlightState();
    steerFor(f, {0, 0, 0}, {10, 0, 100}, {0, 0, 1000});
    f.desiredSpeed = 10000;
    CHECK(f.mode == 1 && f.steering && near(f.goalDistance, 1000) && near3(f.endDirection, 10, 0, 100));
    fly(t, f, d, s, 0.1f);
    CHECK(near(f.omega[1], 0.186072f) && near(t[6], 0.0142789f) && near(t[8], 0.999898f));
    CHECK(near(t[11], 0.015f) && near3(f.velocity, 0, 0, 0.3f) && near(f.omega[0], 0));
    // 0.6 s of it: turned the 0.093036, braking to stop there.
    t = start;
    f.omega = {0, 0, 0};
    f.velocity = {0, 0, 0};
    fly(t, f, d, s, 0.6f);
    CHECK(near(t[6], 0.0929018f) && near(t[8], 0.995675f) && f.omega[1] == 0);
    // Slowing to stop at its goal: 2 away, within 100 brought to 2 x
    // (0.9 x 2 / 100 + 0.1), 0.236; at 3 and 6 a second² it takes 0.75 to
    // stop, so it brakes now.
    t = start;
    f.omega = {0, 0, 0};
    f.velocity = {0, 0, 3};
    f.steer = {0, 0, 50};
    f.endDirection = f.steer;
    f.goalDistance = 2;
    fly(t, f, d, s, 0.1f);
    CHECK(near(f.goalDistance, 0.236f) && near(f.velocity[2], 2.4f) && near(t[11], 0.27f));

    // Flown by keys at half the throttle: keeping 3, half its top, it
    // gets there at 3 a second² from rest, at 1.5 by half a second.
    t = start;
    f = FlightState();
    DirectControl c;
    c.throttle = 0.5f;
    flyDirect(t, f, c, d, s, 0.5f);
    CHECK(f.mode == 0 && !f.steering && near(f.keepSpeed, 3) && near(f.velocity[2], 1.5f) && near(t[11], 0.375f));
    // Turned right, it steers for a point as far right as ahead.
    c.turn = 1;
    flyDirect(t, f, c, d, s, 0.1f);
    CHECK(f.steering && near3(f.steer, 1000, 0, 1000) && f.omega[1] > 0);
    // Steering for a point after clears the speed it kept.
    steerFor(f, {0, 0, 0}, {0, 0, 10}, {0, 0, 10});
    CHECK(f.keepSpeed == 0);
}

// The orbit's two stages, worked by hand: further off, the point on it
// towards the craft; on it, 10 towards a point an eighth of a turn on
// from the craft, seen level, kept 100 within the map, and never further
// up when above the map.
void testOrbit(const std::filesystem::path &) {
    Orbit orbit;
    orbit.radius = 100;
    CHECK(near3(orbitApproach(orbit, {300, 0, 400}), 60, 0, 80));
    CHECK(near3(orbitApproach(orbit, {0, 0, 0}), 0, 0, 0));
    const std::array<float, 3> low = {-10000, -10000, -10000};
    const std::array<float, 3> high = {10000, 10000, 10000};
    auto close = [](const std::array<float, 3> &a, float x, float y, float z) {
        return std::fabs(a[0] - x) < 1e-3f && std::fabs(a[1] - y) < 1e-3f && std::fabs(a[2] - z) < 1e-3f;
    };
    // By the program's own rules, an eighth of a turn, 10 long, 100 in:
    // from +x the point is at 225 degrees from the way to the middle, (70.7, 0, 70.7).
    const RuleSettings own;
    CHECK(close(orbitHeading(orbit, {200, 0, 0}, low, high, own), -8.77355f, 0, 4.79841f));
    orbit.back = true;
    CHECK(close(orbitHeading(orbit, {200, 0, 0}, low, high, own), -8.77355f, 0, -4.79841f));
    orbit.back = false;
    // The map's end at 150: the point held to (50, 0, 50).
    CHECK(close(orbitHeading(orbit, {200, 0, 0}, low, {150, 10000, 150}, own), -9.48683f, 0, 3.16228f));
    // A map 50 high: the point at its floor and 100 (the floor's rule
    // winning), and the craft above the map at 60 goes no higher.
    CHECK(
        close(orbitHeading(orbit, {200, 60, 0}, {-10000, 0, -10000}, {10000, 50, 10000}, own), -8.46717f, 0, 4.63085f));
    // A quarter turn, 5 long, 20 in: the point (0, 0, 100), or (0, 0,
    // -100) back; with the map's end at 90, held to (0, 0, 70).
    RuleSettings rules;
    rules.pursuitAngle = float(1.57079632679489662);
    rules.pursuitForce = 5;
    rules.mapEdgeBuffer = 20;
    CHECK(close(orbitHeading(orbit, {200, 0, 0}, low, high, rules), -4.47214f, 0, 2.23607f));
    orbit.back = true;
    CHECK(close(orbitHeading(orbit, {200, 0, 0}, low, high, rules), -4.47214f, 0, -2.23607f));
    orbit.back = false;
    CHECK(close(orbitHeading(orbit, {200, 0, 0}, low, {10000, 10000, 90}, rules), -4.71929f, 0, 1.65175f));

    // The control holds the speed it keeps to what the AI asks, either way.
    FlightDefinition d;
    d.found = true;
    d.maxShipSpeed = 8;
    d.minShipSpeed = 4;
    d.enginesLevel = d.enginesMinLevel = d.enginesMaxLevel = 30;
    EngineSettings s;
    std::array<float, 12> t = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    FlightState f;
    f.desiredSpeed = 3;
    f.keepSpeed = 7;
    fly(t, f, d, s, 0.1f);
    CHECK(f.keepSpeed == 3);
    f.keepSpeed = -7;
    fly(t, f, d, s, 0.1f);
    CHECK(f.keepSpeed == -3);
    f.keepSpeed = 2;
    fly(t, f, d, s, 0.1f);
    CHECK(f.keepSpeed == 2);
}

// A warp's speeds and distances, and its stages flown, worked out by hand
// with made-up figures: the engines' speed by their level is 6.
void testWarp(const std::filesystem::path &) {
    EngineSettings s;
    s.minSystemPerformance = 1;
    s.performanceSlope = 0;
    s.minPower = 1;
    FlightDefinition d;
    d.found = true;
    d.minShipSpeed = 4;
    d.maxShipSpeed = 8;
    d.maxForwardAccel = 6;
    d.maxBackwardAccel = 12;
    d.enginesLevel = 30;
    d.enginesMinLevel = 10;
    d.enginesMaxLevel = 50;
    Engines e;
    // Ten times it and cfg_WARP_SPEED_MODIFIER, 2; warping to what is 1500
    // over 2000 of that away; the mission's top speed over both but 0.
    CHECK(near(engineLevelSpeed(d, e), 6) && near(warpSpeed(d, s, e), 120) && near(warpLimit(d, s, e), 90));
    e.topSpeed = 50;
    CHECK(near(engineLevelSpeed(d, e), 50) && near(warpSpeed(d, s, e), 50));
    e.topSpeed = 0;
    CHECK(near(engineLevelSpeed(d, e), 0) && near(warpSpeed(d, s, e), 120));
    e.topSpeed = -1;
    EngineSettings anywhere = s;
    anywhere.minWarpSpeed = 0;
    CHECK(near(warpLimit(d, anywhere, e), 1500));

    // Dropping out from 120 to 6 with a sphere of 10: the ratio, 11.8, kept
    // to 6; 6 / 114 x 10 x 5 x 2 and the speeds' mean, 63, a tenth of it
    // squared. Asked for no speed, the mean alone; no faster at warp, never.
    FlightState f;
    f.desiredSpeed = 10000;
    f.warp.radius = 10;
    CHECK(near(warpStopDistance2(f, d, s), 46.598647f));
    f.desiredSpeed = 0;
    CHECK(near(warpStopDistance2(f, d, s), 36));
    f.desiredSpeed = 10000;
    f.engines.topSpeed = 6;
    CHECK(warpStopDistance2(f, d, s) == -1);
    f.engines.topSpeed = -1;

    // Let warp but not inhibited, nor its engines under 0.6 of their best.
    CHECK(canWarp(f, s));
    f.warp.inhibited = true;
    CHECK(!canWarp(f, s));
    f.warp.inhibited = false;
    EngineSettings weak = s;
    weak.minSystemPerformance = 0.5f;
    CHECK(!canWarp(f, weak));

    // Started with a warp drive not yet engaged; stopped once engaged.
    startWarp(f, d);
    CHECK(f.engines.throttle == 1 && !f.warp.starting);
    d.warpDrive = true;
    f.warp.engaged = true;
    startWarp(f, d);
    CHECK(f.engines.throttle == 1 && !f.warp.starting);
    f.warp.engaged = false;
    startWarp(f, d);
    CHECK(f.engines.throttle == 10 && f.warp.starting);
    f.warp.asked = true;
    stopWarp(f);
    CHECK(f.engines.throttle == 10 && f.warp.asked);
    f.warp.engaged = true;
    stopWarp(f);
    CHECK(f.engines.throttle == 1 && !f.warp.engaged && !f.warp.asked);

    // Asked to warp, it starts facing the point within 0.999, not before.
    const std::array<float, 12> start = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    f = FlightState();
    askWarp(f, start, {10, 0, 100}, d, s);
    CHECK(!f.warp.used && f.engines.throttle == 1);
    askWarp(f, start, {1, 0, 100}, d, s);
    CHECK(f.warp.used && f.warp.starting && f.engines.throttle == 10);
    // At warp it keeps on far from its goal, and stops within the stop
    // distance (here 36, asked for no speed).
    f.warp.engaged = true;
    f.warp.goal2 = 37;
    f.warp.used = false;
    askWarp(f, start, {1, 0, 100}, d, s);
    CHECK(f.warp.used && f.engines.throttle == 10);
    f.warp.goal2 = 35;
    askWarp(f, start, {1, 0, 100}, d, s);
    CHECK(!f.warp.used && !f.warp.asked && f.engines.throttle == 1 && !f.warp.engaged);

    // The stages flown: asked and at warp, it charges from 3, braking for
    // the time 3 takes at 3 a second², 1 s, at 6 (by 1.5 x 0.5 - 6 x 0.5² / 2).
    f = FlightState();
    f.desiredSpeed = 10000;
    f.velocity = {0, 0, 3};
    f.warp.asked = true;
    f.warp.engaged = true;
    f.engines.throttle = 10;
    std::array<float, 12> t = start;
    fly(t, f, d, s, 0.5f);
    CHECK(f.warp.stage == Warp::kCharging && near(f.warp.startSpeed, 3) && f.warp.used && near(f.warp.timer, 0));
    CHECK(near(t[11], 0.75f) && near(f.velocity[2], 0));
    // Aligning after more than a second; jumping after half one more.
    fly(t, f, d, s, 0.6f);
    CHECK(f.warp.stage == Warp::kCharging);
    fly(t, f, d, s, 0.6f);
    CHECK(f.warp.stage == Warp::kAligning && near(f.warp.timer, 0));
    t = start;
    fly(t, f, d, s, 0.5f);
    // Up to 120 at 30000 a second²: 0.24 in 0.004 s, then 120 x 0.496.
    CHECK(f.warp.stage == Warp::kJumping && near(f.velocity[2], 120) && near(t[11], 59.76f));
    fly(t, f, d, s, 1.1f);
    CHECK(f.warp.stage == Warp::kJumping);
    fly(t, f, d, s, 0.1f);
    CHECK(f.warp.stage == Warp::kAtWarp);
    // Within the stop distance it drops out at once to its top speed, 6,
    // more than it charged at, the warp over.
    f.warp.goal2 = 1;
    t = start;
    fly(t, f, d, s, 0.1f);
    CHECK(f.warp.stage == Warp::kNone && near(f.velocity[2], 6) && f.engines.throttle == 1);
    CHECK(!f.warp.used && !f.warp.asked && !f.warp.engaged && near(t[11], 0.6065f));
}

// The slots that move the objects, order them and film them, against the
// made-up world with its paths.
void testOrders(const std::filesystem::path &tmp) {
    const std::filesystem::path game = makeMotionGame(tmp);
    GameFiles files;
    CHECK(!files.open(game));
    Game g;
    CHECK(!g.open(files, "made.sol"));
    MissionHost *host = g.mission();
    CHECK(host && g.map().paths.size() == 2);
    if (!host || g.map().paths.size() != 2)
        return;
    MissionHost &h = *host;
    World &w = g.world();
    GameObject *flyer = w.find(int32_t(kFlyer));
    CHECK(flyer != nullptr);
    if (!flyer)
        return;

    // A planet in its team's crafts only as 1.0 has them: this made-up game isn't 1.0.
    CHECK(w.teamCrafts(1).size() == 3 && w.find(int32_t(kMoon)) && w.find(int32_t(kMoon))->craft());
    World with;
    with.spawn(files, g.map(), true);
    CHECK(with.teamCrafts(1).size() == 4 && with.teamCrafts(1).back() == int32_t(kMoon));

    // The model's scale by its realLength, and its centre at that scale.
    const float scale = 50 * 112.31669616699219f / 305;
    CHECK(near(flyer->modelScale, scale) && near3(flyer->centre, 4.5f * scale, 5 * scale, 6.5f * scale));
    CHECK(near3(flyer->position(), 20 + 4.5f * scale, 5 * scale, 6.5f * scale));
    flyer->centre = {0, 0, 0};
    // Its sphere: the ellipsoid through the box's corners, each half-axis
    // 0.866 of the box's half (y, of none, left out), reaches its three
    // points at 0.816 of them, sqrt(0.5) at the model's scale; and its pad.
    CHECK(near(flyer->radius, std::sqrt(0.5f) * scale + 2) && near(flyer->flight.warp.radius, flyer->radius));
    CHECK(flyer->flightDefinition.warpDrive && !w.find(int32_t(kA))->flightDefinition.warpDrive);
    CHECK(w.find(int32_t(kBase))->warpSuppression == 2 && flyer->warpSuppression == 0);

    // +0x2b8: only a craft under the mission's orders, along a path found.
    ask(h, 0x2b8, {kFlyer, textIn(h, "way"), 0});
    CHECK(flyer->order.kind == CraftOrder::Kind::kNone);
    CHECK(ask(h, 0x21c, {kFlyer, 1}) == kFlyer);
    ask(h, 0x2b8, {kFlyer, textIn(h, "nowhere"), 0});
    CHECK(flyer->order.kind == CraftOrder::Kind::kNone);
    ask(h, 0x2b8, {kFlyer, textIn(h, "way"), 1});
    CHECK(flyer->order.kind == CraftOrder::Kind::kPath && flyer->order.type == 0x2d && flyer->order.path == 0);
    // The engines' settings config.cfg gives, myconfig.cfg's over them,
    // as the program reads them (0.25 as 13107 + 3276 65536ths); the rest the program's own.
    CHECK(w.engineSettings().minPower == 16383.0f / 65536 && w.engineSettings().warpSpeedModifier == 3);
    CHECK(w.engineSettings().performanceSlope == 0.33333f && w.engineSettings().stopReduction == 0.1f);
    // The rules RTS_CFG.h gives, with what it includes; the rest the program's own.
    const RuleSettings &rules = w.ruleSettings();
    CHECK(rules.pursuitAngle == 0.75f && rules.pursuitForce == 5 && rules.mapEdgeBuffer == 20);
    CHECK(rules.reverseSpin == 0.1f);
    // Its physics definition, by the loader's other spellings too, and its engines' levels.
    const FlightDefinition &fd = flyer->flightDefinition;
    CHECK(fd.found && fd.maxShipSpeed == 8 && fd.minShipSpeed == 4 && fd.maxForwardAccel == 6);
    CHECK(fd.maxBackwardAccel == 12 && fd.maxTurnOmega == 2 && fd.maxPitchOmega == 1 && fd.turnAtRest == 0.5f);
    CHECK(near(fd.turnSlope, 0.999998f) && fd.pitchAtRest == 1 && fd.pitchSlope == 0 && near(fd.bankSlope, 1000));
    CHECK(near(fd.maxBankAngle, 0.523599f) && fd.minSpeedFractionForBank == 0.2f && fd.maxSpeedFractionForBank == 0.6f);
    CHECK(fd.enginesLevel == 30 && fd.enginesMinLevel == 10 && fd.enginesMaxLevel == 50);
    CHECK(fd.forwardControlDistance == 100 && !w.find(int32_t(kRock))->flightDefinition.found);
    // +0x3e0: a top speed and twice it the acceleration; not a rock's.
    ask(h, 0x3e0, {kFlyer, bits(8.0f)});
    ask(h, 0x3e0, {kRock, bits(8.0f)});
    CHECK(flyer->flight.engines.topSpeed == 8 && flyer->flight.engines.acceleration == 16);
    CHECK(w.find(int32_t(kRock))->flight.engines.topSpeed == -1);
    // Flown towards the path's second point, (3, 0, 8), the first being
    // within its look ahead: it turns left, to -x, and goes no faster than 8.
    g.cycle(0.5f);
    const float speed = std::sqrt(flyer->flight.velocity[0] * flyer->flight.velocity[0] +
                                  flyer->flight.velocity[2] * flyer->flight.velocity[2]);
    CHECK(flyer->order.point == 1 && speed > 0 && speed <= 8 && flyer->transform[6] < 0);
    CHECK(flyer->transform[11] > 0 && w.find(int32_t(kRock))->position() == (std::array<float, 3>{1, 0, 0}));
    // +0x3a4: put at the path's first point, still; +0x3a0 at its nth, one it hasn't leaving it.
    ask(h, 0x3a4, {kFlyer, textIn(h, "spot")});
    CHECK(near3(flyer->position(), 10, 0, 0) && flyer->flight.velocity == (std::array<float, 3>{0, 0, 0}));
    ask(h, 0x3a0, {kFlyer, textIn(h, "way"), 1});
    CHECK(near3(flyer->position(), 3, 0, 8));
    ask(h, 0x3a0, {kFlyer, textIn(h, "way"), 2});
    CHECK(near3(flyer->position(), 3, 0, 8));
    // +0x3bc and +0x3b8: turned to face a path's first point, and an object.
    ask(h, 0x3bc, {kFlyer, textIn(h, "spot")});
    CHECK(near(flyer->transform[6], 7.0f / std::sqrt(113.0f)) && near(flyer->transform[8], -8.0f / std::sqrt(113.0f)));
    ask(h, 0x3b8, {kFlyer, kBase});
    CHECK(near(flyer->transform[6], -0.6f) && near(flyer->transform[8], 0.8f));
    // +0x2b4: towards an object, stopping there, the order kept.
    ask(h, 0x2b4, {kFlyer, kBase, 0});
    CHECK(flyer->order.kind == CraftOrder::Kind::kObject && flyer->order.type == 5);
    for (int i = 0; i < 200; ++i)
        g.cycle(0.1f);
    const float dx = flyer->transform[9];
    const float dz = flyer->transform[11] - 12;
    CHECK(dx * dx + dz * dz < 0.01f && flyer->flight.velocity == (std::array<float, 3>{0, 0, 0}));
    CHECK(flyer->order.kind == CraftOrder::Kind::kObject);

    // A planet's sphere half as big again as its radius, 15: a goal in it
    // moved to before it, by the two spheres and a tenth (here the
    // flyer's is 0), along the way seen level; one outside kept.
    const GameObject *planet = w.find(int32_t(kPlanetLike));
    CHECK(planet && near(planet->radius, 15));
    flyer->radius = 0;
    CHECK(near3(w.clearOf(*flyer, {0, 10, 0}, {0, 0, 62}), 0, 0, 60 - 16.5f));
    CHECK(near3(w.clearOf(*flyer, {0, 10, 0}, {0, 0, 80}), 0, 0, 80));
    flyer->radius = 1; // and a fifth of its own
    CHECK(near3(w.clearOf(*flyer, {0, 0, 0}, {0, 0, 50}), 0, 0, 60 - 17.6f - 0.2f));

    // Kept from warping within the planet's sphere twice over, 30, and
    // its own, 1: checked when its timer runs out, each second.
    GameObject *base = w.find(int32_t(kBase));
    CHECK(base != nullptr);
    if (!base)
        return;
    Warp &warp = flyer->flight.warp;
    flyer->transform = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 29.5f};
    warp.inhibitTimer = 0;
    w.checkWarp(*flyer, 0.5f);
    CHECK(warp.inhibited && near(warp.inhibitTimer, 1));
    flyer->transform[11] = 28.5f;
    w.checkWarp(*flyer, 0.5f);
    CHECK(warp.inhibited);
    w.checkWarp(*flyer, 0.5f);
    CHECK(!warp.inhibited);
    // And within the starbase's, of radius 2, twice over, and its own.
    base->radius = 2;
    flyer->transform[11] = 16.5f;
    w.checkWarp(*flyer, 1);
    CHECK(warp.inhibited);
    flyer->transform[11] = 17.5f;
    w.checkWarp(*flyer, 1);
    CHECK(!warp.inhibited);
    base->dead = true;
    flyer->transform[11] = 16.5f;
    w.checkWarp(*flyer, 1);
    CHECK(!warp.inhibited);
    base->dead = false;
    // A craft that keeps none from warping doesn't, however near.
    base->warpSuppression = 0;
    flyer->transform[11] = 12.5f;
    w.checkWarp(*flyer, 1);
    CHECK(!warp.inhibited);
    base->warpSuppression = 2;
    // Near a planet, within its sphere twice over and its own (31), the
    // check is made again the next pass; not so high above it.
    flyer->transform = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 29.5f};
    warp.inhibitTimer = 0.7f;
    w.nearPlanets(*flyer);
    CHECK(warp.inhibitTimer == 0);
    flyer->transform[10] = 500;
    warp.inhibitTimer = 0.7f;
    w.nearPlanets(*flyer);
    CHECK(warp.inhibitTimer == 0.7f);
    flyer->transform[10] = 0;
    flyer->transform[11] = 28.5f;
    warp.inhibitTimer = 0.7f;
    w.nearPlanets(*flyer);
    CHECK(warp.inhibitTimer == 0.7f);

    // Ordered to orbit the planet: within its orbit, 716, and 100, round
    // it no faster than 50, the speed kept no more than asked; the way
    // round by its turning, which a comparison gives as the hosted
    // program's; gone, the order with it.
    // The map's extent, each axis's least then its greatest: the made-up map's 0 to 5.
    CHECK(w.low() == (std::array<float, 3>{0, 2, 4}) && w.high() == (std::array<float, 3>{1, 3, 5}));
    GameObject *planetLike = w.find(int32_t(kPlanetLike));
    flyer->transform = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 29.5f};
    flyer->order = {};
    flyer->order.kind = CraftOrder::Kind::kObject;
    flyer->order.type = CraftOrder::kOrbitOrder;
    flyer->order.target = int32_t(kPlanetLike);
    Orbit orbit;
    orbit.centre = {0, 0, 60};
    orbit.radius = 716;
    g.setSpins({{int32_t(kPlanetLike), 0.25f}, {int32_t(kBase), -1}});
    CHECK(planetLike->spin == 0.25f && w.find(int32_t(kBase))->spin == 0);
    w.stepCraft(*flyer, 0.1f, g.map().paths);
    CHECK(flyer->flight.steering && flyer->flight.desiredSpeed <= 50);
    CHECK(flyer->flight.steer == orbitHeading(orbit, {0, 0, 29.5f}, w.low(), w.high(), w.ruleSettings()));
    CHECK(flyer->flight.keepSpeed <= flyer->flight.desiredSpeed);
    g.setSpins({{int32_t(kPlanetLike), -0.25f}});
    flyer->transform = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 29.5f};
    w.stepCraft(*flyer, 0.1f, g.map().paths);
    orbit.back = true;
    CHECK(flyer->flight.steer == orbitHeading(orbit, {0, 0, 29.5f}, w.low(), w.high(), w.ruleSettings()));
    planetLike->dead = true;
    w.stepCraft(*flyer, 0.1f, g.map().paths);
    CHECK(flyer->order.kind == CraftOrder::Kind::kNone);
    planetLike->dead = false;
    // The moon's turning, 0.5 in its definition, drawn within 0.3 of it either way.
    const float spin = std::fabs(w.find(int32_t(kMoon))->spin);
    CHECK(spin >= 0.35f && spin <= 0.65f);

    // The player's keys, by the game's input.map: a key of no flight
    // channel isn't taken; one is, and from then the player's ship is
    // flown by them, each press a quarter more of the throttle.
    const GameObject *player = g.player();
    CHECK(player && player->id == int32_t(kA) && !player->direct);
    CHECK(!g.setKey('x', true) && !g.setKey('x', false));
    g.cycle(0.1f);
    CHECK(!player->direct && g.keyPresses() == 0);
    CHECK(g.setKey('=', true));
    g.cycle(0.1f);
    g.cycle(0.1f);
    CHECK(player->direct && near(player->control.throttle, 0.25f) && g.keyPresses() == 1);
    CHECK(g.setKey('=', false));
    CHECK(g.setKey('d', true));
    g.cycle(0.1f);
    CHECK(player->control.turn == 1 && player->control.pitch == 0);
    // With Control held its binding isn't held.
    CHECK(!g.setKey(key::kRCtrl, true));
    CHECK(!g.setKey('d', true));
    g.cycle(0.1f);
    CHECK(player->control.turn == 0 && g.keyPresses() == 2);

    // +0x52c gives the flight interface back: the next cycle it chooses
    // the player's ship, ordering it to stop, and only then.
    GameObject *ship = w.find(int32_t(kA));
    auto ordered = [&] {
        ship->direct = false;
        ship->order = {};
        ship->order.kind = CraftOrder::Kind::kPath;
        ship->order.type = 0x2d;
    };
    ordered();
    g.cycle(0.1f);
    CHECK(ship->order.kind == CraftOrder::Kind::kPath);
    ask(h, 0x52c, {});
    g.cycle(0.1f);
    CHECK(ship->order.kind == CraftOrder::Kind::kNone);
    ordered();
    g.cycle(0.1f);
    CHECK(ship->order.kind == CraftOrder::Kind::kPath);

    // +0x44c: a team's value, given back; a team past the nine not answered.
    CHECK(ask(h, 0x44c, {8, 1, 1}) == 1 && ask(h, 0x44c, {2, 3, 7}) == 7);
    CHECK(h.counts().unanswered.count(0x44c) == 0);
    ask(h, 0x44c, {9, 1, 1});
    CHECK(h.counts().unanswered.count(0x44c) == 1);

    // +0x4f4: a shot along a path at an object, not answered until
    // +0x4dc has made the director; along "way"'s two points it's at the
    // second the cycle its speed's seconds reach the one leg, done then
    // and kept so; one after +0x524(0) too. Half way along, the curve's
    // tangents are the leg's, so it's at the leg's middle, looking back at
    // the object at the origin.
    CHECK(!ask(h, 0x4f4, {0, textIn(h, "way"), bits(0.5f), kA}) && h.counts().unanswered.count(0x4f4) == 1);
    CHECK(ask(h, 0x4dc, {0, 1}) == 0 && g.director());
    CHECK(ask(h, 0x4f4, {0, textIn(h, "nowhere"), bits(0.5f), kA}) == 0);
    CHECK(ask(h, 0x4f4, {0, textIn(h, "way"), bits(0.5f), 0x80000009u}) == 0);
    CHECK(ask(h, 0x4f4, {0, textIn(h, "way"), bits(0.5f), kA}) == 1);
    CHECK(near3(g.camera().at, 0, 0, 4) && near3(g.camera().forward, 0, 0, -1));
    g.cycle(1.0f);
    CHECK(h.value(h.variable("isCineractiveDone")) == 0 && near3(g.camera().at, 1.5f, 0, 6));
    CHECK(near3(g.camera().forward, -0.24254f, 0, -0.97014f) && near3(g.camera().up, 0, 1, 0));
    g.cycle(1.0f);
    CHECK(h.value(h.variable("isCineractiveDone")) == 1 && near3(g.camera().at, 3, 0, 8));
    g.cycle(1.0f);
    CHECK(h.value(h.variable("isCineractiveDone")) == 1);
    CHECK(ask(h, 0x4f4, {0, textIn(h, "way"), bits(0.5f), kA}) == 1 && ask(h, 0x524, {0}) != 0);
    g.cycle(1.0f);
    CHECK(h.value(h.variable("isCineractiveDone")) == 0 && !g.director()->even());
    g.cycle(1.0f);
    CHECK(h.value(h.variable("isCineractiveDone")) == 1 && near(g.director()->track(0).progress, 1));
    // +0x52c: the cinematic over, the director gone.
    ask(h, 0x52c, {});
    CHECK(!g.director());
    // +0x4ac and +0x4d4: there's no sound, so music starts and no speech plays.
    CHECK(ask(h, 0x4ac, {textIn(h, "music.ogg")}) == 1 && ask(h, 0x4d4, {3}) == 1);
    CHECK(h.counts().faults == 0);
}

// The slots that spawn objects, set their teams and throttle, against
// the made-up world with its paths; the ids worked by hand: each of the
// map's seven objects took slot 0 and gave it back for its own, so slot
// 0 is counted 8 (0x40000) and the next free after it is slot 8.
void testSpawn(const std::filesystem::path &tmp) {
    const std::filesystem::path game = makeMotionGame(tmp);
    writeText(game / "odf" / "other" / "named.odf", "classLabel = \"Craft\"\r\nlabel = \"Named\"\r\n");
    GameFiles files;
    CHECK(!files.open(game));
    Game g;
    std::string text;
    g.setTrace([&](const std::string &line) { text += line + "\n"; });
    CHECK(!g.open(files, "made.sol"));
    MissionHost *host = g.mission();
    CHECK(host != nullptr);
    if (!host)
        return;
    MissionHost &h = *host;
    World &w = g.world();
    // The hosted answers replayed where the trace has them, by place in the pass; the game's own past them.
    g.replayAnswers(traceAnswers(readTrace("+0x4d4(0x1) = 0x0\n"), {0x4d4}));
    CHECK(ask(h, 0x4d4, {1}) == 0 && ask(h, 0x4d4, {1}) == 1);
    const auto spawn = [&](const std::string &odf, uint32_t team, const std::string &path, uint32_t n,
                           std::array<float, 3> by) {
        return ask(h, 0x358, {textIn(h, odf), team, textIn(h, path), n, bits(by[0]), bits(by[1]), bits(by[2])});
    };

    // +0x358: at the path's second point and the offset, along the game's
    // axes, of team 2 and its second team, last in the team's crafts; its
    // label of its definition's name and the count.
    const uint32_t made = spawn("Ship", 2, "way", 1, {1, 2, 0.5f});
    CHECK(made == 0x80040000u);
    const GameObject *o = w.find(int32_t(made));
    CHECK(o && o->odf == "Ship.odf" && o->type == ObjectClass::kCraft && o->team == 2 && o->secondTeam == 2);
    CHECK(o && o->mapIndex == SIZE_MAX && near3(o->position(), 4, 2, 8.5f) && o->label == "ship.odf0");
    CHECK(o && o->transform[0] == 1 && o->transform[4] == 1 && o->transform[8] == 1 && o->transform[1] == 0);
    CHECK(ask(h, 0x344, {textIn(h, "ship.odf0")}) == made && ask(h, 0x1d8, {2, 1}) == made);
    CHECK(spawn("ship", 1, "spot", 0, {0, 0, 0}) == 0x80008008u && w.findLabel("ship.odf1"));
    // No path, no such point, no definition: nothing, and no id taken.
    CHECK(spawn("ship", 1, "nowhere", 0, {0, 0, 0}) == 0 && spawn("ship", 1, "spot", 1, {0, 0, 0}) == 0);
    CHECK(spawn("ship", 1, "spot", 0xffffffffu, {0, 0, 0}) == 0 && spawn("nothing", 1, "spot", 0, {0, 0, 0}) == 0);
    // A definition's own label; of two, the newer found first.
    CHECK(spawn("named", 1, "spot", 0, {0, 0, 0}) == 0x80008009u && spawn("named", 1, "spot", 0, {}) == 0x8000800au);
    CHECK(ask(h, 0x344, {textIn(h, "Named")}) == 0x8000800au);
    // Told in the trace after the call, read back with its definition.
    CHECK(text.find("spawned 0x80040000 team 2 craft 1 dead 0 removed 0 at 4 2 8.5\n") != std::string::npos);
    const InterfaceTrace trace = readTrace(text);
    CHECK(trace.spawns.size() == 4 && trace.spawns[0].odf == "Ship" && trace.spawns[0].pass == 0);
    CHECK(trace.spawns[0].id == int32_t(made) && trace.spawns[3].place == "10 0 0");

    // +0x0cc and +0x38c: the second team, apart from the team; a map's
    // object's is its team.
    CHECK(ask(h, 0x0cc, {made}) == 2 && ask(h, 0x0cc, {kA}) == 1 && ask(h, 0x0cc, {0x80000009u}) == 0);
    ask(h, 0x38c, {made, 5});
    CHECK(ask(h, 0x0cc, {made}) == 5 && ask(h, 0x0c8, {made}) == 2);
    // +0x388: a craft moved to another team's list, its second team kept;
    // not a rock.
    ask(h, 0x388, {made, 3});
    CHECK(ask(h, 0x0c8, {made}) == 3 && ask(h, 0x0cc, {made}) == 5 && ask(h, 0x1d8, {3, 0}) == made);
    CHECK(ask(h, 0x1d8, {2, 1}) == 0 && w.teamCrafts(2).size() == 1);
    ask(h, 0x388, {kRock, 3});
    CHECK(ask(h, 0x0c8, {kRock}) == 1);
    // +0x658: bits of +0x10, by their number's low 5 bits.
    ask(h, 0x658, {made, 35, 1});
    ask(h, 0x658, {made, 4, 1});
    ask(h, 0x658, {made, 3, 0});
    CHECK(w.find(int32_t(made))->flags == 0x10);
    // +0x3cc: a craft's throttle, not a rock's.
    ask(h, 0x3cc, {kFlyer, bits(0.5f)});
    ask(h, 0x3cc, {kRock, bits(0.5f)});
    CHECK(w.find(int32_t(kFlyer))->flight.engines.throttle == 0.5f &&
          w.find(int32_t(kRock))->flight.engines.throttle == 1);

    // Removed, it is still in the object list and keeps its team's place
    // until the world's part of the cycle; then gone, its slot counted
    // once more and the head of the free ones.
    ask(h, 0x370, {made});
    CHECK(ask(h, 0x344, {textIn(h, "ship.odf0")}) == made && ask(h, 0x1d8, {3, 0}) == 0 && w.teamCrafts(3).size() == 1);
    g.cycle(0.25f);
    CHECK(ask(h, 0x344, {textIn(h, "ship.odf0")}) == 0 && w.teamCrafts(3).empty());
    CHECK(text.find("object 0x80040000 team 3 craft 1 dead 1 removed 1 at 4 2 8.5\n") != std::string::npos);
    CHECK(spawn("ship", 1, "spot", 0, {0, 0, 0}) == 0x80048000u);
    // Three gone in a cycle give their ids back the newest first, so the
    // oldest heads the free ones.
    ask(h, 0x370, {kB});
    ask(h, 0x370, {0x80008009u});
    ask(h, 0x370, {0x8000800au});
    const size_t team1 = w.teamCrafts(1).size();
    g.cycle(0.25f);
    CHECK(w.teamCrafts(1).size() == team1 - 3);
    CHECK(spawn("ship", 1, "spot", 0, {}) == 0x80008002u && spawn("ship", 1, "spot", 0, {}) == 0x80010009u);
    CHECK(spawn("ship", 1, "spot", 0, {}) == 0x8001000au && w.ids().used() == 11);
    // The trace's objects at pass 50 leave out the gone.
    for (uint64_t pass = g.cycles(); pass < 50; ++pass)
        g.cycle(0.25f);
    const std::string fifty = text.substr(text.rfind("pass 49 "));
    CHECK(fifty.find("object 0x80008002 ") != std::string::npos &&
          fifty.find("object 0x80000002 ") == std::string::npos);
}

// A craft's throttle as its engines take one (0x4847e0), worked by hand.
void testThrottle(const std::filesystem::path &) {
    EngineSettings s;
    s.minSystemPerformance = 1;
    s.performanceSlope = 0;
    s.minPower = 1;
    FlightState f;
    f.engines.throttle = 0.5f;
    // Under impulse: 0 to 1, kept within them.
    setThrottle(f, 0.25f, s);
    CHECK(f.engines.throttle == 0.25f);
    setThrottle(f, -3, s);
    CHECK(f.engines.throttle == 0);
    setThrottle(f, 1, s);
    CHECK(f.engines.throttle == 1);
    // Over 1, warp's 10 when it may warp, else kept.
    f.warp.inhibited = true;
    setThrottle(f, 3, s);
    CHECK(f.engines.throttle == 1);
    f.warp.inhibited = false;
    setThrottle(f, 3, s);
    CHECK(f.engines.throttle == 10);
    // At warp: as much or more leaves it, less gives 1.
    setThrottle(f, 10, s);
    CHECK(f.engines.throttle == 10);
    setThrottle(f, 0.5f, s);
    CHECK(f.engines.throttle == 1);
    f.engines.throttle = 0.5f;
    setThrottle(f, 1.5f, s);
    CHECK(f.engines.throttle == 10);
    setThrottle(f, 12, s);
    CHECK(f.engines.throttle == 10);
}

// The slots of the crafts' shields and hulls, and the teams' strengths,
// with the made-up world's two ships given a hull of 100 and shields.
void testFight(const std::filesystem::path &tmp) {
    const std::filesystem::path game = makeMotionGame(tmp);
    writeText(game / "odf" / "ships" / "ship.odf",
              "classLabel = \"Craft\"\r\nbaseName = \"none\"\r\nhasHull = 1\r\nhasShields = 1\r\n"
              "hullLevel = 400\r\nreceivesRandomSystemDamage = 0\r\n");
    GameFiles files;
    CHECK(!files.open(game));
    Game g;
    CHECK(!g.open(files, "made.sol"));
    MissionHost *host = g.mission();
    CHECK(host != nullptr);
    if (!host)
        return;
    MissionHost &h = *host;
    World &w = g.world();
    const auto value = [&h](const std::string &name) {
        const int32_t bits = h.value(h.variable(name));
        float f;
        std::memcpy(&f, &bits, 4);
        return f;
    };
    const auto bitsOf = [](float f) {
        uint32_t v;
        std::memcpy(&v, &f, 4);
        return v;
    };
    // Counted before the first pass's: team 1's two ships, its others
    // without hulls; team 2's a starbase, left out.
    g.cycle(0.02f);
    CHECK(value("strength_team_1") == 200 && value("strength_team_2") == 0);
    CHECK(askReal(h, 0x174, {kA}) == 1 && askReal(h, 0x180, {kA}) == 1 && askReal(h, 0x178, {kA}) == 1);
    // None for what isn't a live craft or has no shields; a craft without a hull is whole.
    CHECK(askReal(h, 0x174, {kRock}) == -2 && askReal(h, 0x180, {kFlyer}) == -2 && askReal(h, 0x178, {kRock}) == 0);
    CHECK(askReal(h, 0x178, {kFlyer}) == 1 && ask(h, 0x618, {kA, 7}) == 0);
    // A hit the shields take all of, by an enemy: 10.75 of their 250.
    Hit hit;
    hit.target = int32_t(kA);
    hit.attacker = int32_t(kBase);
    hit.amount = 12;
    hit.weapon = 1;
    ProgramRandom r(3);
    w.hit(hit, w.hitRules, r);
    CHECK(std::fabs(askReal(h, 0x180, {kA}) - (250 - 10.75f) / 250) < 1e-6f && askReal(h, 0x174, {kA}) == 1);
    CHECK(w.find(int32_t(kA))->combat.lastAttacked == w.clock());
    // +0x1b0 sets the hull's fraction, by damage or repair; to 0 it kills.
    ask(h, 0x1b0, {kA, bitsOf(0.25f)});
    CHECK(askReal(h, 0x178, {kA}) == 0.25f);
    ask(h, 0x1b0, {kA, bitsOf(0.5f)});
    CHECK(askReal(h, 0x178, {kA}) == 0.5f);
    ask(h, 0x1b0, {kB, 0});
    CHECK(w.find(int32_t(kB))->dead && askReal(h, 0x178, {kB}) == 0 && askReal(h, 0x5e8, {kB}) == 0);
    CHECK(askReal(h, 0x5e8, {kA}) == w.find(int32_t(kA))->radius);
    // The dead count until they're removed: 200 short cycles on, still
    // dying; 200 more, the explosion's three seconds gone, not.
    for (int i = 0; i < 200; ++i)
        g.cycle(0.001f);
    CHECK(value("strength_team_1") == 200 && !w.find(int32_t(kB))->removed);
    for (int i = 0; i < 200; ++i)
        g.cycle(0.02f);
    CHECK(value("strength_team_1") == 100 && !w.find(int32_t(kB)));
    // The attack's target, while it's a live craft.
    w.find(int32_t(kA))->combat.target = int32_t(kFlyer);
    CHECK(ask(h, 0x5e4, {kA}) == kFlyer && ask(h, 0x5e4, {kRock}) == 0);
    w.find(int32_t(kA))->combat.target = int32_t(kB);
    CHECK(ask(h, 0x5e4, {kA}) == 0);
}

// What isn't answered is counted and given what can't fault the mission:
// 0, and a zero vector for +0x350.
void testUnanswered(const std::filesystem::path &) {
    NoGame none;
    MissionHost host(none);
    CHECK(run(host, [&](Code &c, uint32_t si) {
              c.push(0);
              c.push(1);
              c.loadEcx(si);
              c.method(0x1d8);
          }) == 0);
    const uint32_t vector = run(host, [&](Code &c, uint32_t si) {
        c.push(0x80000001u);
        c.loadEcx(si);
        c.method(0x350);
    });
    CHECK(vector && host.cpu().read32(vector) == 0 && host.cpu().read32(vector + 8) == 0);
    CHECK(host.counts().unanswered.at(0x1d8) == 1 && host.counts().unanswered.at(0x350) == 1);
    CHECK(host.counts().slots.size() == 2 && host.counts().faults == 0);
}

// The director's rules, against figures worked out by hand: its curve,
// the one pace +0x524 asks, the frame it looks by, a shot from one
// object at another with the eye's offset turned, and the fade.
void testCamera(const std::filesystem::path &) {
    // Four points, legs of 5, 5 and 10, and 15.81 from the last back to the first.
    SolPath bent;
    bent.points = {{0, 0, 0}, {3, 4, 0}, {3, 4, 5}, {3, 4, 15}};
    const std::vector<float> pace = evenPace(bent);
    CHECK(pace.size() == 4 && near(pace[0], 1) && near(pace[1], 1) && near(pace[2], 0.5f) && near(pace[3], 0.31623f));
    CHECK(evenPace(SolPath()).empty() && pacedStep({}, false, 0.5f, 0.25f) == 0.25f);
    // From 1.5 a step of 1: half a leg at 1, then the other half of the step at 0.5.
    CHECK(near(pacedStep(pace, false, 1.5f, 1), 0.75f));
    // Past the path's end its last leg's pace is kept; closed, the closing leg's.
    CHECK(near(pacedStep(pace, false, 2.5f, 2), 1) && near(pacedStep(pace, true, 3.5f, 1), 0.31623f));

    // A leg of two points: the ends' tangents made by reflecting, the
    // curve at the middle the points' mean; past the last point, done there.
    SolPath leg;
    leg.points = {{0, 0, 4}, {3, 0, 8}};
    PathSample s = samplePath(leg, 0, 0, 0.5f, false);
    CHECK(!s.done && near3(s.at, 1.5f, 0, 6) && near3(s.tangent, 3, 0, 4));
    s = samplePath(leg, 0, 0, 1, false);
    CHECK(s.done && near3(s.at, 3, 0, 8));
    // Closed, the last point is a leg's start, and never done; from a later
    // start, less the point before it.
    s = samplePath(leg, 2, 0, 1, false);
    CHECK(!s.done && near3(s.at, 3, 0, 8));
    s = samplePath(bent, 0, 2, 0, true);
    CHECK(!s.done && near3(s.at, 0, 0, 5));

    // Straight down, right is x, up z; otherwise across y.
    CameraFrame f = lookAlong({1, 2, 3}, {0, -2, 0});
    CHECK(near3(f.forward, 0, -1, 0) && near3(f.right, 1, 0, 0) && near3(f.up, 0, 0, 1) && near3(f.at, 1, 2, 3));
    f = lookAlong({0, 0, 0}, {0, 0, 5});
    CHECK(near3(f.right, 1, 0, 0) && near3(f.up, 0, 1, 0));

    // A at the origin facing +z, B 10 along it; the eye's offset (1, 2,
    // 0) in A's axes is the same in the world's.
    const CameraObject objects = [](int32_t id, Vec3 &at, Vec3 &forward) {
        if (id != 1 && id != 2)
            return false;
        at = {0, 0, id == 1 ? 0.0f : 10.0f};
        forward = {0, 0, 1};
        return true;
    };
    Cineractive d(7);
    CHECK(d.holding() && d.script() == 7 && !d.take(7));
    d.shotBetween(1, 2, objects);
    d.eyeOffset({1, 2, 0}, true, objects);
    d.step(0.1f, objects);
    CHECK(d.done() && near3(d.camera().at, 1, 2, 0) && near3(d.camera().forward, -0.09759f, -0.19518f, 0.97590f));
    // Another script's taking it lets the first go unlet; an object not there leaves the shot.
    CHECK(d.take(9) && d.script() == 9);
    d.shotBetween(1, 3, objects);
    d.step(0.1f, objects);
    CHECK(near3(d.camera().at, 1, 2, 0) && d.release() == 9 && d.release() == 0);

    // Cleared from dark over 2 seconds after half a second, the script
    // waiting for it let on once it's gone past clear.
    ScreenFade fade;
    fade.start(false, 2, 0.5f, false, 7);
    CHECK(fade.step(0.25f) == 0 && fade.step(0.25f) == 0 && near(fade.alpha, 1) && fade.delay == 0);
    CHECK(fade.step(1) == 0 && near(fade.alpha, 0.5f) && fade.step(1) == 0 && fade.state == 2);
    CHECK(fade.step(1) == 7 && fade.state == 0);
    // Darkened, it stays dark.
    fade.start(true, 1, 0, true, 0);
    CHECK(fade.step(0.5f) == 0 && fade.step(0.5f) == 0 && near(fade.alpha, 1) && fade.step(0.5f) == 0);
    CHECK(fade.state == 1 && fade.alpha == 1);
    fade.clear();
    CHECK(fade.state == 0 && fade.alpha == 0);

    // The camera's line, read back; then six passes compared: chasing,
    // a cinematic of two shots, the second's start at a drop of the eye's
    // progress, chasing again. The native's second shot is 0.6 off at its
    // start and never done; its first pass's field of view another.
    TracedCamera c;
    c.director = true;
    c.progress = 0.5f;
    c.at = {1, 2, 3};
    c.fov = 0.75f;
    CHECK(traceCameraLine(c) == "camera director 1 progress 0.5 done 0 at 1 2 3 forward 0 0 1 up 0 1 0 fov 0.75");
    const auto passes = [&](bool native) {
        std::string out;
        for (int pass = 1; pass <= 6; ++pass) {
            TracedCamera k;
            k.director = pass >= 2 && pass <= 5;
            k.progress = pass == 3 ? 0.5f : pass == 4 ? 0.1f : pass == 5 ? 1.0f : 0.0f;
            k.done = pass == 5 && !native;
            k.at = {k.director ? float(pass - 1) : 0.0f, pass == 4 && native ? 0.6f : 0.0f, 0};
            k.fov = pass == 1 && native ? 0.5f : 0.75f;
            out += traceCameraLine(k) + "\npass " + std::to_string(pass) + " 0.1\n";
        }
        return readTrace(out);
    };
    const InterfaceTrace hosted = passes(false);
    CHECK(hosted.cameras.size() == 6 && hosted.cameras.at(3).progress == 0.5f && hosted.cameras.at(5).done);
    CHECK(hosted.cameras.at(4).at[0] == 3 && hosted.cameras.at(2).director && !hosted.cameras.at(6).director);
    const TraceComparison::Camera m = compareTraces(hosted, passes(true)).camera;
    CHECK(m.hostedEvents == (std::array<size_t, 4>{1, 1, 2, 1}) &&
          m.nativeEvents == (std::array<size_t, 4>{1, 1, 2, 0}));
    CHECK(m.sameEvents == (std::array<size_t, 4>{1, 1, 2, 0}) && m.firstApart == 5 && m.passes == 6);
    CHECK(m.held == 4 && m.heldNear == 3 && std::fabs(m.heldFurthest - 0.6) < 1e-6 && m.heldFurthestPass == 4);
    CHECK(m.chase == 2 && m.chaseNear == 2 && m.chaseFurthest == 0 && m.sameFov == 5);
}

void testChase(const std::filesystem::path &) {
    // The mode's Properties, then a Setup event's over them; the angles' bounds in degrees.
    xml::Document doc;
    CHECK(!xml::read(R"(<Controls><CameraMode name="GameCamera"><Properties pivotRadius="2" positionSmoothing="4">)"
                     R"(<Position x="0" y="0.5" z="0"/></Properties><Events><SetupX><MODE_SET_PROPERTIES )"
                     R"(pivotRadius="3"><MinRotation p="-45" y="-90"/><MaxRotation p="30" y="90"/>)"
                     R"(</MODE_SET_PROPERTIES></SetupX></Events></CameraMode></Controls>)",
                     doc));
    ChaseSettings s = readChaseSettings(doc.root, "SetupX");
    CHECK(near(s.pivotRadius, 3) && near(s.positionSmoothing, 4) && near3(s.position, 0, 0.5f, 0));
    CHECK(near(s.minPitch, -0.785398f) && near(s.maxPitch, 0.523599f) && near(s.minYaw, -1.570796f));
    s = readChaseSettings(doc.root, "SetupY");
    CHECK(near(s.pivotRadius, 2) && near(s.minPitch, -1.22173f) && near(s.maxYaw, 3.14159f));

    // A yaw of a right angle looks along +x; a pitch of 30 degrees down.
    CameraFrame f = frameOfAngles(0, 1.5707963f, 0);
    CHECK(near3(f.forward, 1, 0, 0) && near3(f.right, 0, 0, -1) && near3(f.up, 0, 1, 0));
    f = frameOfAngles(0.5235988f, 0, 0);
    CHECK(near3(f.forward, 0, -0.5f, 0.866025f) && near3(f.up, 0, 0.866025f, 0.5f));

    // A ship at (10, 0, 0) facing +x, of sphere 4 and scales 1.5 and 0.5:
    // the eye 2 * 1.5 * 4 = 12 from the pivot, 4 * 0.5 * 0.5 = 1 above it.
    ChaseShip ship;
    ship.transform = {0, 0, -1, 0, 1, 0, 1, 0, 0, 10, 0, 0};
    ship.radius = 4;
    ship.cameraRadiusScale = 1.5f;
    ship.pivotRadiusScale = 0.5f;
    ChaseCamera c;
    CHECK(!c.started() && c.mode() == ChaseCamera::Mode::kFree);
    // Free, at no angles it looks along +z, whichever way the ship faces.
    c.step(0.1f, ship, {0, 0, 0}, s);
    CHECK(c.started() && near3(c.pivot(), 10, 1, 0) && near3(c.look(), 10, 1, 500));
    CHECK(near3(c.camera().at, 10, 1, -12) && near3(c.camera().forward, 0, 0, 1));
    // A move inside the dead zone doesn't turn it; the pitch is held at 70 degrees.
    c.turn(10, 0, 0.01f, 2, s);
    c.turn(1, 1, 0.01f, 2, s);
    CHECK(near(c.yaw(), 0.1f) && c.pitch() == 0);
    c.turn(0, 200, 0.01f, 2, s);
    CHECK(near(c.pitch(), 1.22173f));
    c.setAngles(0, 0.1f);
    c.step(0.1f, ship, {0, 0, 0}, s);
    CHECK(near3(c.camera().at, 8.802f, 1, -11.94005f));
    // At its target, 100 along +z, the offsets are nothing and the look
    // goes 4 a second for 0.1 of the way from its last: 0.4 of it.
    c.setMode(ChaseCamera::Mode::kTarget);
    CHECK(c.pitch() == 0 && c.yaw() == 0);
    c.step(0.1f, ship, {10, 1, 100}, s);
    CHECK(near3(c.look(), 10, 1, 500) && near3(c.smoothLook(), 39.95002f, 1, 498.50125f));
    CHECK(near3(c.camera().at, 9.28034f, 1, -11.97840f));
    // Straight above, it is held at 70 degrees up; free again, those are its angles.
    c.step(0.1f, ship, {10, 101, 0}, s);
    c.setMode(ChaseCamera::Mode::kFree);
    CHECK(near(c.pitch(), -1.22173f) && near(c.yaw(), 0));

    // The game camera's part of the camera's line, read back.
    TracedCamera k;
    k.chase = 3;
    k.seconds = {0.05f, 0.25f};
    k.pitch = 0.25f;
    k.yaw = -0.5f;
    k.target = {1, 2, 3};
    k.ship = {1, 0, 0, 0, 1, 0, 0, 0, 1, 4, 5, 6};
    const std::string line = traceCameraLine(k);
    CHECK(line == "camera director 0 progress 0 done 0 at 0 0 0 forward 0 0 1 up 0 1 0 fov 0 chase 3 frames 2 "
                  "seconds 0.0500000007 0.25 angles 0.25 -0.5 target 1 2 3 ship 1 0 0 0 1 0 0 0 1 4 5 6");
    const InterfaceTrace t = readTrace(line + "\npass 1 0.1\n" + line + "\npass 2 0.1\n");
    const TracedCamera &back = t.cameras.at(1);
    CHECK(back.chase == 3 && back.seconds == k.seconds && back.pitch == 0.25f && back.yaw == -0.5f);
    CHECK(back.target == k.target && back.ship == k.ship);
    // The first pass of the chase camera's apart.
    std::map<uint64_t, TracedCamera> native = t.cameras;
    native[2].at = {0, 0.6f, 0};
    const TraceComparison::Camera m = compareCameraTraces(t.cameras, native, 2);
    CHECK(m.chase == 2 && m.chaseNear == 1 && m.chaseApart == 2);
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.game", {
                                                                  {"the world", testWorld},
                                                                  {"the campaign's first mission", testCampaign},
                                                                  {"a mission played", testPlay},
                                                                  {"timers", testTimers},
                                                                  {"the objects' state", testObjects},
                                                                  {"the interface's trace", testTrace},
                                                                  {"what isn't answered", testUnanswered},
                                                                  {"the map's paths", testPaths},
                                                                  {"the cinematics' camera", testCamera},
                                                                  {"the game camera", testChase},
                                                                  {"a craft's motion", testMotion},
                                                                  {"the engines and the approach", testApproach},
                                                                  {"flight", testFlight},
                                                                  {"the orbit", testOrbit},
                                                                  {"the warp", testWarp},
                                                                  {"orders, places and shots", testOrders},
                                                                  {"the ids", testIds},
                                                                  {"spawns, teams and the gone", testSpawn},
                                                                  {"the throttle", testThrottle},
                                                                  {"the fight's slots and strengths", testFight},
                                                              });
