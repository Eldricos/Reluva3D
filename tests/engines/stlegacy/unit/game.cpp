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

#include "emulation/x86/cpu.h"

#include "tests/engines/stlegacy/fixtures.h"
#include "tests/engines/stlegacy/mission_dlls.h"
#include "tests/support/test.h"

#include <algorithm>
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
    // ScriptInit's calls: +0x1d8, which nothing answers yet, then the
    // object found by its label, answered by its id.
    CHECK(c.unanswered.size() == 1 && c.unanswered.count(0x1d8));
    CHECK(std::find(log.begin(), log.end(), "ScriptInterface +0x344(\"second\") = 0x102") != log.end());
    const uint32_t myInt = host->variable("MY_INT");
    CHECK(myInt && host->value(myInt) == -1);
    CHECK(host->changedCount() == 1); // ALWAYS_EVALUATE, a dirty_int, from its making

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
                                                                  {"what isn't answered", testUnanswered},
                                                              });
