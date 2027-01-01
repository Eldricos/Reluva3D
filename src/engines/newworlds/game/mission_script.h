// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/game/savestate.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::newworlds {

// Reluva's own mission scripts: what a mission reacts to and how, written
// from the game's script nodes in STNW.exe and recordings of play
// (docs/engines/newworlds/research/play.md). The format
// (docs/engines/newworlds/systems/mission-scripts.md):
//
//   mission F1 F                     a mission and the side it's played as
//   site temple 332 152              a named place (a map position)
//   zone east 292 287 300 299        a named rectangle (two corners)
//   objective 16                     an objective: its string id in the
//   objective 19 hidden              mission's table; hidden until revealed;
//   objective 21 optional            optional ones don't hold up the end
//   lose 21 destroyed colony-hub     lost, with that fail string, on an event
//   fail 21 destroyed colony-hub     failing: lost 20 after the event
//   on <event> <args>...             once, the first time the event happens
//   every <event> <args>...          each time
//   ... as <label> [dormant]         (after an on, every, lose or fail line)
//                                    a label to switch it by; dormant: off
//                                    until armed
//     say <sender> "text" [clip]     then actions, indented (clip: a voice
//                                    clip's stem the game plays with it;
//                                    sender:N names its face, the number
//                                    the game's mail gives it, ~NNN~)
//     complete 16 | reveal 19 | win | lose 21
//     research <topic> | timer <name> <seconds> | stop <timer>
//                                    (timers and fail delays in the game's
//                                    script seconds, 0.8 s: kScriptSecond)
//     arm <label> | disarm <label>   switch the handlers with that label on
//                                    (a once-only one may fire again) / off
//     fail <id> [seconds]            the mission is failing: lost after the
//                                    delay (20 s), its messages said first
//     signal <name>                  raise the event "signal <name>"
//     random <signal> <signal>...    raise one of them, chosen at random
//     hostile|neutral|allied <side>  the mission's side's stance changes
//     ai <side> <order>              an AI side acts: an attack, a build
//                                    order, a patrol (named as the game does)
//     give|take <material> <amount>  stock in or out (panel units)
//     top-up <material> <amount>...  keep the stock up to these (off: stop)
//     damage <group> <percent>|all [<side>]  the group's units (of that side
//                                    only, if named) lose that share of their
//                                    full strength (all: destroyed)
//     beam-up <group>                the group beamed off the map
//     spawn <side> <type> <count> <a> <b> [<group>]  units beamed in
//     move <group> <a> <b>... [loop] the group driven (flown) along points
//     meteors <zone> <seconds>|off   meteors fall in the zone that often
//                                    (seconds may be fractional: 1.5)
//     storm <zone>                   a storm's flashes over the zone
//     infect | cure                  the disease spreads / is cured
//
// Events: start; built <building> (a building or upgrade by the economy's
// id; a vehicle, as it rolls out of the yard, by its type's name:
// ground-scout, anomaly-device); built-all <building>[*count][|...]...;
// approach <who> <site>; scan-started, scanned, scan-lost <kind> <site>;
// scanned-nothing <kind>; researched <topic>; research-available <topic>
// (the script's own research action); entered <site> (an away team
// in), captured (held long enough), capture-lost (left before that),
// vacated (left after), held <site> <seconds>; destroyed <what> (any name
// the object goes by: its type's, with its race for another colony's,
// its label, a beamed-in group's order); hub-destroyed <side>,
// side-failed <side> (a joint mission's rival losing its hub, and with it
// its mission); completed <objective>; all-completed; timer <name>;
// signal <name>[*count] (the count-th time it's raised); mine-exhausted,
// power-low, short-resources, short-crew; and the game's monitors: count
// <what> <=|>=|== <n> (the player's buildings by the economy's ids; the
// rest as destroyed names them), held <what> <seconds>, seen <site>,
// colony-size [<side>] <percent> (colony-total counting its buildings
// other sides hold), stock <material> <amount>, key <code>; cell-scanned
// <site> (its block scanned in the fog); inside, outside <who> <zone> (a
// side's units, a unit kind of ours, a group, or "any"); beamed-up
// <group>; standing <what> <seconds> (built and standing that long);
// infection <percent>, cured; the rivals' watches: captured-by,
// scanned-by <side> <what>, held-by <side> <what> <seconds> (for a human
// rival: the computer's sides never capture), and ours beaten or futile
// <what> after a rival's success; captured <what> <percent> (that share
// of its colony held); count of a side's groups: [<side>-]small-buildings,
// large-buildings, fighting-units. Any other event, or one with too few
// or too many arguments, is an error.
// The handlers that hear an event are those on as it happens, whatever
// the order they're written in: one armed by another's actions hears the
// next such event, not this one (though a monitor of the state, built,
// built-all, stock, count, colony-size, looks at it as it is at once).
// Timers that run out together fire one at a time, soonest first; one a
// handler stops meanwhile doesn't fire.
// An argument "*" matches anything. In text,
// {site:name} becomes the site's position, {a}, {b} the event's position,
// {1} the event's first argument (dashes as spaces, capitalised).

