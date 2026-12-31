// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A mission's DLLs hosted for the native game, in the x86 interpreter, as
// Legacy.exe loads them (0x41af70, 0x41ac80, 0x41ae80), with the game's
// side of what they call written natively: the variables, timers, rules
// and scripts of the program's inference engine, run each game cycle as
// 0x419380 runs them; every other slot of the ScriptInterface goes to the
// game (MissionGame). See docs/engines/stlegacy/systems/native-game.md.

#include "common/types.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/missions/script_interface.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {
class Cpu;
class Win32Process;
} // namespace reluva::x86

namespace reluva::stlegacy {

/** A call a mission makes into the game's ScriptInterface. */
struct MissionCall {
    int offset = 0;             // the slot's, in the table
    std::vector<uint32_t> args; // as pushed, `this` left out; a variadic method's fixed ones
    std::string text;           // a variadic method's, formatted
    uint32_t from = 0;          // the return address
    bool x87 = false;           // the result goes on the x87 stack: `real`
    uint32_t result = 0;        // EAX
    double real = 0;
    /** Lines the game adds to the interface's trace after the call's own: the object a spawn made. */
    std::vector<std::string> traced;
};

class MissionHost;

/** The game's side of the ScriptInterface: the slots that aren't the missions' own machinery. */
class MissionGame {
public:
    virtual ~MissionGame() = default;
    /**
     * Answers a call, its result set. @return false when it isn't answered:
     * the host gives what can't fault the mission (0, 0.0, or a pointer to
     * a zero vector where the method returns one) and counts it.
     */
    virtual bool answer(MissionHost &host, MissionCall &call) = 0;
};

/** The missions' DLLs in their own process, and the game's objects they use. */
class MissionHost {
public:
    /** What has happened, from the host's making. */
    struct Counts {
        uint64_t calls = 0;                 // into the game's objects, ScriptInterface and the small classes
        std::map<int, uint64_t> slots;      // ScriptInterface's, by offset
        std::map<int, uint64_t> unanswered; // of those, by offset: neither the host's nor the game's
        int variables = 0;                  // made by the missions (+0x000, +0x008, +0x010, +0x018)
        int rules = 0;                      // added (IIIE +0x004)
        int subscriptions = 0;              // a rule to a variable (+0x004)
        int scripts = 0;                    // made (character +0x004)
        int steps = 0;                      // added to them (script +0x000)
        uint64_t passes = 0;                // of the inference engine (pass())
        uint64_t conditions = 0;            // rules' conditions evaluated
        uint64_t actions = 0;               // run
        uint64_t stepsRun = 0;
        uint64_t scriptsDone = 0; // run to their end and dropped
        uint64_t timersExpired = 0;
        uint64_t faults = 0;       // calls into the mission's code that failed
        uint64_t instructions = 0; // run in the mission's code
    };

    /** Makes the process, the interface and the game's own objects in it; nothing is loaded. */
    explicit MissionHost(MissionGame &game);
    ~MissionHost();
    MissionHost(const MissionHost &) = delete;
    MissionHost &operator=(const MissionHost &) = delete;

    /** Told of each call into the game as a line, once answered; and of each fault. */
    std::function<void(const std::string &line)> log;
    /**
     * Told of each call into the ScriptInterface once answered, and of each
     * pass as it begins, after the game's variables that have changed, as
     * missions/interface_trace.h writes them: the native game's side of
     * the hosted program's trace.
     */
    std::function<void(const std::string &line)> trace;
    /** For each call into the mission's code; 0, none. */
    uint64_t instructionLimit = 50000000;

    /**
     * Loads the script, its ScriptExtendInterface given the interface and
     * kScriptInterfaceVersion, then the rules, whose DllMain registers
     * them; each found by its bare name as the program's file system finds
     * it (0x650d70).
     * @return An error for a DLL missing or not one, a start-up that fails,
     *         or a handshake other than 0x54, which the game refuses (0x41b0cf).
     */
    Error load(const GameFiles &files, const std::string &script, const std::string &rules);
    /** ScriptInit, which the game calls when the mission starts (0x41ae80); none is no error. */
    Error start();
    /**
     * One pass of the inference engine, `dt` seconds of the game (0x419380):
     * the timers moved on, the variables that changed told to their rules,
     * those rules' conditions evaluated and every true rule's action run,
     * then each script's next step. A call into the mission that fails is
     * logged and counted, and the pass goes on.
     */
    void pass(float dt);

    const Counts &counts() const { return _counts; }
    /** A hash of every call into the game, its arguments and its answer, in order. */
    uint64_t hash() const { return _hash; }

