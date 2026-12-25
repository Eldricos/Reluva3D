// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/stlegacy/missions/script_interface.h"

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::stlegacy {

/**
 * The game's side of the missions' interface, made up, in a process's
 * memory: a ScriptInterface and the objects it hands out (variables, the
 * world, its rules' engine, scripts, rules), each with a virtual table of
 * natives that pop what Legacy.exe's methods pop and return where they
 * return (script_interface.h). Nothing of the game happens: a method makes
 * and keeps what the missions' code needs back (their variables, rules,
 * scripts and callbacks), and counts it; the others return 0 (0.0 on the
 * x87 stack). Each call is told of, to be logged or to stop the run at.
 */
class FakeGame {
public:
    /** A call into one of the objects. */
    struct Call {
        GameClass type = GameClass::kScriptInterface;
        int offset = 0;             // the method's, in its class's table
        uint32_t self = 0;          // the object called
        std::vector<uint32_t> args; // as pushed, `this` left out; a variadic method's fixed ones
        uint32_t from = 0;          // the return address
        std::string text;           // a variadic method's, formatted
        bool x87 = false;           // the result is on the x87 stack: `real`
        uint32_t result = 0;        // EAX
        double real = 0;
    };
    /**
     * Asked before each method runs: false stops the run there (Cpu::abort),
     * the method not run.
     */
    std::function<bool(const Call &call)> allow;
    /** Told of each method once it has run, with its result. */
    std::function<void(const Call &call)> called;

    /** Makes the objects and their tables in the process's memory, with room for their natives (467). */
    explicit FakeGame(x86::Win32Process &process);
    FakeGame(const FakeGame &) = delete;
    FakeGame &operator=(const FakeGame &) = delete;

    /** The ScriptInterface object, for a mission's ScriptExtendInterface. */
    uint32_t scriptInterface() const { return _interface; }
    /** A stream for the missions' save and load callbacks, which they pass to +0x540 to +0x56c. */
    uint32_t stream() const { return _stream; }
    /**
     * What an object is: "ScriptInterface", "hot_int MISSION_SUCCESS" (a
     * variable by the name it was made with, or one of the game's by its
     * getter's), "rule FreezeShipsRule", "script Name"; empty if it isn't one.
     */
    std::string nameOf(uint32_t object) const;

    /** A rule added (IIIE +0x004). */
    struct Rule {
        uint32_t object = 0;
        uint32_t condition = 0;
        uint32_t action = 0;
        std::string name;
    };
    /** A step added to a script (script +0x000): `int function(script *)`, cdecl (0x41ae50). */
    struct Step {
        uint32_t script = 0;
        uint32_t function = 0;
    };
    /** What the missions made and did, so far. */
    struct Counts {
        uint64_t calls = 0;
        std::set<int> slots;                 // the interface's slots called
        std::map<GameClass, int> made;       // variables, by +0x000, +0x008, +0x010, +0x018
        std::map<GameClass, int> deleted;    // by +0x004, +0x00c, +0x014, +0x01c
        std::map<GameClass, int> taken;      // the game's objects asked for, by +0x020 to +0x090
        int callbacks = 0;                   // save and load callbacks registered (+0x530, +0x538)
        int callbacksRemoved = 0;            // +0x534, +0x53c
        int rules = 0;                       // added (IIIE +0x004)
        int rulesRemoved = 0;                // IIIE +0x00c
        std::map<GameClass, int> subscribed; // rules subscribed to a variable (+0x004), by its class
        std::map<GameClass, int> unsubscribed;
        int scripts = 0;     // made (character +0x004)
        int steps = 0;       // added (script +0x000)
        int streamCalls = 0; // what the save and load callbacks write and read (+0x540 to +0x56c)
    };
    /** What the missions made and did, from the fake game's making. */
    const Counts &counts() const { return _counts; }
    /** The rules and steps added, in order. */
    ///@{
    const std::vector<Rule> &rules() const { return _rules; }
    const std::vector<Step> &steps() const { return _steps; }
    ///@}
    /** The save and load callbacks registered last, `bool f(stream *)`, cdecl; 0 if none. */
    ///@{
    uint32_t saveCallback() const { return _saveCallback; }
    uint32_t loadCallback() const { return _loadCallback; }
    ///@}

private:
    struct Object {
        GameClass type;
        std::string name;
    };
    x86::Win32Process &_process;
    x86::Cpu &_cpu;
    std::map<GameClass, uint32_t> _tables;
    std::map<uint32_t, Object> _objects;
    std::map<int, uint32_t> _gameObjects;    // by their getter's offset
    std::map<uint32_t, std::string> _others; // rules, scripts, the stream: what they are
    uint32_t _interface = 0;
    uint32_t _stream = 0;
    uint32_t _zeroVector = 0;
    Counts _counts;
    std::vector<Rule> _rules;
    std::vector<Step> _steps;
    uint32_t _saveCallback = 0;
    uint32_t _loadCallback = 0;

    uint32_t alloc(uint32_t size);
    uint32_t makeTable(GameClass type);
    uint32_t newObject(GameClass type, uint32_t size, const std::string &name);
    uint32_t newVariable(GameClass type, const std::string &name);
    uint32_t invoke(x86::Cpu &cpu, GameClass type, int offset, const MethodAbi &abi);
    void answer(Call &call);
    void answerInterface(Call &call);
    void answerVariable(Call &call);
    std::string text(uint32_t address, size_t max) const;
};

} // namespace reluva::stlegacy