struct ScriptEvent {
    std::string kind;
    std::vector<std::string> args;
    // a map position, when the event has one
    int a = -1;
    int b = -1;
    friend void syncState(save::Serializer &s, ScriptEvent &v) { s(v.kind)(v.args)(v.a)(v.b); }
};

struct MissionScript {
    struct Action {
        std::string verb;
        std::vector<std::string> args;
        int line = 0;
    };
    struct Handler {
        bool every = false;
        std::string label;    // for arm / disarm; empty for none
        bool dormant = false; // off until armed
        ScriptEvent event;
        std::vector<Action> actions;
        int line = 0;
    };
    struct Objective {
        uint32_t id = 0;
        bool hidden = false;
        bool optional = false;
    };
    std::string mission;
    char side = 'F';
    std::map<std::string, std::pair<int, int>> sites;
    std::map<std::string, std::array<int, 4>> zones; // a0, b0, a1, b1 (smallest first)
    std::vector<Objective> objectives;
    std::vector<Handler> handlers;
    std::string file; // the file it was read from (for messages), if named
};

// Reads scripts; one text may hold several missions. file: the text's name,
// for its errors ("scripts/c4.nws:23: ...") and the scripts' file.
Error parseMissionScripts(std::string_view text, std::vector<MissionScript> &out, std::string_view file = {});

// The scripts Reluva has (src/engines/newworlds/game/scripts/, built into the
// program): the missions' own, and the rules every mission shares
// ("generic").
const std::vector<MissionScript> &missionScripts();
const MissionScript *findMissionScript(std::string_view shortName, char side);

// The words a pack gives the scripts' messages (scriptLines), by their
// English; those it hasn't stay English. Set once, before play: every
// MissionRun reads them.
void setScriptWords(std::map<std::string, std::string, std::less<>> words);
/// A message a script says, in English.
struct ScriptMessage {
    std::string sender; ///< as shown: "Intelligence", "Incoming transmission from Narok"
    std::string text;   ///< with its {a}, {b}, {1} and {site:...}, filled in when it is said
    std::string event;  ///< the event its handler answers: "built", "hub-destroyed" ...
};
/**
 * Every name `{1}` is filled in with for a say answering `event`, as it's
 * said: a building's or a vehicle's for "built", a race with a colony hub
 * for "hub-destroyed" and "side-failed"; none for other events.
 */
std::vector<std::string> fillInNames(std::string_view event);
/// Every say of the scripts, in the scripts' order.
std::vector<ScriptMessage> scriptMessages();
// The English of what the scripts' messages show, a line each, once: each
// say's sender and text, in the scripts' order.
std::vector<std::string> scriptLines();

// A mission being played: feed it events, get back what happens.
class MissionRun {
public:
    // A savestate's part (docs/engines/newworlds/systems/saves.md#savestates): what play changes, saved or
    // loaded; the rest is made again as the mission starts.
    void syncState(save::Serializer &s);
    struct Output {
        // Stance, Ai, Stock: for the game to carry out (sender = the side,
        // text = the stance, the order, or the material and amount).
        // Failing: the mission will be lost (objective = the fail string)
        // when its delay runs out.
        // Research: a topic made available (text = the topic).
        // Effect: one of the game's script effects (sender = the action:
        // top-up, damage, beam-up, spawn, move, meteors, storm, infect,
        // cure; text = its arguments).
        enum Kind {
            kMessage,
            kCompleted,
            kRevealed,
            kWon,
            kLost,
            kFailing,
            kStance,
            kAi,
            kStock,
            kResearch,
            kEffect
        } kind = kMessage;
        // a message
        std::string sender;
        std::string text;
        uint32_t objective = 0; // Completed, Revealed, Lost: the string id
        std::string clip;       // a message's voice clip (a media stem), if any
        int face = 0;           // a message's sender's face in the race's list of 40 (0: the section's)
        friend void syncState(save::Serializer &s, Output &v) {
            save::syncEnum(s, v.kind, kEffect);
            s(v.sender)(v.text)(v.objective)(v.clip)(v.face);
        }
    };
    enum class State { kIncomplete, kComplete, kHidden };

