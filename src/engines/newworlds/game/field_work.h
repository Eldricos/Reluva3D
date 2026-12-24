// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/game/savestate.h"
#include "engines/newworlds/game/ai_data.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/world.h"

#include <array>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::newworlds {

// The player's field work: scans, captures and officers, as the game's
// executable does them (docs/engines/newworlds/systems/field-work.md#scans-and-captures).
//
// A scan: a ground scout or science vehicle drives into sensor range of
// its target (its type's scan range plus the target's size) and scans it
// for as long as it stays there; nothing ends it but another order or the
// target's loss. It is strong when an officer aboard has the scan's
// speciality (science 4, medical 3, engineering 1; a command officer for
// engineering at a quarter less) at a skill of at least a half.
//
// A capture: an armed APC fires on a building until it's down to 80 % of
// its hit points, drives up to it and sends its away team in; 16.8 s
// later the building is held by the APC's side (its hit points full; its
// owner unchanged) for as long as the APC keeps that order.
//
// The mission's watches on these (its raids) turn them into the scripts'
// events, by the group's label, the target's names and the sites near it:
// scan-started, scanned and scan-lost <kind> <name> (kind science,
// medical, engineering, strong-science, ...); scanned-nothing <kind> for
// a scan no handler wants; entered, captured, capture-lost and vacated
// <name>, and held <name> <seconds> each second it's held.
//
// The other sides' watches run too (docs/engines/newworlds/systems/field-work.md#rival-watches). The computer's
// sides never capture or scan actively, so theirs succeed only when the
// group is destroyed (by anyone) or their own buildings and vehicles mark
// its block scanned: captured-by <race> <name> (a capture or destroy
// watch) or scanned-by <race> <name>. One side's success tells the others'
// watches on the group: the player's, if under way, is beaten <name>;
// otherwise its later success is futile <name> instead. And captured
// <name> <percent>: the share of a colony the player's teams hold (small
// buildings 1, large 3, of the colony's size at the start).
class FieldWork {
public:
    // A savestate's part (docs/engines/newworlds/systems/saves.md#savestates): what play changes, saved or
    // loaded; the rest is made again as the mission starts.
    void syncState(save::Serializer &s);
    enum Kind { kScience, kMedical, kEngineering };

    FieldWork(std::string_view mission, int playerSlot, World &world,
              std::map<std::string, std::pair<int, int>> sites = {});

    static bool canScan(const Unit &u);    // ground scouts, science vehicles
    static bool canCapture(const Unit &u); // armed APCs
    // Whether the player can be offered a building's capture: only one
    // with a dock to go in by (its model's DEPARTURE point); the game's
    // order menu shows no capture for the rest (generators, defences,
    // shield generators: a recording).
    bool capturable(const Unit &building) const;
    static bool canCarry(const Unit &u); // officers: science vehicles, APCs

    // Orders (false if the unit or target won't do): a scan of a target
    // that isn't the player's own, a capture of another side's building.
    bool scan(int unit, int target, Kind kind);
    bool inScanRange(const Unit &u, const Unit &t) const;
    bool capture(int unit, int target);
    // Another order for the unit: a scan stops, a capture ends (the
    // building let go, its hit points as they were).
    void cancel(int unit);

    // The side's officers, and where each is: in a building or vehicle
    // (by its world id; 0 in orbit, before they're placed or with no hub
    // to go to; -1 dead).
    struct OfficerAt {
        const Officer *officer;
        int in;
        float skill; // now (training raises it)
    };
    const std::vector<OfficerAt> &officers() const { return _officers; }
    // Places the officers in the buildings they start in; one whose
    // building isn't there goes where the officer before went (the first
    // to the hub); call once the colony's buildings are in the world.
    void placeOfficers();
    // Takes aboard the officers of the nearest of the player's buildings
    // in reach (the game's 1414 units, from its walls), up to 16; or puts
    // them all down into it. Returns how many moved.
    int board(int vehicle);
    int disembark(int vehicle);
    // The officer chosen on the STAFF panel moved into one of the
    // colony's buildings, or a vehicle that carries officers (16 at most);
    // false if it can't take them.
    bool moveOfficer(size_t officer, int into);
    // The building or vehicle was destroyed (razed too): the officers
    // still in it die with it (docs/engines/newworlds/systems/crew.md#crew-and-efficiency), and can't be
    // moved again.
    void destroyed(int unit);
    std::vector<const Officer *> aboard(int vehicle) const;
    bool strong(int unit, Kind kind) const;
    // The best skill at a speciality among the officers in a building or
    // vehicle (0 none); a command officer counts for engineering (1) and
    // security (2) at a quarter less, at least a quarter.
    float skill(int unit, int speciality) const;

    // Officer training (docs/engines/newworlds/systems/crew.md#research): a course for each officer the
    // mission lets train who isn't yet at the top (1.0), made at the
    // start. The player starts one; the side's 1000 training points a tick
    // (its own, not research's) are shared out in whole points between the
    // courses running, 150000 each. A finished course raises the officer a
    // band (0.25, to 1.0 at most); it isn't offered again.
    struct Course {
        size_t officer; // in officers()
        int done = 0;
        bool running = false;
        bool finished = false;
        friend void syncState(save::Serializer &s, Course &v) { s(v.officer)(v.done)(v.running)(v.finished); }
    };
    static constexpr int kCoursePoints = 150000;
    static constexpr int kTrainingPerTick = 1000;
    const std::vector<Course> &courses() const { return _courses; }
    bool train(size_t course);

    // The building's holder (a side slot), or -1.
    int heldBy(int building) const;
    // What a unit is doing, for its panel: "SCANNING", "CAPTURING", ...;
    // empty if none of these.
    std::string status(int unit) const;
    // Scans being made now, for drawing: scanner, target.
    std::vector<std::pair<int, int>> scanning() const;

