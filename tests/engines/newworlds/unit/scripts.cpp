// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests: the mission scripts and what they react to.
//
//   reluva-tests newworlds.unit.scripts

#include "engines/newworlds/game/ai_sides.h"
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

void testMissionScripts() {
    std::vector<MissionScript> s;
    CHECK(!parseMissionScripts("mission T F\nsite base 8 16\nobjective 5\nobjective 6 hidden\nlose 9 destroyed hub\n"
                               "on built-all yard*2 gen|adv\n  say command \"Built at {site:base}.\"\n  complete 5\n"
                               "  reveal 6\n  timer t 10\non timer t\n  complete 6\non all-completed\n  win\n",
                               s));
    CHECK(s.size() == 1 && s[0].sites.at("base") == std::make_pair(8, 16) && s[0].objectives.size() == 2);
    MissionRun run(s[0], nullptr);
    CHECK(run.objectiveState(6) == MissionRun::State::kHidden);
    CHECK(run.fire({"built", {"yard"}}).empty() && run.fire({"built", {"adv"}}).empty());
    auto out = run.fire({"built", {"yard"}}); // the second yard: all built
    CHECK(out.size() == 3 && out[0].text == "Built at <008:016>." && out[0].sender == "Command");
    CHECK(out[1].kind == MissionRun::Output::kCompleted && out[2].kind == MissionRun::Output::kRevealed);
    // (Script seconds: 0.8 s each.)
    CHECK(!run.finished() && run.nextTimer() == 8);
    out = run.advance(8);
    CHECK(run.won() && out.back().kind == MissionRun::Output::kWon);
    MissionRun lost(s[0], nullptr);
    CHECK(lost.fire({"destroyed", {"hub"}}).back().kind == MissionRun::Output::kLost && lost.finished());
    CHECK(bool(parseMissionScripts("mission T F\non start\n  frobnicate\n", s)));
    // A move needs its group and points; events are the known kinds, with
    // their arguments (a misspelt one would wait for ever).
    CHECK(bool(parseMissionScripts("mission T F\non start\n  move\n", s)));
    CHECK(bool(parseMissionScripts("mission T F\non start\n  move tug loop\n", s)));
    CHECK(bool(parseMissionScripts("mission T F\non destroy hub\n  win\n", s)));
    CHECK(bool(parseMissionScripts("mission T F\non destroyed\n  win\n", s)));
    CHECK(bool(parseMissionScripts("mission T F\nlose 9 scanned science\n", s)));
    CHECK(bool(parseMissionScripts("mission T F\non count tank = 3\n  win\n", s)));
    CHECK(!parseMissionScripts("mission T F\non count tank >= 3\n  win\non start\n  move tug 1 2 loop\n", s));
    // Signals, counted; a random choice; actions for the game to carry out.
    // Handlers switched on and off by label; a fail that ends the mission
    // after its delay.
    CHECK(!parseMissionScripts(
        "mission T F\nobjective 1\non start\n  arm watch\non scanned science temple as watch dormant\n"
        "  complete 1\n  disarm guard\nfail 9 destroyed temple as guard\non all-completed\n  win\n",
        s));
    MissionRun sw(s[0], nullptr);
    CHECK(sw.fire({"scanned", {"science", "temple"}}).empty()); // still dormant
    sw.fire({"start", {}});
    sw.fire({"scanned", {"science", "temple"}});
    CHECK(sw.won());
    CHECK(!parseMissionScripts("mission T F\nobjective 1\nfail 9 destroyed temple\non destroyed temple\n"
                               "  say command \"Gone.\"\n",
                               s));
    MissionRun fl(s[0], nullptr);
    out = fl.fire({"destroyed", {"temple"}});
    CHECK(fl.failing() && !fl.finished() && out.size() == 2 && out[0].kind == MissionRun::Output::kFailing &&
          out[0].objective == 9 && out[1].text == "Gone.");
    CHECK(fl.advance(15).empty() && fl.advance(1).back().kind == MissionRun::Output::kLost && fl.finished() &&
          !fl.won());
    // A monitor armed late sees the state as it is.
    CHECK(!parseMissionScripts("mission T F\nobjective 1\nobjective 2\non start\n  arm rich\n  arm yard\n"
                               "on stock nitrium 800 as rich dormant\n  complete 1\n"
                               "on built construction-yard as yard dormant\n  complete 2\n",
                               s));
    MissionRun late(s[0], nullptr);
    late.fire({"stock", {"nitrium", "900"}});
    late.fire({"built", {"construction-yard"}});
    CHECK(late.objectiveState(1) == MissionRun::State::kIncomplete);
    late.fire({"start", {}});
    CHECK(late.objectiveState(1) == MissionRun::State::kComplete &&
          late.objectiveState(2) == MissionRun::State::kComplete);
    // A walkthrough step waits on the timers that arm its handler, and no
    // longer: nothing waits for an event no off handler wants.
    CHECK(!parseMissionScripts("mission T F\nobjective 1\non start\n  timer wake 20\n  timer later 100\n"
                               "on timer wake\n  arm scan\non scanned science site as scan dormant\n  complete 1\n",
                               s));
    MissionRun walker(s[0], nullptr);
    double waited = -1;
    walker.walk({"start", {}}, waited);
    CHECK(waited == 0 && walker.waitsOnTimers({"scanned", {"science", "site"}}) &&
          !walker.waitsOnTimers({"built", {"x"}}));
    walker.walk({"scanned", {"science", "site"}}, waited);
    CHECK(waited == 16 && walker.objectiveState(1) == MissionRun::State::kComplete && walker.nextTimer() == 64);
    CHECK(bool(parseMissionScripts("mission T F\non start\n  arm nothing\n", s))); // no such label
    CHECK(bool(parseMissionScripts("mission T F\non start dormant\n  win\n", s))); // dormant needs a label
    CHECK(!parseMissionScripts("mission T F\nobjective 5\non start\n  signal hit\n  signal hit\n  timer t 5\n  stop t\n"
                               "  ai K assault-1\n  hostile taubat\n  give dilithium 100\n  random a b\n"
                               "on signal hit*2\n  complete 5\non all-completed\n  win\n",
                               s));
    MissionRun sig(s[0], nullptr);
    out = sig.fire({"start", {}});
    CHECK(sig.won() && sig.nextTimer() < 0);
    CHECK(std::count_if(out.begin(), out.end(),
                        [](const auto &o) { return o.kind == MissionRun::Output::kAi && o.sender == "K"; }) == 1);
    CHECK(std::count_if(out.begin(), out.end(), [](const auto &o) { return o.kind == MissionRun::Output::kStance; }) ==
          1);
    CHECK(bool(parseMissionScripts("  say command \"x\"\n", s)));
    // A sender's face, as the game's mail names it (sender:N).
    {
        std::vector<MissionScript> f;
        CHECK(!parseMissionScripts("mission T F\non start\n  say science:20 \"Scanning.\"\n  say command \"x\"\n", f));
        MissionRun r(f[0], nullptr);
        const auto said = r.fire({"start", {}});
        CHECK(said.size() == 2 && said[0].face == 20 && said[0].sender.rfind("Science", 0) == 0 && said[1].face == 0);
    }
    // Errors give the file and line: the line's own, an action's included.
    CHECK(parseMissionScripts("mission T F\n\non buil x\n", s, "scripts/t.nws").message ==
          "scripts/t.nws:3: unknown event buil");
    CHECK(parseMissionScripts("mission T F\non start\n  say command \"x\"\n  complete\n", s, "scripts/t.nws").message ==
          "scripts/t.nws:4: expected: complete <objective id>");
    CHECK(parseMissionScripts("mission T F\non start\n  frobnicate\n", s).message ==
          "mission script:3: unknown action frobnicate");
    // A count past what any script asks for, or not a number, is refused:
    // (a walkthrough has an event for each one counted.)
    for (const char *bad : {"yard*99999999999999999999", "yard*0", "yard*-1", "yard*x", "yard*", "gen|yard*100"})
        CHECK(parseMissionScripts(std::string("mission T F\non built-all ") + bad + "\n  win\n", s).message ==
              "mission script:2: expected: <name>*<count>, the count from 1 to 99");
    CHECK(parseMissionScripts("mission T F\non signal go*99999999999\n  win\n", s));
    CHECK(!parseMissionScripts("mission T F\non built-all yard*99 gen|adv*2\n  win\n", s));
    CHECK(!parseMissionScripts("mission T F\non start\n  win\n", s, "scripts/t.nws") && s[0].file == "scripts/t.nws" &&
          s[0].handlers[0].line == 2 && s[0].handlers[0].actions[0].line == 3);

    // Reluva's scripts all read, and each recorded mission's walkthrough
    // plays through without losing; those whose recordings reached the end
    // win.
    CHECK(missionScripts().size() >= 31);
    const MissionScript *generic = findMissionScript("generic", 'F');
    CHECK(generic != nullptr);
    CHECK(generic->file == "scripts/generic.nws" && findMissionScript("C4", 'F')->file == "scripts/c4.nws" &&
          findMissionScript("J1", 'K')->file == "scripts/j1-k.nws");
    for (const MissionScript &m : missionScripts()) {
        if (&m == generic)
            continue;
        MissionRun r(m, generic);
        for (const ScriptEvent &e : r.walkthrough()) {
            double stepWaited = 0;
            r.walk(e, stepWaited); // timers first while a timer has yet to arm its handler
        }
        // Time passes (two hours at most: some timers repeat for ever).
        for (double t = 0; !r.finished() && r.nextTimer() >= 0 && t < 7200; t += r.nextTimer())
            r.advance(r.nextTimer());
        const bool endsInWin = std::any_of(m.handlers.begin(), m.handlers.end(), [](const auto &h) {
            return std::any_of(h.actions.begin(), h.actions.end(), [](const auto &a) { return a.verb == "win"; });
        });
        if (r.finished() && !r.won())
            std::fprintf(stderr, "%s (%c) lost in its walkthrough\n", m.mission.c_str(), m.side);
        if (endsInWin && !r.won())
            std::fprintf(stderr, "%s (%c) didn't win its walkthrough\n", m.mission.c_str(), m.side);
        CHECK(!(r.finished() && !r.won()));
        CHECK(!endsInWin || r.won());
    }
    // And each armed fail lost: in a fresh run, its event (as the
    // walkthrough would give it) loses the mission within a minute.
    for (const MissionScript &m : missionScripts()) {
        if (&m == generic)
            continue;
        for (const MissionScript::Handler &h : m.handlers) {
            const bool fails = std::any_of(h.actions.begin(), h.actions.end(),
                                           [](const auto &a) { return a.verb == "lose" || a.verb == "fail"; });
            if (!fails || h.dormant || h.event.kind == "timer" || h.event.kind == "signal" ||
                h.event.kind == "built-all")
                continue;
            MissionRun r(m, generic);
            ScriptEvent ev = h.event;
            if (ev.kind == "count" && ev.args.size() == 3)
                ev.args = {ev.args[0], ev.args[2]};
            for (std::string &a : ev.args)
                if (a == "*")
                    a = "somewhere";
            r.fire(ev);
            for (double t = 0; !r.finished() && r.nextTimer() >= 0 && t < 60; t += r.nextTimer())
                r.advance(r.nextTimer());
            if (!(r.finished() && !r.won()))
                std::fprintf(stderr, "%s:%d: %s (%c): its fail doesn't lose\n", m.file.c_str(), h.line,
                             m.mission.c_str(), m.side);
            CHECK(r.finished() && !r.won());
        }
    }
    // The generic rules speak for any mission.
    MissionRun f1(*findMissionScript("F1", 'F'), generic);
    out = f1.fire({"mine-exhausted", {}, 404, 220});
    CHECK(out.size() == 1 && out[0].text == "The mine at 404, 220 has run out of minerals.");
    out = f1.fire({"built", {"vehicle-yard"}});
    CHECK(!out.empty() && out[0].text == "Vehicle yard finished.");
    // The game's spoken announcements; a building finished isn't one.
    CHECK(announcementFor({"built", {"construction-yard"}}, {}, 'F').empty());
    // A building's own clip as it's finished (exe.md#sounds), by type
    // id: the hubs and their upgrades the officers' 004, an upgrade its
    // base's, the Romulans' shield generator the Federation's; none for
    // a vehicle.
    CHECK(buildingFinishedClip(77) == "B_fcycom" && buildingFinishedClip(161) == "B_fcycom");
    CHECK(buildingFinishedClip(23) == "FED004b" && buildingFinishedClip(169) == "KLI004b" &&
          buildingFinishedClip(175) == "ROM004a");
    CHECK(buildingFinishedClip(123) == "B_fsbycom" && buildingFinishedClip(126) == "B_fsbcom");
    CHECK(buildingFinishedClip(68) == "A_kchcom" && buildingFinishedClip(75) == "A_kacom");
    CHECK(buildingFinishedClip(69) == "B_fsgcom" && buildingFinishedClip(182) == "B_fhfcom" &&
          buildingFinishedClip(67) == "B_rrescom");
    CHECK(buildingFinishedClip(163) == "B_famscom" && buildingFinishedClip(315) == "B_rsbcom");
    CHECK(buildingFinishedClip(56).empty() && buildingFinishedClip(14).empty() && buildingFinishedClip(316).empty());
    // By a side's building's name: an upgrade or add-on its base's.
    CHECK(finishedClip("construction-yard", 'F') == "B_fcycom" && finishedClip("accommodation", 'K') == "A_kchcom");
    CHECK(finishedClip("colony-hub", 'F') == "FED004b" && finishedClip("colony-hub-advanced", 'R') == "ROM004a");
    CHECK(finishedClip("vehicle-yard-upgrade", 'K') == "A_kvycom" && finishedClip("energy-lab", 'R') == "B_rsscom");
    CHECK(finishedClip("power-generator", 'R') == "B_fpgcom" && finishedClip("farm", 'F') == "B_fhfcom");
    CHECK(finishedClip("defensive-artillery", 'K') == "A_kphtcom" && finishedClip("sickbay", 'R') == "B_rsbcom");
    CHECK(finishedClip("ground-scout", 'F').empty() && finishedClip("taubat-temple", 'F').empty());
    CHECK(announcementFor({"power-low", {}}, {}, 'K') == "klowpowr");
    CHECK(announcementFor({"short-crew", {}}, {}, 'F').empty()); // the officers say it (MissionSim::takeVoices)
    // The vehicles' voices: selected, ordered, refusing.
    CHECK(unitLine(8, 0, 0, 0) == "fpv004d" && unitLine(8, 1, 1, 1) == "fpv008b" && unitLine(8, 2, 0, 0) == "fneg1");
    CHECK(unitLine(228, 0, 1, 1) == "kmdb002b" && unitLine(63, 1, 0, 0) == "rsv010e" &&
          unitLine(97, 0, 0, 1) == "ffgs003d");
    CHECK(unitLine(56, 0, 0, 0) == "fapc003a" && unitLine(54, 0, 0, 0).empty() && unitLine(55, 0, 0, 0).empty());
    // Their start-up sounds (the unarmed APCs have one, though no voice).
    CHECK(driveSound(37) == std::make_pair(std::string("fedactor.cat"), std::string("fscostar")));
    CHECK(driveSound(36).second == "kdtstart" && driveSound(88).second == "kapcstar" && driveSound(12).first.empty());
    // The buildings' own sounds, from their race's build archive; none for vehicles.
    CHECK(buildingSound(23) == std::make_pair(std::string("fedbuild.cat"), std::string("fcomstn")));
    CHECK(buildingSound(69) == std::make_pair(std::string("rombuild.cat"), std::string("fshield")));
    CHECK(buildingSound(75).second == "karsenal" && buildingSound(8).first.empty() && buildingSound(97).first.empty());
    CHECK(announcementFor({"built", {"vehicle-yard"}}, {{MissionRun::Output::kCompleted, {}, {}, 16, {}}}, 'R') ==
          "robjmet");
    CHECK(announcementFor({"x", {}},
                          {{MissionRun::Output::kCompleted, {}, {}, 16, {}}, {MissionRun::Output::kWon, {}, {}, 0, {}}},
                          'F') == "fmiswin");
}

