// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests: the computer sides: their orders, field work, rivals and groups.
//
//   reluva-tests newworlds.unit.ai

#include "engines/newworlds/game/ai_sides.h"
#include "common/maths.h"
#include "engines/newworlds/formats/arf.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/game/briefing_data.h"
#include "engines/newworlds/render/model_render.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/field_work.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/game/repairs.h"
#include "engines/newworlds/game/research.h"
#include "engines/newworlds/game/script_effects.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/ui/front_end.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/game/ground.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/game/placement.h"
#include "engines/newworlds/game/model_pose.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/render/rasterizer.h"
#include "engines/newworlds/render/star_system.h"
#include "engines/newworlds/game/start_data.h"
#include "engines/newworlds/game/world.h"

#include "tests/engines/newworlds/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <numeric>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::newworlds;
using namespace reluva::newworlds::testing;

namespace {

void testAiSides() {
    // F1 on an open plain as big as its map: the Klingon colony and the
    // Taubat placed, stances as the mission sets them, an assault sent.
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(128 * 128, 1);
    World w(t);
    AiSides ai("F1", 0, w);
    ai.start();
    int kli = 0;
    int taubat = 0;
    int mine = 0;
    for (const Unit &u : w.units())
        kli += u.slot == 1, taubat += u.slot == 3, mine += u.slot == 0;
    CHECK(kli > 10 && taubat > 10 && mine == 0);
    CHECK(w.stance(1, 0) == 3 && w.stance(0, 1) == 2 && w.stance(3, 0) == 2);
    CHECK(ai.slotsNamed("klingon") == std::vector<int>{1} && ai.slotsNamed("taubat") == std::vector<int>{3});
    CHECK(ai.slotsNamed("metar") == std::vector<int>{5} && ai.raceOf(3) == 'T');
    auto first = ai.observe({});
    auto has = [&](const std::vector<ScriptEvent> &ev, const std::string &what, int n) {
        return std::any_of(ev.begin(), ev.end(), [&](const ScriptEvent &e) {
            return e.kind == "count" && e.args.size() == 2 && e.args[0] == what &&
                   (n < 0 || e.args[1] == std::to_string(n));
        });
    };
    CHECK(has(first, "klingon-hub", 1) && has(first, "taubat-house", -1) && has(first, "taubat-colony", -1));
    CHECK(ai.observe({}).empty()); // nothing changed
    CHECK(!ai.order("klingon", "no-such-order"));
    // (An assault runs only while its target side has anything: a
    // Federation building far off.)
    spawnObject(w, 0, 'F', *combatType(23), 60 * kTile, 100 * kTile, {});
    CHECK(ai.order("klingon", "initial-assault-one"));
    const auto running = ai.running();
    CHECK(std::count(running.begin(), running.end(), "initial-assault-one") == 1);
    ai.advance(1.0);
    // (A mode 3 assault: its two tanks put at its waypoint at once, the
    // ground order kind 3, not driven there.)
    const float wayX = 179.0f / 8 * 16384;
    const float wayY = 396.0f / 8 * 16384;
    int there = 0;
    for (const Unit &u : w.units())
        there += u.slot == 1 && u.type == 10 && maths::hypot(u.x - wayX, u.y - wayY) < 4000;
    CHECK(there == 2);
    // An assault doesn't read its message: an abort is a trigger too.
    CHECK(ai.order("klingon", "abort initial-assault-one"));
    ai.advance(1.0);
    const auto after = ai.running();
    CHECK(std::count(after.begin(), after.end(), "initial-assault-one") >= 1);
    ai.stance("taubat", "hostile");
    CHECK(w.stance(3, 0) == 3 && w.stance(0, 3) == 2);
    // The Klingons' named builds start armed: the construction yard's site
    // goes up at 60 script seconds, 48 s (not counted until it stands),
    // free to them.
    const Economy *kliEco = ai.colony(1);
    CHECK(kliEco && !ai.colony(0) && !ai.colony(3));
    const Stock before = kliEco->stock();
    auto yardSite = [&]() -> const Unit * {
        for (const Unit &u : w.units())
            if (u.slot == 1 && u.name == "construction-yard")
                return &u;
        return nullptr;
    };
    for (int i = 0; i < 45; ++i) // (2 s gone already)
        ai.advance(1.0);
    CHECK(!yardSite());
    ai.advance(2.0);
    CHECK(yardSite() && yardSite()->built < 1 && !has(ai.observe({}), "klingon-construction-yard", -1));
    CHECK(kliEco->stock() == before);
    for (int i = 0; i < 200 && yardSite()->built < 1; ++i)
        ai.advance(1.0);
    CHECK(yardSite()->built >= 1 && has(ai.observe({}), "klingon-construction-yard", 1));
    // Destroyed, it's built again (a named build keeps its building).
    const int firstYard = yardSite()->id;
    Unit gone = *yardSite();
    w.remove(firstYard);
    WorldEvent killed;
    killed.kind = WorldEvent::kDestroyed;
    killed.what = gone;
    ai.observe({killed});
    ai.advance(2.0);
    CHECK(yardSite() && yardSite()->id != firstYard && yardSite()->built < 1);
    // A group the side has no idle units for waits for its vehicle yard
    // (built at 180 s) to make them, then sets off.
    std::vector<int> tanks;
    for (const Unit &u : w.units())
        if (u.slot == 1 && u.type == 10)
            tanks.push_back(u.id);
    for (int id : tanks)
        w.remove(id);
    CHECK(ai.order("klingon", "assault-random1"));
    ai.advance(1.0);
    auto kliTanks = [&] {
        int n = 0;
        for (const Unit &u : w.units())
            n += u.slot == 1 && u.type == 10;
        return n;
    };
    const int tanksBefore = kliTanks();
    bool made = false;
    for (int i = 0; i < 1500 && !made; ++i) {
        ai.advance(1.0);
        made = kliTanks() > tanksBefore;
    }
    CHECK(made && kliEco->stock() == before);
    for (int i = 0; i < 4; ++i)
        ai.advance(0.5), w.advance(0.5);
    bool off = false;
    for (const Unit &u : w.units())
        off = off || (u.slot == 1 && u.type == 10 && u.moving());
    CHECK(off);

    // A named build whose own building already stands on its spot keeps
    // it rather than building another, and rebuilds it once it's gone.
    {
        World w3(t);
        AiSides ai3("F1", 0, w3);
        ai3.start();
        const int yard = spawnObject(w3, 1, 'K', *combatType(53), 181.0f / 8 * 16384, 186.0f / 8 * 16384, {});
        for (int i = 0; i < 62; ++i)
            ai3.advance(1.0);
        int yards = 0;
        for (const Unit &u : w3.units())
            yards += u.slot == 1 && u.name == "construction-yard";
        CHECK(yards == 1 && w3.unit(yard));
        WorldEvent yardGone;
        yardGone.kind = WorldEvent::kDestroyed;
        yardGone.what = *w3.unit(yard);
        w3.remove(yard);
        ai3.observe({yardGone});
        ai3.advance(2.0);
        yards = 0;
        for (const Unit &u : w3.units())
            yards += u.slot == 1 && u.name == "construction-yard";
        CHECK(yards == 1);
    }

    // The first assault reaches the Federation colony and fights it: shots
    // both ways (the player's tanks told to fight them: neutral, they'd
    // answer only once hit), the losses reported as the scripts name them.
    World w2(t);
    AiSides ai2("F1", 0, w2);
    ai2.start();
    w2.setStance(0, 1, 3);
    const float hubX = 218.0f / 8 * 16384;
    const float hubY = 438.0f / 8 * 16384;
    const int hub = spawnObject(w2, 0, 'F', *combatType(23), hubX, hubY, {}, {}, true);
    for (int i = 0; i < 4; ++i)
        spawnObject(w2, 0, 'F', *combatType(8), hubX - 8000 + float(i) * 2500, hubY - 6000, {}, {}, true);
    for (const char *o : {"initial-assault-one", "initial-assault-two", "initial-assault-three"})
        CHECK(ai2.order("klingon", o));
    bool kliFired = false;
    bool fedFired = false;
    std::vector<ScriptEvent> heard;
    for (int i = 0; i < 6000 && !(kliFired && fedFired && !heard.empty()); ++i) {
        ai2.advance(0.1);
        w2.advance(0.1);
        const auto events = w2.takeEvents();
        for (const WorldEvent &e : events)
            if (e.kind == WorldEvent::kShot) {
                kliFired = kliFired || e.fromSlot == 1;
                fedFired = fedFired || e.fromSlot == 0;
            }
        for (const ScriptEvent &e : ai2.observe(events))
            if (e.kind == "destroyed")
                heard.push_back(e);
    }
    CHECK(kliFired && fedFired && !heard.empty());
    CHECK(w2.unit(hub) ||
          std::any_of(heard.begin(), heard.end(), [](const ScriptEvent &e) { return e.args[0] == "colony-hub"; }));
}

void testFieldWork() {
    // F1 on an open plain: the Taubat placed, the Federation's science
    // vehicle and armed APC by them, its hub and sickbay by the colony.
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(128 * 128, 1);
    World w(t);
    AiSides ai("F1", 0, w);
    ai.start();
    auto at = [](int a, int b) { return std::pair<float, float>{float(b) / 8 * 16384, float(a) / 8 * 16384}; };
    std::map<std::string, std::pair<int, int>> sites{{"temple", {332, 152}}};
    auto find = [&](const std::string &label) {
        for (const Unit &u : w.units())
            if (u.label == label)
                return u.id;
        return 0;
    };
    const int mine = find("taubat-mine");
    const int temple = find("taubat-temple");
    const int colony = find("taubat-colony");
    CHECK(mine && temple && colony);
    CHECK(w.unit(temple)->kind.model == "geo/bad/tt.geo");
    const auto [hx, hy] = at(438, 218);
    spawnObject(w, 0, 'F', *combatType(23), hx, hy, {}, {}, true);
    const int sickbay = spawnObject(w, 0, 'F', *combatType(123), hx + 16000, hy, {}, {}, true);
    FieldWork fw("F1", 0, w, sites);
    fw.placeOfficers();
    CHECK(fw.officers().size() == 5);
    // Each officer wears its own face from the race's list (C1's Bellah 14).
    {
        const auto c1 = officers("C1", 0);
        CHECK(!c1.empty() && std::string(c1[0]->name) == "Bellah" && c1[0]->face == 14);
    }
    std::set<std::string> wanted{"scan-started science taubat-mine",
                                 "scanned science taubat-mine",
                                 "scanned strong-medical taubat-colony",
                                 "entered taubat-temple",
                                 "captured taubat-temple",
                                 "held temple 10",
                                 "vacated taubat-temple"};
    auto handled = [&](const ScriptEvent &e) {
        std::string s = e.kind;
        for (const auto &a : e.args)
            s += " " + a;
        return wanted.count(s) > 0;
    };
    std::vector<std::string> heard;
    auto run = [&](double seconds) {
        for (int i = 0; i < int(seconds * 10); ++i) {
            ai.advance(0.1);
            w.advance(0.1);
            for (const ScriptEvent &e : fw.advance(0.1, handled)) {
                std::string s = e.kind;
                for (const auto &a : e.args)
                    s += " " + a;
                heard.push_back(s);
            }
        }
    };
    auto heardIt = [&](const std::string &s) { return std::find(heard.begin(), heard.end(), s) != heard.end(); };
    // A weak science scan of the mine: started after 1 s, done after 10 s more.
    const auto [mx, my] = at(392, 206);
    const int sci = spawnObject(w, 0, 'F', *combatType(62), mx, my, {}, {}, true);
    CHECK(FieldWork::canScan(*w.unit(sci)) && !fw.strong(sci, FieldWork::kMedical));
    CHECK(fw.scan(sci, mine, FieldWork::kScience));
    run(3);
    CHECK(heardIt("scan-started science taubat-mine") && !heardIt("scanned science taubat-mine"));
    CHECK(fw.status(sci) == "SCANNING");
    run(10);
    CHECK(heardIt("scanned science taubat-mine"));
    // The doctor aboard (Kowalski, medical, skill 0.5) makes a medical scan strong.
    w.unit(sci)->x = hx + 16000 - 5000, w.unit(sci)->y = hy;
    fw.cancel(sci);
    CHECK(fw.board(sci) >= 1 && fw.strong(sci, FieldWork::kMedical) && !fw.strong(sci, FieldWork::kScience));
    const auto [cx, cy] = at(326, 176);
    w.unit(sci)->x = cx, w.unit(sci)->y = cy - 10000;
    CHECK(fw.scan(sci, colony, FieldWork::kMedical));
    run(13);
    CHECK(heardIt("scanned strong-medical taubat-colony"));
    // A scan no one wants: the "nothing" reply.
    heard.clear();
    const int house = find("taubat-colony-1");
    CHECK(house && fw.scan(sci, house, FieldWork::kEngineering));
    run(6);
    CHECK(heardIt("scanned-nothing engineering"));
    fw.cancel(sci);
    // The temple taken: fired on to 80 %, the team in for 16.8 s, then held.
    const auto [tx, ty] = at(338, 150);
    const int apc = spawnObject(w, 0, 'F', *combatType(56), tx, ty - 15000, {}, {}, true);
    CHECK(FieldWork::canCapture(*w.unit(apc)) && !FieldWork::canCapture(*w.unit(sci)));
    CHECK(!fw.capture(sci, temple) && !fw.capture(apc, sickbay) && fw.capture(apc, temple));
    for (int i = 0; i < 600 && fw.status(apc) == "ATTACKING"; ++i)
        run(0.1);
    CHECK(w.unit(temple) && w.unit(temple)->hp <= w.unit(temple)->maxHp * 0.8f);
    run(15);
    CHECK(fw.heldBy(temple) == -1 && !heardIt("entered taubat-temple"));
    run(18);
    CHECK(fw.heldBy(temple) == 0 && w.unit(temple)->hp == w.unit(temple)->maxHp);
    CHECK(heardIt("entered taubat-temple") && heardIt("held temple 10") && heardIt("captured taubat-temple"));
    // The temple is all of its side's colony: held, the share is whole.
    CHECK(w.unit(temple)->heldBy == 0 && heardIt("captured taubat-temple 100"));
    // Its plan held from the dock on (STNW.exe 0x5caf60, 0x5fe4c9): a move
    // given it is kept, not driven, the last of two; the hold ends, the
    // team comes out, and then it goes.
    CHECK(w.ordersHeld(apc));
    const float ax = w.unit(apc)->x;
    const float ay = w.unit(apc)->y;
    w.moveTo(apc, ax + 30000, ay);
    w.moveTo(apc, ax, ay - 20000);
    CHECK(w.stopAsked(apc) && !w.unit(apc)->moving() && fw.heldBy(temple) == 0);
    run(0.2);
    CHECK(fw.heldBy(temple) == -1 && heardIt("vacated taubat-temple") && w.unit(temple)->heldBy == -1);
    CHECK(!w.ordersHeld(apc) && w.unit(apc)->moving() && w.unit(apc)->path.back().second < ay - 10000);

    // A Klingon player's scan and capture of a building no raid of theirs
    // watches (K1's Taubat hangar): heard as the Federation's are.
    World kw(t);
    AiSides kai("K1", 1, kw);
    kai.start();
    kw.setStance(3, 1, 2); // (the Taubat leave the scout be)
    FieldWork kfw("K1", 1, kw, {});
    int hangar = 0;
    for (const Unit &u : kw.units())
        if (u.label == "taubat-hangar")
            hangar = u.id;
    CHECK(hangar != 0);
    const auto [gx, gy] = at(368, 119);
    const int scout = spawnObject(kw, 1, 'K', *combatType(37), gx, gy - 12000, {}, {}, true);
    std::vector<std::string> kheard;
    auto anyScanOrHold = [](const ScriptEvent &e) { return e.kind == "scanned" || e.kind == "captured"; };
    auto krun = [&](double seconds) {
        for (int i = 0; i < int(seconds * 10); ++i) {
            kw.advance(0.1);
            for (const ScriptEvent &e : kfw.advance(0.1, anyScanOrHold))
                kheard.push_back(e.kind + " " + (e.args.empty() ? "" : e.args.back()));
        }
    };
    auto kheardIt = [&](const std::string &s) { return std::find(kheard.begin(), kheard.end(), s) != kheard.end(); };
    CHECK(kfw.scan(scout, hangar, FieldWork::kScience));
    krun(12);
    CHECK(kheardIt("scan-started taubat-hangar") && kheardIt("scanned taubat-hangar"));
    kfw.cancel(scout);
    const int kapc = spawnObject(kw, 1, 'K', *combatType(40), gx, gy - 15000, {}, {}, true);
    CHECK(kfw.capture(kapc, hangar));
    krun(60);
    CHECK(kfw.heldBy(hangar) == 1 && kheardIt("entered taubat-hangar") && kheardIt("captured taubat-hangar"));
}

void testRivalsAndGroups() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(128 * 128, 1);
    auto said = [](const std::vector<ScriptEvent> &ev, const std::string &want) {
        return std::any_of(ev.begin(), ev.end(), [&](const ScriptEvent &e) {
            std::string s = e.kind;
            for (const auto &a : e.args)
                s += " " + a;
            return s == want;
        });
    };
    // A side's groups by class and its colony's size against its start:
    // F1's Taubat, a hangar (large) lost.
    {
        World w(t);
        AiSides ai("F1", 0, w);
        ai.start();
        int houses = 0;
        int hangar = 0;
        for (const Unit &u : w.units())
            if (u.slot == 3 && u.building) {
                houses += u.name == "taubat-house";
                if (u.name == "taubat-hangar")
                    hangar = u.id;
            }
        const auto first = ai.observe({});
        CHECK(houses > 0 && hangar && said(first, "count taubat-small-buildings " + std::to_string(houses)));
        CHECK(said(first, "colony-size taubat 100") && said(first, "count klingon-fighting-units 12"));
        WorldEvent gone;
        gone.kind = WorldEvent::kDestroyed;
        gone.what = *w.unit(hangar);
        w.remove(hangar);
        const auto after = ai.observe({gone});
        auto share = [](const std::vector<ScriptEvent> &ev, const char *kind) {
            for (const ScriptEvent &e : ev)
                if (e.kind == kind && e.args.size() == 2 && e.args[0] == "taubat")
                    return std::atoi(e.args[1].c_str());
            return -1;
        };
        const int lost = share(after, "colony-size");
        CHECK(lost > 0 && lost < 100 && share(after, "colony-total") == lost);
        // A house captured: out of its size (kind 8), still in its total (kind 9).
        for (const Unit &u : w.units())
            if (u.slot == 3 && u.name == "taubat-house") {
                w.unit(u.id)->heldBy = 0;
                break;
            }
        const auto held = ai.observe({});
        CHECK(share(held, "colony-size") < lost && share(held, "colony-total") == -1);
    }
    // The futile message goes where each raid sends it: J2's three hangar captures
    // to each other (not the destruction monitor), none of J4's.
    {
        auto hands = [](const char *mission, const char *name) {
            std::set<std::string> out;
            for (const Raid *r : raids(mission))
                if (std::string(r->name) == name)
                    for (const char *f : r->futile)
                        if (*f)
                            out.insert(f);
            return out;
        };
        CHECK(hands("J2", "kli-hangar-capture-objective") ==
              (std::set<std::string>{"fed-hangar-capture-objective", "rom-hangar-capture-objective"}));
        CHECK(hands("J2", "taubat-hangar-destruction-monitor").empty());
        CHECK(hands("J4", "kli-sci-blk-raid").empty() && hands("J4", "hostage-sci-blk-raid").empty());
    }
    // A rival's watch: J3's Klingon raid on a workshop is won when it's
    // destroyed, by anyone (80 ticks, then 480: 4 s and 24 s).
    {
        World w(t);
        AiSides ai("J3", 0, w);
        ai.start();
        FieldWork fw("J3", 0, w, {});
        int target = 0;
        for (const Unit &u : w.units())
            if (u.label == "raid-building-one")
                target = u.id;
        CHECK(target != 0);
        std::vector<ScriptEvent> heard;
        auto run = [&](double seconds) {
            for (int i = 0; i < int(seconds * 10); ++i) {
                auto ev = fw.advance(0.1, [](const ScriptEvent &) { return true; });
                heard.insert(heard.end(), ev.begin(), ev.end());
            }
        };
        run(1);
        w.remove(target);
        run(26);
        CHECK(!said(heard, "captured-by klingon raid-building-one"));
        run(3);
        CHECK(said(heard, "captured-by klingon raid-building-one"));
    }
}