    // Moves time on (the game's 20 ticks a second). handled: whether the
    // script waits for an event (for the "nothing found" reply).
    std::vector<ScriptEvent> advance(double seconds, const std::function<bool(const ScriptEvent &)> &handled);

    static const char *kindName(Kind kind, bool strong); // "science", "strong-medical"
    // The fog, for the watches on a group's block being scanned (the kind
    // "cell": any scanner whose fog class marks it).
    void setFog(const Fog *fog) { _fog = fog; }
    // Where an APC goes in to capture a building: its dock's DEPARTURE
    // point (the dock component's, 0x5bd640), set to x, y; false if its
    // model has no dock.
    void setEntry(std::function<bool(const Unit &building, float &x, float &y)> entry) { _entry = std::move(entry); }
    // A capture team going into (true) or out of a building through its
    // dock: its door to be stepped (AiSides::captureDoors); out, the ticks
    // till the last of them is out (0 not known).
    void setTeamDoors(std::function<int(int building, bool in)> doors) { _teamDoors = std::move(doors); }
    // Whether any of a building's dock slots is held (a bee, a vehicle, a
    // crew party or another team going through it; 0x5bd010): an away team
    // isn't made till none is.
    void setDockBusy(std::function<bool(int building)> busy) { _dockBusy = std::move(busy); }

private:
    struct ScanOrder {
        int target;
        Kind kind = kScience;
        int ticks = 0; // in range, scanning, in a row
        friend void syncState(save::Serializer &s, ScanOrder &v) {
            s(v.target);
            save::syncEnum(s, v.kind, kEngineering);
            s(v.ticks);
        }
    };
    struct CaptureOrder {
        int target;
        // 0 weaken it, 1 drive up, 2 the team going in, 3 held, 4 at the
        // dock waiting for it to be free (the game's state 2, 0x5fe9eb),
        // 5 the team coming out (the game's 4, 0x5fec11: till none is
        // left; timer the ticks till the last is out)
        int state = 0;
        int timer = 0;
        float savedHp = 0;
        // Another order given while it waits at the dock or its team goes
        // in: put off until the team's 336 ticks are up (0x5fe4c9 ends the
        // plan at once only in its states 0 and 1), then the team comes
        // out. From the dock on, the APC's own orders wait (World::
        // holdOrders) till its team is back out.
        bool cancelled = false;
        friend void syncState(save::Serializer &s, CaptureOrder &v) {
            s(v.target)(v.state)(v.timer)(v.savedHp)(v.cancelled);
        }
    };
    struct Hold {
        int slot;
        int apc;
        double seconds = 0;
        friend void syncState(save::Serializer &s, Hold &v) { s(v.slot)(v.apc)(v.seconds); }
    };
    // A raid's progress: how long its condition has held, and whether it
    // has started (its start sent) or succeeded.
    struct Watch {
        const Raid *raid = nullptr;
        // For a scan no raid covers: the target and the condition.
        int target = 0;
        int condition = 0;
        // its own times (script ticks), without a raid
        int start = 0;
        int hold = 0;
        int ticks = 0;
        bool started = false;
        bool done = false;
        int side = 0;        // whose watch: the player's, or a rival's
        bool futile = false; // another side got there first: a success now counts for nothing
        bool seen = false;   // its group has been on the map (for "all destroyed")
        std::vector<std::string> names;
    };
    void tick(std::vector<ScriptEvent> &out, const std::function<bool(const ScriptEvent &)> &handled);
    void release(int building);
    void teamOut(int unit, CaptureOrder &c);
    std::vector<std::string> namesOf(const Unit &u) const;
    float reach(const Unit &scanner, const Unit &target) const;
    bool conditionMet(const Watch &w) const;
    void succeeded(const Watch &w, std::vector<ScriptEvent> &out);
    void shares(std::vector<ScriptEvent> &out);

    std::string _mission;
    int _player;
    World &_world;
    std::map<std::string, std::pair<int, int>> _sites;
    std::map<int, ScanOrder> _scans;
    std::map<int, CaptureOrder> _captures;
    std::map<int, Hold> _holds;
    std::vector<OfficerAt> _officers;
    std::vector<Course> _courses;
    // Per target: the scan conditions (4-9) it met this tick and the last.
    std::map<int, std::array<int, 10>> _scanned;
    std::map<int, int> _session; // per target, its scan's ticks in a row (the nothing reply)
    std::vector<Watch> _watches;
    std::vector<ScriptEvent> _pending;
    std::map<int, std::vector<std::string>> _heldNames;
    std::map<int, char> _races;         // each slot's race
    std::map<int, int> _colonyBase;     // per slot: its colony's size at the start (small + 3 x large)
    std::map<std::string, int> _shared; // per label: the share of its side's colony the player holds, last sent
    double _clock = 0;
    int _tick = 0;
    const Fog *_fog = nullptr;
    std::function<bool(const Unit &, float &, float &)> _entry;
    std::function<int(int, bool)> _teamDoors;
    std::function<bool(int)> _dockBusy;
};

// An officer's title, by race ('F', 'K', 'R') and the mission's rank
// number (1-8; the Federation's Ens. to Adm., 8 a doctor).
const char *rankTitle(char race, int rank);
// A speciality's name (1 ENGINEERING ... 9 PERSONNEL).
const char *specialityName(int speciality);
// The word for a skill, by its quarter: UNTRAINED, BASIC, SKILLED,
// HIGHLY SKILLED, EXPERT (1.0).
const char *skillWord(float skill);

} // namespace reluva::newworlds