// Every name a mission script's handlers wait for, for each mission and
// side, is one the engine can give that mission: the colony's buildings,
// upgrades and labs (the economy's ids), the vehicles its yards make and the
// devices an order makes (built, by their type's names), what's on the map
// as the scripts know it (scriptNames: the player's by type, other
// colonies' with their race, the natives' as they are, and labels - the
// placements', the groups an order or a spawn beams in), the side's
// groups, the script's sites and zones, the raids' labels and the
// mission's research topics. A name nothing gives would wait for ever.
void testScriptNames() {
    Terrain plain;
    plain.width = plain.height = 8;
    plain.moveClass.assign(64, 1);
    World world(plain);
    // (The C4 processor plants are upgrades the economy doesn't offer yet:
    // known, and the only ones.)
    const std::set<std::string> notYet = {};
    for (const MissionScript &m : missionScripts()) {
        if (m.mission == "generic")
            continue;
        const int player = m.side == 'K' ? 1 : m.side == 'R' ? 2 : 0;
        AiSides ai(m.mission, player, world);
        std::set<std::string> objects;
        std::set<std::string> counted;
        std::set<std::string> built;
        std::set<std::string> standing;
        std::set<std::string> who = {"any", "ours"};
        std::set<std::string> labels;
        std::set<std::string> races;
        auto add = [&](int slot, const CombatType &t, const std::string &label) {
            Unit u;
            u.slot = slot;
            u.side = slot == player ? m.side : ai.raceOf(slot) == '?' ? t.race : ai.raceOf(slot);
            u.name = t.name;
            u.label = label;
            u.building = t.building;
            for (const std::string &n : scriptNames(u, player)) {
                objects.insert(n);
                // (AiSides counts all but the player's buildings: those the
                // colony counts, by the economy's ids.)
                if (!(slot == player && t.building))
                    counted.insert(n);
            }
            if (!label.empty())
                labels.insert(label);
            if (slot == player && t.building && !buildingType(t.name)) {
                standing.insert(t.name);
                if (!label.empty())
                    standing.insert(label);
            }
            if (!t.building) {
                who.insert(slot == player ? std::string(t.name) : std::string(raceName(u.side)));
                if (!label.empty())
                    who.insert(label);
            }
        };
        for (const SideInfo *s : slotsOf(m.mission)) {
            if (s->slot != player)
                races.insert(raceName(s->race));
            // A rival colony's vehicles, as its yards would make them (for a
            // human rival, if not the computer's).
            for (const VehicleType &v : vehicleTypes())
                if (s->slot != player && s->slot <= 2 && v.side == s->race)
                    if (const CombatType *t = combatType(v.type))
                        add(s->slot, *t, {});
            for (const SidePlacement *p : sidePlacements(m.mission, s->slot))
                if (const CombatType *t = combatType(p->type))
                    add(s->slot, *t, p->label);
        }
        for (const StartPlacement &p : startPlacements(m.mission, m.side))
            if (const CombatType *t = combatType(p.type))
                add(player, *t, {});
        for (const NpcOrder *o : npcOrders(m.mission))
            if (const CombatType *t = combatType(o->type)) {
                add(o->slot, *t, o->spawn[0] >= 0 ? o->name : "");
                if (o->slot == player && orderOnlyVehicle(o->type))
                    built.insert(t->name);
            }
        for (const BuildingType &b : buildingTypes())
            if (b.sides[size_t(player)])
                built.insert(b.id), counted.insert(b.id), objects.insert(b.id), standing.insert(b.id);
        for (const VehicleType &v : vehicleTypes())
            if (v.side == m.side)
                if (const CombatType *t = combatType(v.type)) {
                    built.insert(t->name);
                    add(player, *t, {});
                }
        for (const char *g : {"small-buildings", "large-buildings", "fighting-units"}) {
            counted.insert(g);
            for (const std::string &r : races)
                counted.insert(r + "-" + g);
        }
        std::set<std::string> topics;
        const Research research(m.mission, player);
        for (const Research::Topic &t : research.topics()) {
            topics.insert(t.name);
            topics.insert(t.aliases.begin(), t.aliases.end());
        }
        for (const MissionScript::Handler &h : m.handlers)
            for (const MissionScript::Action &a : h.actions) {
                if (a.verb == "research")
                    topics.insert(a.args[0]);
                if (a.verb != "spawn")
                    continue;
                const std::vector<int> slots = a.args[0] == "us" || a.args[0] == raceName(m.side)
                                                   ? std::vector<int>{player}
                                                   : ai.slotsNamed(a.args[0]);
                for (int id = 1; id < 330 && !slots.empty(); ++id)
                    if (const CombatType *t = combatType(id); t && a.args[1] == t->name)
                        add(slots[0], *t, a.args.size() > 5 ? a.args[5] : "");
            }
        std::set<std::string> targets = objects; // scans and captures: also by site, and the raids' labels
        for (const auto &[site, at] : m.sites)
            targets.insert(site);
        for (const Raid *r : raids(m.mission))
            targets.insert(r->label);
        auto check = [&](const MissionScript::Handler &h, const std::string &name, const std::set<std::string> &known) {
            if (name == "*" || known.count(name) || notYet.count(name))
                return;
            std::fprintf(stderr, "%s:%d: %s (%c): %s waits for %s, which nothing gives\n", m.file.c_str(), h.line,
                         m.mission.c_str(), m.side, h.event.kind.c_str(), name.c_str());
            ++test::failures();
        };
        const std::set<std::string> scans = {
            "science", "medical", "engineering", "strong-science", "strong-medical", "strong-engineering", "cell"};
        std::set<std::string> sites;
        std::set<std::string> zones;
        std::set<std::string> materials;
        for (const auto &[site, at] : m.sites)
            sites.insert(site);
        for (const auto &[zone, at] : m.zones)
            zones.insert(zone);
        for (int i = 0; i < kMaterials; ++i) {
            std::string n = materialName(i);
            std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            materials.insert(n);
        }
        for (const MissionScript::Handler &h : m.handlers) {
            const std::string &k = h.event.kind;
            const std::vector<std::string> &a = h.event.args;
            if (k == "built")
                check(h, a[0], built);
            else if (k == "built-all")
                for (const std::string &req : a)
                    for (size_t from = 0; from <= req.size();) {
                        const size_t bar = std::min(req.find('|', from), req.size());
                        const std::string alt = req.substr(from, bar - from);
                        check(h, alt.substr(0, alt.find('*')), built);
                        from = bar + 1;
                    }
            else if (k == "count")
                check(h, a[0], counted);
            else if (k == "destroyed")
                check(h, a[0], objects);
            else if (k == "scan-started" || k == "scanned" || k == "scan-lost") {
                check(h, a[0], scans);
                check(h, a[1], targets);
            } else if (k == "scanned-nothing")
                check(h, a[0], scans);
            else if (k == "entered" || k == "captured" || k == "capture-lost" || k == "vacated" || k == "held" ||
                     k == "beaten" || k == "futile")
                check(h, a[0], targets);
            else if (k == "captured-by" || k == "scanned-by" || k == "held-by") {
                check(h, a[0], races);
                check(h, a[1], targets);
            } else if (k == "seen" || k == "cell-scanned")
                check(h, a[0], sites);
            else if (k == "approach")
                check(h, a[1], sites);
            else if (k == "inside" || k == "outside") {
                check(h, a[0], who);
                check(h, a[1], zones);
            } else if (k == "researched")
                check(h, a[0], topics);
            else if (k == "hub-destroyed" || k == "side-failed" ||
                     ((k == "colony-size" || k == "colony-total") && a.size() == 2))
                check(h, a[0], races);
            else if (k == "beamed-up")
                check(h, a[0], labels);
            else if (k == "standing")
                check(h, a[0], standing);
            else if (k == "stock")
                check(h, a[0], materials);
        }
    }
}

