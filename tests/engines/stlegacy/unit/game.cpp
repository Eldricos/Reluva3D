// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: the native game's skeleton (game/), its
// world made from a map made up here, and a mission made up in machine
// code (mission_dlls.h) run a cycle at a time against the native
// interface: the variables, timers, rules and scripts as Legacy.exe runs
// them (0x419380).

#include "engines/stlegacy/game/game.h"
#include "engines/stlegacy/game/mission_host.h"
#include "engines/stlegacy/game/world.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/missions/interface_trace.h"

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
    CHECK(ship && ship->id == 0x101 && ship->mapIndex == 0 && ship->transform[0] == 1 && ship->transform[9] == 0);
    const GameObject *base = world.findLabel("second");
    CHECK(base && base->type == ObjectClass::kStarbase && base->odf == "base.odf" && base->team == 2);
    CHECK(!world.findLabel("First") && !world.findLabel(""));
    // A positive id is never an object's (0x485ec7): the made-up map's are.
    CHECK(!world.find(0x101) && !world.find(-5));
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
    // ScriptInit's calls: +0x1d8, team 1's first craft, none as the
    // made-up map's ids are positive, then the object found by its label,
    // answered by its id.
    CHECK(c.unanswered.empty());
    CHECK(std::find(log.begin(), log.end(), "ScriptInterface +0x1d8(0x1, 0x0) = 0x0") != log.end());
    CHECK(std::find(log.begin(), log.end(), "ScriptInterface +0x344(\"second\") = 0x102") != log.end());
    const uint32_t myInt = host->variable("MY_INT");
    CHECK(myInt && host->value(myInt) == -1);
    // ALWAYS_EVALUATE, a dirty_int, from its making; and the game's 25
    // variables of the teams and the band, set to 0 as the program's are
    // by the first pass (0x4031c0).
    CHECK(host->changedCount() == 26);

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
    // team's list keeping its place; a rock removed still counted.
    ask(h, 0x370, {kB});
    ask(h, 0x370, {kRock});
    CHECK(ask(h, 0x144, {kB}) == 0 && ask(h, 0x1d8, {1, 1}) == 0 && ask(h, 0x0c8, {kB}) == 0);
    CHECK(askReal(h, 0x138, {ids, ids + 4}) == 1e30f);
    CHECK(ask(h, 0x0f0, {1, textIn(h, "ship")}) == 1 && ask(h, 0x0f0, {1, textIn(h, "rock")}) == 1);
    CHECK(ask(h, 0x144, {kRock}) == 0);

    // +0x604: no record is set yet; +0x660: the options' Tutorial.
    CHECK(ask(h, 0x604, {kA, 1}) == 0);
    CHECK((ask(h, 0x660, {}) & 0xff) == 1);
    g.tutorial = false;
    CHECK((ask(h, 0x660, {}) & 0xff) == 0);
    // +0x094: the game's clock, moved on by each cycle.
    CHECK(askReal(h, 0x094, {}) == 0);
    g.cycle(0.25f);
    g.cycle(0.5f);
    CHECK(askReal(h, 0x094, {}) == 0.75f);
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
    CHECK(text.find("variable +0x028 0xffffffff\n") != std::string::npos);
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
    CHECK(near(float(c.furthest), 1));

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

// A made-up game for motion: makeObjectsGame's objects and a flyer, whose
// model's box is x 4 to 5, y 5 and z 6 to 7 (a triangle turned on its
// node), 50 long by its definition; the map's paths "way" and "spot".
std::filesystem::path makeMotionGame(const std::filesystem::path &tmp) {
    const std::filesystem::path game = makeGame(tmp);
    writeText(game / "odf" / "other" / "rock.odf", "classLabel = \"scrap\"\r\n");
    writeText(game / "odf" / "other" / "moon.odf", "classLabel = \"planet\"\r\n");
    writeText(game / "odf" / "ships" / "flyer.odf",
              "classLabel = \"Craft\"\r\nbaseName = \"hull\"\r\nrealLength = 50\r\n");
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
                       {"moon.odf", int32_t(kMoon), 1, "f", {0, 50, 0}}});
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