// What the game itself leaves undone (exe.md#sides-and-combat,
// exe.md#building-placement): J4F's hub, in its shield field with Gage
// (security 1.0) inside, takes 0 from a Taubat tank's pulse of 6 (halved
// to 3, / 5), and the tank fires on at it all the same, its target choice
// weighing no damage; F3's and J2's Klingon artillery is ordered onto a
// spot their hub and construction yard hold, and waits there for good.
// The mission check counts both as waiting, not stuck.
void testWhatTheGameLeavesUndone() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    auto has = [](const std::vector<std::string> &lines, const std::string &start, const std::string &part) {
        return std::any_of(lines.begin(), lines.end(), [&](const std::string &l) {
            return l.rfind(start, 0) == 0 && l.find(part) != std::string::npos;
        });
    };
    {
        MissionSim j4("J4", 'F', t, map, 64, 64, MissionSim::placedColony("J4", 'F'));
        World &w = j4.world();
        int hub = 0;
        for (const Unit &u : w.units())
            if (u.slot == j4.playerSlot() && u.name == "colony-hub")
                hub = u.id;
        CHECK(hub != 0);
        if (!hub)
            return;
        // Of the player's colony only the hub and its field's generators
        // left (the check's idle player loses the rest early on).
        std::vector<int> ours;
        for (const Unit &u : w.units())
            if (u.slot == j4.playerSlot())
                ours.push_back(u.id);
        for (int id : ours) {
            Unit &u = *w.unit(id);
            if (u.name != "colony-hub" && u.name != "shield-generator" && u.name != "power-generator")
                u.hp = 0;
        }
        const float hp = w.unit(hub)->hp;
        const int tank = spawnObject(w, 3, 'T', *combatType(111), w.unit(hub)->x - 12000, w.unit(hub)->y, {});
        CHECK(w.shotDamage(*w.unit(tank)) == 6 && w.hitDamage(*w.unit(tank), *w.unit(hub)) == 0);
        World bare(t);
        const int h = spawnObject(bare, 0, 'F', *combatType(23), 100000, 100000, {});
        const int k = spawnObject(bare, 3, 'T', *combatType(111), 112000, 100000, {});
        CHECK(bare.hitDamage(*bare.unit(k), *bare.unit(h)) == 6);
        // (The Taubat raid's tanks hold their fire: the field stands.)
        j4.advance(125, [&] {
            std::vector<int> raid;
            for (const Unit &u : w.units())
                if (u.slot == 3 && u.id != tank && !u.holdFire)
                    raid.push_back(u.id);
            for (int id : raid)
                w.unit(id)->holdFire = true;
            // (Kept where it was put: a Taubat group still gathering would
            // take it, idle, as one of its own.)
            if (Unit *k = w.unit(tank); k && k->moving()) {
                w.setPath(tank, {});
                k->x = w.unit(hub)->x - 12000, k->y = w.unit(hub)->y;
            }
        });
        const Unit *k4 = w.unit(tank);
        CHECK(k4 && k4->target == hub && w.unit(hub)->hp == hp);
        const std::vector<std::string> p = j4.problems();
        CHECK(has(p, "waits: firing without effect, slot 3 taubat-tank", "on slot 0's colony-hub (as the game's"));
        CHECK(!has(p, "stuck: firing without effect", ""));
    }
    for (const auto &[mission, order] : {std::pair{"F3", "kli-npc-build-def-art"}, {"J2", "kli-npc-build-def-art1"}}) {
        MissionSim sim(mission, 'F', t, map, 64, 64, MissionSim::placedColony(mission, 'F'));
        sim.advance(140);
        const std::vector<std::string> p = sim.problems();
        CHECK(has(p, "waits: build never placed, as the game's", std::string("): ") + order + " ["));
        CHECK(!has(p, "stuck: build never placed", ""));
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("newworlds.unit.ai",
           {
               {"ai sides", [](const std::filesystem::path &) { testAiSides(); }},
               {"field work", [](const std::filesystem::path &) { testFieldWork(); }},
               {"rivals and groups", [](const std::filesystem::path &) { testRivalsAndGroups(); }},
               {"what the game leaves undone", [](const std::filesystem::path &) { testWhatTheGameLeavesUndone(); }},
           });