// The scripts hear of vehicles by their type's name as they roll out
// (built ground-scout), J8's anomaly device among them: made in the
// player's own yard for its controller order, a minute after the research,
// and sent on that order's way. A joint mission's rival losing its hub
// fails its mission; an order's beamed-in units carry its name.
void testScriptVehicles() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    MissionSim j8("J8", 'F', t, map, 64, 64, MissionSim::placedColony("J8", 'F'));
    j8.takeSaid();
    CHECK(j8.economy().orderVehicle(*vehicleType(97)));
    j8.fireScript({"researched", {"anomaly-device"}});
    std::set<std::string> built;
    for (int i = 0; i < 240 && !built.count("anomaly-device"); ++i) {
        j8.advance(1);
        for (const MissionSim::Said &said : j8.takeSaid())
            if (said.fired.kind == "built" && !said.fired.args.empty())
                built.insert(said.fired.args[0]);
    }
    CHECK(built.count("ground-scout") && built.count("anomaly-device"));
    CHECK(j8.run() && j8.run()->objectiveState(13) == MissionRun::State::kComplete);
    CHECK(std::any_of(j8.world().units().begin(), j8.world().units().end(),
                      [](const Unit &u) { return u.slot == 0 && u.name == "anomaly-device"; }));

    World w(t);
    AiSides j1("J1", 0, w);
    j1.start();
    j1.observe({});
    std::vector<WorldEvent> lost;
    for (const Unit &u : w.units())
        if (u.slot == 1 && u.name == "colony-hub") {
            WorldEvent e;
            e.kind = WorldEvent::kDestroyed;
            e.what = u;
            lost.push_back(e);
        }
    CHECK(lost.size() == 1);
    const auto ev = j1.observe(lost);
    auto has = [&](const std::string &kind, const std::string &arg) {
        return std::any_of(ev.begin(), ev.end(),
                           [&](const ScriptEvent &e) { return e.kind == kind && !e.args.empty() && e.args[0] == arg; });
    };
    CHECK(has("hub-destroyed", "klingon") && has("side-failed", "klingon"));
    World cw(t);
    AiSides c9("C9", 0, cw);
    c9.start();
    spawnObject(cw, 0, 'F', *combatType(23), 8 * 16384, 8 * 16384, {}, {}, true); // (an assault wants a target)
    CHECK(c9.order("orion", "orion-attack2j"));
    CHECK(std::count_if(cw.units().begin(), cw.units().end(),
                        [](const Unit &u) { return u.label == "orion-attack2j"; }) == 8);
}