    /** For the game's answers: the process's memory. */
    ///@{
    x86::Cpu &cpu();
    /** A NUL-ended string the mission passed, at most `max` bytes; empty for an address that isn't one. */
    std::string text(uint32_t address, size_t max = 256) const;
    /** Room in the process for an answer (a string, a vector), never freed. */
    uint32_t allocate(uint32_t size);
    ///@}

    /** A variable of the missions', or of the game's, by the name it was made with; 0 when there's none. */
    uint32_t variable(const std::string &name) const;
    /** A variable's value (a hot_float's bits), its time left for a timer. */
    ///@{
    int32_t value(uint32_t variable) const;
    float timeLeft(uint32_t variable) const;
    ///@}
    /** Sets a variable as the game does (0x419c80): a change marks it and joins the changed list. */
    void set(uint32_t variable, int32_t value);
    /** The variables that changed, the timers running, the rules true and the scripts, as many as there are. */
    ///@{
    size_t changedCount() const { return _changed.size(); }
    size_t timersRunning() const { return _timers.size(); }
    size_t rulesTrue() const { return _true.size(); }
    size_t scriptsRunning() const { return _scripts.size(); }
    ///@}
    /**
     * A script, by its address, made to wait (+0x80 counted up, 0x41ae00)
     * or let go on (counted down, 0x41ae10): the runner passes over one
     * that waits. An address that isn't a script's is passed over.
     * @return Whether it is a script's.
     */
    ///@{
    bool suspend(uint32_t script);
    bool resume(uint32_t script);
    ///@}
    /** The ScriptInterface, for code a test runs against it. */
    uint32_t scriptInterface() const { return _interface; }
    /** Calls a function of the mission's (cdecl) as the game does, counted and logged. */
    Error callMission(const std::string &what, uint32_t function, const std::vector<uint32_t> &args, uint32_t &result);

private:
    // A hot_int, dirty_int, hot_float or timer_int, as its fields are in
    // the game's object: the value at +0x20, the changed flag at +0x04,
    // the time left at +0x24 (0x419c50, 0x419cd0, 0x41b2d0).
    struct Variable {
        GameClass type = GameClass::kHotInt;
        std::string name;
        int32_t value = -1; // as the constructors leave it (0x419c25; -1.0's bits for a float)
        bool changed = false;
        float time = 0;
        std::vector<uint32_t> subscribers; // rules, the newest first
    };
    // A rule, its fields as 0x419df0 and 0x41a190 set them.
    struct Rule {
        uint32_t condition = 0;
        uint32_t action = 0;
        std::string name;
        bool queued = false; // +0x04
        uint32_t last = 0;   // +0x08: the condition's last answer
    };
    // A script of steps, as the runner (0x41ae20) keeps them.
    struct Script {
        std::string name;
        std::vector<uint32_t> steps; // in the order added
        size_t next = 0;             // +0x7c
        int suspended = 0;           // +0x80
    };
    struct Impl;

    MissionGame &_game;
    std::unique_ptr<Impl> _impl;
    uint32_t _interface = 0;
    uint32_t _zeroVector = 0;
    std::map<uint32_t, Variable> _variables;
    std::map<uint32_t, Rule> _rules;
    std::map<uint32_t, Script> _scriptsByAddress;
    std::map<int, uint32_t> _getters; // the game's objects, by their getter's offset
    std::map<int, int32_t> _told;     // the game's variables' values, as the trace last told them
    // The program's lists, each with its newest first as its add (0x40efb0) puts them.
    std::vector<uint32_t> _changed; // 0x763200
    std::vector<uint32_t> _timers;  // 0x76325c
    std::vector<uint32_t> _queue;   // the rules' engine's +0x08
    std::vector<uint32_t> _true;    // its +0x1c
    std::vector<uint32_t> _scripts; // the world's +0x94
    // The mission's save and load callbacks (+0x530, +0x538), for the saves to come.
    uint32_t _saveCallback = 0;
    uint32_t _loadCallback = 0;
    uint32_t _scriptInit = 0;
    Counts _counts;
    uint64_t _hash = 0;

    uint32_t makeTable(GameClass type);
    uint32_t newObject(GameClass type, uint32_t size);
    uint32_t newVariable(GameClass type, const std::string &name);
    uint32_t invoke(x86::Cpu &cpu, GameClass type, int offset, const MethodAbi &abi);
    void answerInterface(MissionCall &call);
    void answerVariable(GameClass type, uint32_t self, MissionCall &call);
    void answerOther(GameClass type, uint32_t self, MissionCall &call);
    bool changedFlag(const Variable &v) const;
    void tick(uint32_t timer, float dt);
    void startTimer(uint32_t timer, float seconds);
    void stopTimer(uint32_t timer);
    void clearChanged(uint32_t variable);
    void forget(uint32_t variable);
    void note(GameClass type, int offset, uint32_t self, const MissionCall &call);
};

} // namespace reluva::stlegacy
