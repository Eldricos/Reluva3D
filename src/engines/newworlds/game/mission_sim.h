// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/game/savestate.h"
#include "engines/newworlds/game/ai_sides.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/field_work.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/game/ground.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/game/repairs.h"
#include "engines/newworlds/game/research.h"
#include "engines/newworlds/game/script_effects.h"
#include "engines/newworlds/game/world.h"

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::newworlds {

// The clip one of the side's ('F', 'K', 'R') buildings plays as it's
// finished (buildingFinishedClip, by the side's type of that name; an
// upgrade or add-on by its base building's): empty for none.
std::string finishedClip(const std::string &building, char side);

// A mission being played: the one simulation both the game's missions
// (ui/mission.h) and the headless runs use. Its map's terrain; the player's
// starting colony and units as the mission places them; the other sides
// with their AI and economies; the fog, repairs, field work, research,
// the script's effects and the mission script itself; and the rules that
// join them (officers' skills into efficiency, vehicles out of the yards,
// buildings razed, the scripts' sightings and monitors). The screen only
// draws it and passes on the player's orders.
//
// For finding what gets stuck it also watches for units that can't get
// anywhere, AI groups that never gather or move on, builds whose spot
// never clears and shots that never tell.
class MissionSim {
public:
    // A savestate's part (docs/engines/newworlds/systems/saves.md#savestates): what play changes, saved or
    // loaded; the rest is made again as the mission starts.
    void syncState(save::Serializer &s);
    // A mission on its map: the terrain, the ground's deposits, the map's
    // size in blocks, and the player's starting colony (its hub first; map
    // positions in eighths of a block, as the scripts and placements
    // write them). The colony's capacity starts from what's carried in
    // (docs/engines/newworlds/systems/economy.md#the-economy: the game's carries over from the missions
    // played before in its session; 50 fresh, as play-check and the tests
    // start every mission).
    MissionSim(std::string_view mission, char side, Terrain terrain, const ColonyMap &map, int blocksWide,
               int blocksHigh, std::vector<ColonyBuilding> colony, CarriedCapacity carried = {});
    // Headless: the colony as the mission places it (else its hub where
    // the recordings put it).
    MissionSim(std::string_view mission, char side, const Ground &ground);
    // The starting colony the mission places for a side, its hub first;
    // empty if it places none.
    static std::vector<ColonyBuilding> placedColony(std::string_view mission, char side);

    // Objects' sizes to shots from their models (docs/engines/newworlds/systems/combat.md#sides-and-combat):
    // each model's bounds radius, read from the archives; 0.9 of it for a
    // vehicle (half for types 117, 261, 264), times its type's scale for a
    // building. Without this, fixed sizes. All of it is read here (the
    // docks too, the colony's buildings' and the natives' factories'), so
    // the archives needn't outlive the sim.
    void useModels(const Archives &archives);

    // Moves time on in the game's fixed ticks of 50 ms (world, AI,
    // economy, field work, effects, script, all a tick at a time), the
    // part of a tick left over carried to the next call: the same run
    // whatever steps it's given (the screen's frames, play-check's
    // seconds). beforeTick, if given, is called just before each tick
    // runs (the screen notes there where things are drawn from: with
    // several ticks in one call, what the last of them started from).
    void advance(double seconds, const std::function<void()> &beforeTick = {});
    double clock() const { return _clock; }
    // How far time is into the next tick (0 to 1): the screen draws what
    // moves that far between where the last tick found it and where it is.
    double tickShare() const;
    const std::string &mission() const { return _mission; }

    World &world() { return *_world; }
    const World &world() const { return *_world; }
    Economy &economy() { return *_economy; }
    AiSides &ai() { return *_ai; }
    Fog &fog() { return *_fog; }
    Repairs &repairs() { return *_repairs; }
    FieldWork &fieldWork() { return *_fieldWork; }
    Research &research() { return *_research; }
    ScriptEffects &effects() { return *_effects; }
    MissionRun *run() { return _run.get(); }
    int playerSlot() const { return _player; }
    char side() const { return _side; }

    // The colony's buildings in the order they were put up: what each is,
    // its world object (-1 once destroyed, -2 a site cancelled) and its
    // structure in the economy.
    const std::vector<ColonyBuilding> &colony() const { return _colony; }
    const std::vector<int> &colonyObjects() const { return _colonyObjects; }
    const std::vector<int> &structureIds() const { return _structureIds; }
    // The bees in the hub, by kind ("construction-bee"), and all of them.
    const std::map<std::string, int> &beesHoused() const { return _beesHoused; }
    int housed() const { return _housed; }
    // The colony's transports (docs/engines/newworlds/systems/bees.md#transports): in the hub, and all
    // (those out ferrying people too).
    int transportsHoused() const { return _garage; }
    int transports() const { return _garage + int(_shuttles.size()); }

    // The player's orders that touch the rules. A building ordered at a
    // map position (its middle): the cost taken, its site put up; its
    // index in colony(), or -1 if the economy refuses it.
    int placeBuilding(const std::string &name, const std::string &model, int a, int b);
    // Where a building ordered near a world point would stand (its
    // footprint's middle, as a map position) and whether it can go there
    // (docs/engines/newworlds/systems/construction.md#building-placement); false if the side has no such building.
    bool placementSpot(const std::string &name, float x, float y, int &a, int &b, bool &fits) const;
    // An upgrade, ordered on its building's spot (x, y), shown at a, b.
    int placeUpgrade(const std::string &name, const std::string &model, int a, int b, float x, float y);
    // DEMOLISH (docs/engines/newworlds/systems/construction.md#demolishing): half its cost back, its officers to
    // the hub, its people out; then it's destroyed.
    bool raze(int unit);
    // A site or upgrade still going up cancelled (its structure id).
    bool cancelBuild(int structure);
    bool razing(int unit) const;
    // ALLY (docs/engines/newworlds/systems/tricorder.md#the-tricorder): the player's posture towards a race
    // (every slot of it): 1 friendly, 2 neutral, 3 hostile. Set neutral,
    // it turns hostile at that race's first shot at the player.
    void setPosture(int slot, int posture);

    // The script driven by hand (a testing aid): an event fired, or its
    // timers moved on.
    void fireScript(const ScriptEvent &e);
    void runTimers(double seconds);

    // What the script said since last asked, with the event that made it
    // (the screen shows the messages, plays the voices, ends the mission);
    // what combat did (shots, hits, losses).
    struct Said {
        ScriptEvent fired;
        std::vector<MissionRun::Output> out;
        friend void syncState(save::Serializer &s, Said &v) { s(v.fired)(v.out); }
    };
    std::vector<Said> takeSaid();
    std::vector<WorldEvent> takeEvents();
    // What the colony says (docs/engines/newworlds/systems/sound.md#sounds): its officers' reports by
    // number ("002": construction delayed, ...), "attack" (one of its
    // finished buildings hit; at most once in 30 seconds) and, for each
    // of its buildings finished, script or none, that building's clip
    // (finishedClip: "B_fcycom", a hub's "FED004b").
    std::vector<std::string> takeVoices();
    // The player's objects with an alert (docs/engines/newworlds/systems/camera.md#cameras: hit, or a
    // report: everyone beamed down, a mine exhausted), for Space; an
    // alert lasts 41 ticks.
    bool alerted(int unit) const;

    // What looks wrong now, one line each: "stuck: ..." (units that can't
    // get anywhere, groups that never move on, builds whose spot never
    // clears, groups whose side has a yard but gets no units) or "waits:
    // ..." (a group whose side has no way to get its units: the game's
    // waits too). And what happened, as it did.
    std::vector<std::string> problems() const;
    const std::vector<std::string> &log() const { return _log; }
    bool won() const { return _run && _run->won(); }
    bool lost() const { return _lost; }

private:
    void step();
    void deliver(const ScriptEvent &fired, const std::vector<MissionRun::Output> &out);
    void spawnColonyObject(size_t index, const std::string &label = {});
    void rollOut();
    void runTransports(double dt);
    // Whether a vehicle or bee other than the mover (a unit, or a bee)
    // stands in a room box round `at` (STNW.exe's room task 0x601220: a
    // dock's box 1024 each way across, a transport's 1.5 times its radius;
    // half the mover's radius each way up).
    bool roomTaken(const std::array<float, 3> &at, float across, float high, int selfUnit, const void *selfBee) const;
    std::function<float(int type)> _typeRadius;
    void sightings(std::vector<ScriptEvent> &happened);
    void watchUnits();
    // Why u's hits do t no harm by the game's own rules (empty: they do
    // some, so firing without effect is Reluva's fault).
    std::string harmlessBy(const Unit &u, const Unit &t) const;
    void note(const std::string &line);

    std::string _mission;
    char _side;
    int _player;
    int _blocksWide;
    int _blocksHigh;
    ColonyMap _ground; // the deposits, for mines' spots
    std::unique_ptr<World> _world;
    std::unique_ptr<Economy> _economy;
    std::unique_ptr<AiSides> _ai;
    std::unique_ptr<Fog> _fog;
    std::unique_ptr<Repairs> _repairs;
    std::unique_ptr<FieldWork> _fieldWork;
    std::unique_ptr<Research> _research;
    std::unique_ptr<ScriptEffects> _effects;
    std::unique_ptr<MissionRun> _run;
    const MissionScript *_script = nullptr;
    std::vector<ColonyBuilding> _colony;
    std::vector<int> _colonyObjects;
    std::vector<int> _structureIds;
    std::map<std::string, int> _beesHoused;
    int _housed = 0;
    // The transports: those in the hub, and each one out on a ride: its
    // unit, the ride, the leg (0 to the pick-up, 1 loading, 2 to the
    // drop, 3 unloading, 4 home, 5 idle with no hub to go home to),
    // seconds left at a stop, tries to get where it's going.
    int _garage = 0;
    struct Shuttle {
        int unit;
        int ride;
        int leg = 0;
        double wait = 0;
        int tries = 0;
        float tx = 0;
        float ty = 0;
        double walk = 0; // setting down at a level dock: its people's walk in
        // Its flight to the stop (STNW.exe 0x5e8970): the step (Flight),
        // the segment's ticks gone and all, its ends (x, y, z absolute)
        // and their velocities (a tick's), its heading's ends, its lane.
        int flight = 0;
        int ft = 0;
        int fdur = 0;
        int lane = -1;
        int clearIn = 0;
        std::array<float, 3> p0{};
        std::array<float, 3> v0{};
        std::array<float, 3> p1{};
        std::array<float, 3> v1{};
        float h0 = 0;
        float h1 = 0;
        // The stop's middle and radius, and the point above it it comes
        // down through (its dock's ARRIVAL).
        float bx = 0;
        float by = 0;
        float br = 0;
        std::array<float, 3> over{};
        // A vertical dock's (a mine's, the Federation sickbay's): down
        // through its CAPTURE to its LOCK, out to its RELEASE; whether it's
        // in one now; the step after the one under way; a wait's ticks.
        bool vert = false;
        bool docked = false;
        std::array<float, 3> capture{};
        std::array<float, 3> lock{};
        std::array<float, 3> release{};
        int then = 0;
        int hold = 0;
        int stop = 0;                     // the stop's structure (its door)
        std::array<float, 3> departure{}; // a vertical dock's DEPARTURE (room looked for there, out)
        friend void syncState(save::Serializer &s, Shuttle &v) {
            s(v.unit)(v.ride)(v.leg)(v.wait)(v.tries)(v.tx)(v.ty)(v.walk)(v.flight)(v.ft)(v.fdur)(v.lane)(v.clearIn)(
                v.p0)(v.v0)(v.p1)(v.v1)(v.h0)(v.h1)(v.bx)(v.by)(v.br)(v.over)(v.vert)(v.docked)(v.capture)(v.lock)(
                v.release)(v.then)(v.hold)(v.stop)(v.departure);
        }
    };
    std::vector<Shuttle> _shuttles;
    // Crew parties through a level dock (0x602360 in, 0x602d20 out): each
    // a building, ticks before its slow leg, and the leg's ticks, the
    // building's door open over it and shut from 8 ticks before its end.
    struct DoorPulse {
        int structure = 0;
        int delay = 0;
        int leg = 0;
        friend void syncState(save::Serializer &s, DoorPulse &v) { s(v.structure)(v.delay)(v.leg); }
    };
    std::vector<DoorPulse> _doorPulses;
    std::vector<int> _razing;
    // Attack tolerance (ai_data.h SideInfo): by target slot, then attacker
    // slot, the shots taken while neutral, and how many turn it hostile.
    std::array<std::array<int, 7>, 7> _hits{};
    std::array<std::array<int, 7>, 7> _threshold{};
    void setNeutralThreshold(int target, int attacker);
    std::vector<Said> _said;
    std::vector<WorldEvent> _events;
    std::vector<std::string> _voices;
    double _lastAttackVoice = -1e9;
    // A hit on one of the player's objects: the colony-in-danger alert, if
    // it's a finished building, a mine or a plain one (not a turret), and
    // none has sounded in 30 s.
    void dangerAlert(const Unit *t);
    std::map<int, int> _alerts; // unit: the world tick its alert was set
    std::map<std::string, int> _lastCounts;
    std::set<std::string> _seenSites;
    std::set<std::string> _scannedSites;
    std::set<std::pair<std::string, std::string>> _approached;
    // Each moving unit's destination, how far it was from it, and since
    // when: to tell one that's stuck.
    struct Track {
        float x;
        float y;
        float left;
        double since;
        friend void syncState(save::Serializer &s, Track &v) { s(v.x)(v.y)(v.left)(v.since); }
    };
    std::map<int, Track> _tracks;
    // Each firing unit's target, its hit points then, and since when.
    struct Shooting {
        int target;
        float hp;
        double since;
        friend void syncState(save::Serializer &s, Shooting &v) { s(v.target)(v.hp)(v.since); }
    };
    std::map<int, Shooting> _shooting;
    std::set<int> _stuck;
    std::set<int> _placedBadly;
    std::set<int> _harmless;
    // What each shooter's last shot struck (for problems(): a target
    // behind another object; not saved, as it's only for the report).
    std::map<int, int> _struck;
    std::vector<std::string> _log;
    double _clock = 0;
    int _ticks = 0;      // ticks run
    int _oreCycle = 0;   // the mines' mixed-ore counter, one for every side (Economy::setOreCycle)
    double _pending = 0; // seconds passed short of a tick
    bool _lost = false;
};

// A vehicle's voice (docs/engines/newworlds/systems/sound.md#sounds): the recording for its type, one of
// its two voices (0, 1) and one of a group's two lines (0, 1); group 0
// on being selected, 1 on taking an order, 2 refusing one. Empty if the
// type has no voices.
std::string unitLine(int type, int group, int voice, int line);

// A building's own sound (docs/engines/newworlds/systems/sound.md#sounds), played when it's double-clicked:
// its race's build archive ("fedbuild.cat") and the clip's stem in it
// ("fcomstn"); empty for types without one (every vehicle, the natives).
std::pair<std::string, std::string> buildingSound(int type);

// A vehicle's start-up sound (docs/engines/newworlds/systems/sound.md#sounds), played as it sets off on a
// path: its archive ("fedactor.cat") and stem ("fpvstart"); empty for
// types without one (bees, buildings).
std::pair<std::string, std::string> driveSound(int type);

// Where a world point is, as the scripts write it ("<row>:<col>" in
// eighths of a block).
std::string mapPosition(float x, float y);

} // namespace reluva::newworlds