// A labelled building of the player's starting colony, whatever owns it
// (the economy's storage facility, processor and construction yard, C5),
// carries its placement's label: destroyed, it's heard by that name as well
// as its type's, so a script's handler for the label runs. And the script's
// effects find it by it: C9's timed hits on its two mines.
void testColonyLabels() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    MissionSim c5("C5", 'F', t, map, 64, 64, MissionSim::placedColony("C5", 'F'));
    const std::vector<std::pair<std::string, std::string>> labelled{{"material-storage", "storage-facility"},
                                                                    {"resource-proc", "resource-processor"},
                                                                    {"con-yard", "construction-yard"}};
    std::vector<MissionScript> scripts;
    CHECK(!parseMissionScripts("mission T F\n"
                               "on destroyed material-storage\n  say operations \"store gone\"\n"
                               "on destroyed resource-proc\n  say operations \"processor gone\"\n"
                               "on destroyed con-yard\n  say operations \"yard gone\"\n",
                               scripts));
    CHECK(scripts.size() == 1);
    if (scripts.size() != 1)
        return;
    MissionRun run(scripts[0], nullptr);
    std::set<std::string> heard;
    for (const auto &[label, type] : labelled) {
        int id = 0;
        for (const Unit &u : c5.world().units())
            if (u.label == label && u.slot == c5.playerSlot())
                id = u.id;
        CHECK(id > 0);
        // One of the colony's own, in the economy.
        const auto &objects = c5.colonyObjects();
        const auto it = std::find(objects.begin(), objects.end(), id);
        CHECK(it != objects.end() && c5.colony()[size_t(it - objects.begin())].name == type);
        if (Unit *u = id ? c5.world().unit(id) : nullptr)
            u->hp = 0;
        c5.advance(0.05);
        for (const WorldEvent &e : c5.takeEvents())
            if (e.kind == WorldEvent::kDestroyed && e.what.id == id) {
                const auto names = scriptNames(e.what, c5.playerSlot());
                CHECK(std::find(names.begin(), names.end(), type) != names.end());
                for (const std::string &n : names) // one event per name, as AiSides::observe() reports it
                    for (const MissionRun::Output &o : run.fire({"destroyed", {n}}))
                        heard.insert(o.text);
            }
    }
    CHECK((heard == std::set<std::string>{"store gone", "processor gone", "yard gone"}));

    MissionSim c9("C9", 'F', t, map, 64, 64, MissionSim::placedColony("C9", 'F'));
    std::map<std::string, int> mines;
    for (const Unit &u : c9.world().units())
        if (u.slot == c9.playerSlot() && u.name == "mining-station" && !u.label.empty())
            mines[u.label] = u.id;
    CHECK(mines.size() == 3 && mines.count("mine1") && mines.count("mine2"));
    const float full = mines.count("mine1") ? c9.world().unit(mines["mine1"])->hp : 0;
    c9.fireScript({"timer", {"mine1-hit"}});
    const Unit *hit = mines.count("mine1") ? c9.world().unit(mines["mine1"]) : nullptr;
    const Unit *spared = mines.count("mine2") ? c9.world().unit(mines["mine2"]) : nullptr;
    CHECK(hit && spared && hit->hp < full && spared->hp == full);
}