    // generic: rules added after the mission's own (may be null).
    MissionRun(const MissionScript &script, const MissionScript *generic);

    std::vector<Output> fire(const ScriptEvent &event);
    // Moves time on, firing timers that run out.
    std::vector<Output> advance(double seconds);
    bool finished() const { return _won || _lost; }
    // Whether any of its handlers, on or off, waits for such an event (a
    // scan of something no handler wants gets the "nothing found" reply).
    bool handles(const ScriptEvent &event) const;
    bool failing() const { return _failing; }
    // The fail criterion that ended (or is ending) it (0 none).
    uint32_t failedCriterion() const { return _failId; }
    bool won() const { return _won; }
    State objectiveState(uint32_t id) const;
    // Seconds to the next timer, or a negative number if none is running.
    double nextTimer() const;
    // Follow-on events dropped for being nested over 16 deep (a script's
    // signals raising each other in a loop); the first is logged.
    int droppedEvents() const { return _dropped; }

    // The events the script's own handlers wait for, in the order written
    // (which is the order they happened in the recording): a walkthrough.
    std::vector<ScriptEvent> walkthrough() const;
    // What the script's switched-on handlers wait for that hasn't happened
    // (not timers, signals, its own follow-ons or what fails it), in the
    // order written.
    std::vector<ScriptEvent> awaited() const;
    // Whether the event waits on time: a handler for it is off (a timer
    // may arm it) and none that's on would take it now.
    bool waitsOnTimers(const ScriptEvent &event) const;
    // A walkthrough step: while the event waits on time, the timers run
    // on, one at a time (not past the mission failing, nor an hour); then
    // it's fired. waited: the seconds that passed.
    std::vector<Output> walk(const ScriptEvent &event, double &waited);

private:
    struct Rule {
        const MissionScript::Handler *handler;
        bool fired = false;
        bool armed = true;
    };
    bool matches(const ScriptEvent &want, const ScriptEvent &got) const;
    bool requirementsMet(const ScriptEvent &want) const;
    void run(const MissionScript::Handler &h, const ScriptEvent &ev, std::vector<Output> &out);
    std::string expand(const std::string &text, const ScriptEvent &ev) const;
    void checkAllCompleted(std::vector<Output> &out);

    const MissionScript &_script;
    std::vector<Rule> _rules;
    std::map<std::string, int> _built;
    std::set<uint32_t> _completed;
    std::set<uint32_t> _revealed;
    std::map<std::string, double> _timers;
    std::map<std::string, int> _signals; // times each signal was raised
    // The latest of each state report (stock, count, colony-size, by kind and
    // what it's about), so a handler armed later sees the state as it is.
    std::map<std::string, ScriptEvent> _state;
    void checkArmed(const Rule &r, std::vector<Output> &out);
    uint32_t _random = 12345;
    bool _won = false;
    bool _lost = false;
    bool _allDone = false;
    bool _failing = false;
    uint32_t _failId = 0;
    int _depth = 0;
    int _dropped = 0;        // events dropped nested too deep (not saved)
    uint64_t _rulesHash = 0; // the rules' fingerprint, checked by savestates
};

// The game's spoken announcement (a stem in Media/Misc) for what a step
// did, for the side ('F', 'K', 'R'): the mission won or lost, an objective
// met, power low; the first of these that applies, or empty. Matched in
// recordings (docs/engines/newworlds/formats/media.md). A building finished isn't
// one: its clip plays whether or not a script hears it
// (buildingFinishedClip, MissionSim::takeVoices).
std::string announcementFor(const ScriptEvent &event, const std::vector<MissionRun::Output> &out, char side);

// What the game plays as one of the player's buildings is finished
// (docs/engines/newworlds/systems/sound.md#sounds), by the building's type id: its "<name>com" clip in
// Media/Misc (B_fcycom, A_kvycom, B_rsscom; an upgrade or add-on its base
// building's, some Romulan buildings the Federation's), a hub and its
// upgrades their race's officer line 004 (FED004b); empty for a type the
// game's table hasn't (vehicles, the natives').
std::string buildingFinishedClip(int type);

} // namespace reluva::newworlds