// A craft's motion, worked out by hand: its speed, the distance its mean
// speed gives, its facing, a path's points made for and its end.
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

    World w;
    SolPath way;
    way.points = {{0, 0, 4}, {3, 0, 8}};
    const std::vector<SolPath> paths = {way};
    o = GameObject();
    o.type = ObjectClass::kCraft;
    o.maxSpeed = 10;
    o.acceleration = 20;
    o.order.kind = CraftOrder::Kind::kPath;
    w.stepCraft(o, 0.25f, paths); // 0 to 5: 0.625
    CHECK(near(o.speed, 5) && near3(o.position(), 0, 0, 0.625f));
    w.stepCraft(o, 0.25f, paths); // 5 to 10: 1.875
    CHECK(near(o.speed, 10) && near3(o.position(), 0, 0, 2.5f));
    w.stepCraft(o, 0.25f, paths); // 2.5: 1.5 to the first point, 1 on to the second
    CHECK(o.order.point == 1 && near3(o.position(), 0.6f, 0, 4.8f) && near(o.transform[6], 0.6f));
    w.stepCraft(o, 0.25f, paths);
    CHECK(near3(o.position(), 2.1f, 0, 6.8f));
    w.stepCraft(o, 0.25f, paths); // past the last point: there, stopped, the order done
    CHECK(near3(o.position(), 3, 0, 8) && o.speed == 0 && o.order.kind == CraftOrder::Kind::kNone);
    // Slowing to a lower top speed at the same rate; none given holds it.
    o.speed = 10;
    o.maxSpeed = 4;
    o.order.kind = CraftOrder::Kind::kPath;
    o.order.point = 0;
    w.stepCraft(o, 0.25f, paths);
    CHECK(near(o.speed, 5));
    o.maxSpeed = -1;
    w.stepCraft(o, 0.25f, paths);
    CHECK(near(o.speed, 5));

    // Points along a path, by its length: 5 then 5.
    SolPath bent;
    bent.points = {{0, 0, 0}, {3, 4, 0}, {3, 4, 5}};
    CHECK(near3(pointAlong(bent, 0.25f), 1.5f, 2, 0) && near3(pointAlong(bent, 0.75f), 3, 4, 2.5f));
    CHECK(near3(pointAlong(bent, 2), 3, 4, 5) && near3(pointAlong(SolPath(), 0.5f), 0, 0, 0));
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

    // +0x2b8: only a craft under the mission's orders, along a path found.
    ask(h, 0x2b8, {kFlyer, textIn(h, "way"), 0});
    CHECK(flyer->order.kind == CraftOrder::Kind::kNone);
    CHECK(ask(h, 0x21c, {kFlyer, 1}) == kFlyer);
    ask(h, 0x2b8, {kFlyer, textIn(h, "nowhere"), 0});
    CHECK(flyer->order.kind == CraftOrder::Kind::kNone);
    ask(h, 0x2b8, {kFlyer, textIn(h, "way"), 1});
    CHECK(flyer->order.kind == CraftOrder::Kind::kPath && flyer->order.type == 0x2d && flyer->order.path == 0);
    // +0x3e0: a top speed and twice it the acceleration; not a rock's.
    ask(h, 0x3e0, {kFlyer, bits(8.0f)});
    ask(h, 0x3e0, {kRock, bits(8.0f)});
    CHECK(flyer->maxSpeed == 8 && flyer->acceleration == 16 && w.find(int32_t(kRock))->maxSpeed == 0);
    g.cycle(0.5f); // 0 to 8: 2 on, towards (0, 0, 4) from (20, 0, 0)
    CHECK(near(flyer->speed, 8) && near3(flyer->position(), 18.03884f, 0, 0.39223f) &&
          near(flyer->transform[6], -0.98058f));
    // +0x3a4: put at the path's first point; +0x3a0 at its nth, one it hasn't leaving it.
    ask(h, 0x3a4, {kFlyer, textIn(h, "spot")});
    CHECK(near3(flyer->position(), 10, 0, 0) && flyer->speed == 0);
    ask(h, 0x3a0, {kFlyer, textIn(h, "way"), 1});
    CHECK(near3(flyer->position(), 3, 0, 8));
    ask(h, 0x3a0, {kFlyer, textIn(h, "way"), 2});
    CHECK(near3(flyer->position(), 3, 0, 8));
    // +0x3bc and +0x3b8: turned to face a path's first point, and an object.
    ask(h, 0x3bc, {kFlyer, textIn(h, "spot")});
    CHECK(near(flyer->transform[6], 7.0f / std::sqrt(113.0f)) && near(flyer->transform[8], -8.0f / std::sqrt(113.0f)));
    ask(h, 0x3b8, {kFlyer, kBase});
    CHECK(near(flyer->transform[6], -0.6f) && near(flyer->transform[8], 0.8f));
    // +0x2b4: towards an object, stopping there.
    ask(h, 0x2b4, {kFlyer, kBase, 0});
    CHECK(flyer->order.kind == CraftOrder::Kind::kObject && flyer->order.type == 5);
    for (int i = 0; i < 4; ++i)
        g.cycle(0.5f);
    CHECK(near3(flyer->position(), 0, 0, 12) && flyer->speed == 0);

    // +0x44c: a team's value, given back; a team past the nine not answered.
    CHECK(ask(h, 0x44c, {8, 1, 1}) == 1 && ask(h, 0x44c, {2, 3, 7}) == 7);
    CHECK(h.counts().unanswered.count(0x44c) == 0);
    ask(h, 0x44c, {9, 1, 1});
    CHECK(h.counts().unanswered.count(0x44c) == 1);

    // +0x4f4: a shot along a path at an object: done the cycle its speed's
    // seconds reach 1, kept until the next; +0x524(0) makes one that never is.
    CHECK(ask(h, 0x4f4, {0, textIn(h, "nowhere"), bits(0.5f), kA}) == 0 && !g.shot().active);
    CHECK(ask(h, 0x4f4, {0, textIn(h, "way"), bits(0.5f), 0x80000009u}) == 0 && !g.shot().active);
    CHECK(ask(h, 0x4f4, {0, textIn(h, "way"), bits(0.5f), kA}) == 1 && g.shot().active);
    std::array<float, 3> eye;
    std::array<float, 3> target;
    CHECK(g.shotView(eye, target) && near3(eye, 0, 0, 4) && near3(target, 0, 0, 0));
    g.cycle(1.0f);
    CHECK(h.value(h.variable("isCineractiveDone")) == 0 && g.shotView(eye, target) && near3(eye, 1.5f, 0, 6));
    g.cycle(1.0f);
    CHECK(h.value(h.variable("isCineractiveDone")) == 1 && g.shot().done);
    g.cycle(1.0f);
    CHECK(h.value(h.variable("isCineractiveDone")) == 1);
    CHECK(ask(h, 0x4f4, {0, textIn(h, "way"), bits(0.5f), kA}) == 1 && ask(h, 0x524, {0}) != 0);
    for (int i = 0; i < 3; ++i)
        g.cycle(1.0f);
    CHECK(h.value(h.variable("isCineractiveDone")) == 0 && near(g.shot().progress, 1));
    // +0x4ac and +0x4d4: there's no sound, so music starts and no speech plays.
    CHECK(ask(h, 0x4ac, {textIn(h, "music.ogg")}) == 1 && ask(h, 0x4d4, {3}) == 1);
    CHECK(h.counts().faults == 0);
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
                                                                  {"a craft's motion", testMotion},
                                                                  {"orders, places and shots", testOrders},
                                                              });