void testScriptEffects() {
    // A script using the effects, on F1's sides over an open plain.
    std::vector<MissionScript> parsed;
    const char *text = "mission F1 F\n"
                       "zone pad 400 200 420 240\n"
                       "on start\n"
                       "  give dilithium 100\n"
                       "  take duranium 50\n"
                       "  spawn klingon disruptor-tank 3 410 220 raiders\n"
                       "  damage raiders 50\n"
                       "  meteors pad 2\n"
                       "on timer x\n"
                       "  beam-up raiders\n";
    CHECK(!parseMissionScripts(text, parsed) && parsed[0].zones.at("pad")[2] == 420);
    std::vector<MissionScript> bad;
    CHECK(parseMissionScripts("mission T F\non start\n  meteors nowhere 3\n", bad));
    CHECK(parseMissionScripts("mission T F\non start\n  damage x lots\n", bad));
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(128 * 128, 1);
    World w(t);
    AiSides ai("F1", 0, w);
    ai.start();
    Economy e('F', {500, 1000, 2300, 500, 4000, 5000}, 50, ColonyMap{});
    ScriptEffects fx(0, w, &ai, &e, &parsed[0]);
    MissionRun run(parsed[0], nullptr);
    for (const MissionRun::Output &o : run.fire({"start", {}}))
        if (o.kind == MissionRun::Output::kEffect || o.kind == MissionRun::Output::kStock)
            fx.apply(o.sender, o.text);
    CHECK(e.stock()[kDilithium] == 600 && e.stock()[kDuranium] == 4950);
    int raiders = 0;
    for (const Unit &u : w.units())
        if (u.label == "raiders") {
            ++raiders;
            CHECK(u.slot == 1 && u.name == "disruptor-tank" && u.hp == 35); // at half
        }
    CHECK(raiders == 3);
    // The zone sees them; the meteors fall on it.
    std::vector<std::string> heard;
    auto step = [&](double seconds) {
        for (int i = 0; i < int(seconds * 10); ++i)
            for (const ScriptEvent &ev : fx.advance(0.1)) {
                std::string line = ev.kind;
                for (const auto &a : ev.args)
                    line += " " + a;
                heard.push_back(line);
            }
    };
    step(2.2);
    auto has = [&](const std::string &line) { return std::find(heard.begin(), heard.end(), line) != heard.end(); };
    CHECK(has("inside klingon pad") && has("inside raiders pad") && has("inside any pad") && has("outside taubat pad"));
    CHECK(!fx.sparks().empty());
    // Beamed up: gone, and the group reported.
    fx.apply("beam-up", "raiders");
    step(0.2);
    CHECK(has("beamed-up raiders"));
    for (const Unit &u : w.units())
        CHECK(u.label != "raiders");
    step(1.1);
    CHECK(has("outside klingon pad"));
    // A route; what stands, second by second.
    const int scout = spawnObject(w, 0, 'F', *combatType(97), 100000, 100000, "geology-scout", {}, true);
    fx.apply("move", "geology-scout 100 100 120 100");
    CHECK(w.unit(scout)->moving());
    e.addBuilt("colony-hub", 0, 0);
    heard.clear();
    step(3.05);
    CHECK(has("standing colony-hub 3"));
    std::vector<MissionScript> holdScript;
    CHECK(!parseMissionScripts("mission T F\non standing colony-hub 2\n  win\non infection 3\n  win\n", holdScript));
    MissionRun hold(holdScript[0], nullptr);
    CHECK(!hold.fire({"standing", {"colony-hub", "1"}}).size() && hold.fire({"standing", {"colony-hub", "2"}}).size());
    // The disease among the colony's plain crew (in its buildings and the
    // hub's pool): one of them visited each tick, 16 a second, catching it
    // on a roll under 10 of 101; once the cure begins, one who has it
    // recovers on a roll under 60. Health stays whole but for the rare
    // roll under 4.
    e.addBuilt("construction-yard", 0, 0);
    e.addBuilt("vehicle-yard", 0, 0);
    CHECK(e.crew() == 4);
    fx.apply("infect", "");
    heard.clear();
    step(60);
    CHECK(fx.infection() >= 25 && has("infection 25"));
    const int held = e.crew() + e.pool();
    CHECK(fx.healthSum() < int64_t(held) * 256 && fx.healthSum() > int64_t(held) * 256 * 9 / 10);
    fx.apply("cure", "");
    step(240);
    CHECK(fx.infection() == 0 && has("cured"));
}

// The interpreter's order (mission_script.h): timers due together fire one
// at a time, soonest first, each seeing what the last did; a handler armed
// during an event hears the next one, whichever comes first in the file; a
// save of an edited script is refused; a loop of signals is cut off.
void testScriptOrder() {
    std::vector<MissionScript> s;
    CHECK(!parseMissionScripts("mission T F\non start\n  timer a 1\n  timer b 2\n  timer c 2\n"
                               "on timer a\n  stop b\n  timer c 5\n  say command \"a\"\n"
                               "every timer b\n  say command \"b\"\nevery timer c\n  say command \"c\"\n",
                               s));
    MissionRun t(s[0], nullptr);
    t.fire({"start", {}});
    auto out = t.advance(2 * kScriptSecond);      // all three due
    CHECK(out.size() == 1 && out[0].text == "a"); // b stopped, c started again
    CHECK(std::abs(t.nextTimer() - 5 * kScriptSecond) < 1e-9);
    out = t.advance(5 * kScriptSecond);
    CHECK(out.size() == 1 && out[0].text == "c" && t.nextTimer() < 0);
    // A timer of 0 its handler restarts fires once a call, not for ever.
    CHECK(!parseMissionScripts("mission T F\non start\n  timer z 0\nevery timer z\n  timer z 0\n"
                               "  say command \"z\"\n",
                               s));
    MissionRun zero(s[0], nullptr);
    zero.fire({"start", {}});
    CHECK(zero.advance(0.05).size() == 1 && zero.advance(0.05).size() == 1);
    // Armed during the event: the next such event, in either order.
    for (const char *text : {"mission T F\nobjective 1\nevery key a\n  arm late\non key a as late dormant\n"
                             "  complete 1\n",
                             "mission T F\nobjective 1\non key a as late dormant\n  complete 1\nevery key a\n"
                             "  arm late\n"}) {
        CHECK(!parseMissionScripts(text, s));
        MissionRun r(s[0], nullptr);
        r.fire({"key", {"a"}});
        CHECK(r.objectiveState(1) == MissionRun::State::kIncomplete);
        r.fire({"key", {"a"}});
        CHECK(r.objectiveState(1) == MissionRun::State::kComplete);
    }
    // One switched off by an earlier handler of the same event doesn't run.
    CHECK(!parseMissionScripts("mission T F\nobjective 1\non key a\n  disarm b\non key a as b\n  complete 1\n", s));
    MissionRun off(s[0], nullptr);
    off.fire({"key", {"a"}});
    CHECK(off.objectiveState(1) == MissionRun::State::kIncomplete);
    // The same number of rules, another action: the save isn't taken.
    std::vector<MissionScript> s1;
    std::vector<MissionScript> s2;
    CHECK(!parseMissionScripts("mission T F\nobjective 1\non key a\n  complete 1\n", s1));
    CHECK(!parseMissionScripts("mission T F\nobjective 1\non key b\n  complete 1\n", s2));
    MissionRun saved(s1[0], nullptr);
    MissionRun same(s1[0], nullptr);
    MissionRun edited(s2[0], nullptr);
    save::Serializer out1 = save::Serializer::saver();
    saved.syncState(out1);
    const std::vector<uint8_t> bytes = out1.take();
    save::Serializer in1 = save::Serializer::loader(bytes);
    save::Serializer in2 = save::Serializer::loader(bytes);
    same.syncState(in1);
    edited.syncState(in2);
    CHECK(in1.ok() && in1.atEnd() && !in2.ok() && in2.error().find("changed") != std::string::npos);
    // Signals raising each other: cut off, and counted.
    CHECK(!parseMissionScripts("mission T F\nevery signal ping\n  signal ping\n", s));
    MissionRun loop(s[0], nullptr);
    loop.fire({"signal", {"ping"}});
    CHECK(loop.droppedEvents() == 1 && !loop.finished());
}

// A finished building's clip (exe.md#sounds), on the colony's voices
// whether or not the script hears it: each building its own, an upgrade
// its base's (a hub's the officers' 004), as each is finished.
void testFinishedClips() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    std::vector<ColonyBuilding> colony = MissionSim::placedColony("F1", 'F');
    CHECK(!colony.empty() && colony[0].name == "colony-hub");
    // F1's colony with no script at all (every mission's generic rules
    // speak for every building finished).
    MissionSim sim("X1", 'F', t, map, 64, 64, colony);
    CHECK(!sim.run());
    sim.advance(0.1);
    CHECK(sim.takeVoices().empty()); // (the starting colony stands already)
    const ColonyStructure *hub = sim.economy().hub();
    CHECK(hub != nullptr);
    if (!hub)
        return;
    const float hx = hub->x;
    const float hy = hub->y;
    sim.economy().setFree(true);
    sim.economy().setBees(8, 0); // (the mission's own start with none)
    CHECK(sim.placeUpgrade("colony-hub-upgrade", "", colony[0].a, colony[0].b, hx, hy) >= 0);
    CHECK(sim.placeUpgrade("power-generator", "", colony[0].a, colony[0].b + 16, hx + 2 * 16384, hy) >= 0);
    std::vector<std::string> heard;
    for (int i = 0; i < 1200 && heard.size() < 2; ++i) {
        sim.advance(0.5);
        for (std::string &v : sim.takeVoices())
            if (v.size() > 3 && v != "attack") // (not the officers' numbered reports)
                heard.push_back(std::move(v));
    }
    std::sort(heard.begin(), heard.end());
    CHECK(heard == std::vector<std::string>({"B_fpgcom", "FED004b"}));
    // The two speech channels: a clip offered to a busy one is dropped (the
    // one playing goes on); the other channel is free all the while.
    audio::Mixer mixer(22050);
    auto clip = [](size_t frames) {
        auto c = std::make_shared<audio::Sound>();
        c->rate = 22050, c->channels = 1, c->samples.assign(frames, 1000);
        return std::shared_ptr<const audio::Sound>(c);
    };
    audio::SoundHandle buildings = audio::kNoSound;
    audio::SoundHandle officers = audio::kNoSound;
    CHECK(playOnChannel(mixer, buildings, clip(100)));
    const audio::SoundHandle first = buildings;
    CHECK(!playOnChannel(mixer, buildings, clip(100)) && buildings == first && mixer.isPlaying(first));
    CHECK(playOnChannel(mixer, officers, clip(10)) && mixer.isPlaying(first));
    CHECK(!playOnChannel(mixer, officers, nullptr));
    std::vector<int16_t> out(2 * 120);
    mixer.mix(out.data(), 120);
    CHECK(!mixer.isPlaying(first) && playOnChannel(mixer, buildings, clip(10)));
}

} // namespace

static const reluva::test::Suite
    kSuite("newworlds.unit.scripts",
           {
               {"mission scripts", [](const std::filesystem::path &) { testMissionScripts(); }},
               {"script names", [](const std::filesystem::path &) { testScriptNames(); }},
               {"script vehicles", [](const std::filesystem::path &) { testScriptVehicles(); }},
               {"colony labels", [](const std::filesystem::path &) { testColonyLabels(); }},
               {"script effects", [](const std::filesystem::path &) { testScriptEffects(); }},
               {"script order", [](const std::filesystem::path &) { testScriptOrder(); }},
               {"finished clips", [](const std::filesystem::path &) { testFinishedClips(); }},
           });
