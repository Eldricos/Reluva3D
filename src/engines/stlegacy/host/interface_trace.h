// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The hosted program's answers to the missions, traced: each call the
// mission DLLs make into Legacy.exe's ScriptInterface, its arguments and
// what the program gave back, each pass of the missions' inference
// engine, the game's variables, the objects and those spawned, as
// missions/interface_trace.h writes them. See
// docs/engines/stlegacy/systems/native-game.md (The interface's trace).

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::x86 {
class Cpu;
class Win32Process;
} // namespace reluva::x86

namespace reluva::stlegacy {

class GameProcess;
struct TracedObject;

/**
 * Watches the hosted program's interface, the JIT off, block by block; at
 * the first pass and some others, the objects in its id table and the
 * crafts' hulls and shields; the hits the crafts take; and the AI's
 * draws from the program's random numbers.
 */
class HostedInterfaceTrace {
public:
    /** Told of each line: a call, once answered, a pass beginning, a variable, an object, a hull, a hit or a draw. */
    std::function<void(const std::string &line)> line;
    /** Passes to trace; once the next begins, done() is true and nothing more is told. 0, no end. */
    uint64_t passes = 0;
    /** The pass from which each craft's flight is told as the pass begins (traceFlightLine); 0, never. */
    uint64_t flightFrom = 0;

    /**
     * Watches `game`'s program, loaded, of the release `version` ("1.0",
     * "1.1", "1.2"): its interface's table and its missions' pass are
     * where that release has them. It watches until the processor's
     * transferTrace is cleared, as probeStart does at its end.
     * @return An error for a release whose addresses aren't known.
     */
    Error attach(GameProcess &game, const std::string &version);
    /**
     * An input the run's script has just given (InputScript::onInput). It
     * is told where among the passes the program first takes it (a
     * message from its queue, or a DirectInput device's state or data:
     * Win32Process::inputTaken), which may be a frame or more after it was
     * given, for the native game to give it at that pass (`stlegacy play
     * -compare`). One the program never takes, or takes once done(), isn't
     * told.
     */
    void input(const std::string &what);
    /** Whether the passes asked for have been traced. */
    bool done() const { return _done; }
    /** The calls traced, and those whose slot couldn't be told from their call (left out). */
    ///@{
    uint64_t calls() const { return _calls; }
    uint64_t untold() const { return _untold; }
    uint64_t passesSeen() const { return _pass; }
    ///@}

private:
    struct Pending {
        uint32_t returnTo = 0;
        uint32_t esp = 0; // as the return leaves it
        int offset = 0;
        std::vector<uint32_t> args;
    };
    // A hit on a craft not yet dead, until it returns.
    struct PendingHit {
        uint32_t returnTo = 0;
        uint32_t esp = 0;
        uint32_t craft = 0;
        int32_t id = 0;
    };
    std::function<std::string(uint32_t)> _place; // a mission DLL's offset, for the trace
    uint32_t _table = 0;
    uint32_t _pass0 = 0;                 // the missions' pass
    uint32_t _ids = 0;                   // the id table
    uint32_t _planets = 0;               // the list of planets
    uint32_t _hit = 0;                   // Craft's hit
    uint32_t _draw = 0;                  // the generator's draw
    uint32_t _share = 0;                 // and its draw of a share
    std::array<uint32_t, 6> _drawn = {}; // where the AI's and weapons' draws return to, by TracedDraw::Kind
    uint32_t _random = 0;                // the random numbers' generator
    uint32_t _camera = 0;                // the render camera's pointer
    uint32_t _director = 0;              // the cineractive director's
    uint32_t _chase = 0;                 // the game camera's frame
    uint32_t _chaseStatics = 0;          // and its statics
    uint32_t _chaseMode = 0;             // the CameraMode it last ran for
    std::vector<float> _chaseSeconds;    // the seconds of its frames since the last pass began, but the last
    bool _chaseFrame = false;            // whether one ran since then
    std::vector<PendingHit> _hits;
    uint32_t _low = 0; // the methods' addresses, to tell one quickly
    uint32_t _high = 0;
    std::unordered_map<uint32_t, int> _methods; // a method's address, and its slot when only one has it (else -1)
    uint32_t _programLow = 0;
    uint32_t _programHigh = 0;
    std::vector<Pending> _pending;
    x86::Win32Process *_process = nullptr;
    std::map<uint64_t, std::string> _given; // inputs given and not yet taken, by Win32Process::lastInput()'s number
    std::map<int, uint32_t> _variables;     // the game's, by getter, as last told
    uint64_t _pass = 0;
    uint64_t _calls = 0;
    uint64_t _untold = 0;
    bool _done = false;

    void transfer(x86::Cpu &cpu, uint32_t from);
    void taken(uint64_t input);
    void objects(const x86::Cpu &cpu) const;
    void flights(const x86::Cpu &cpu) const;
    void camera(const x86::Cpu &cpu);
    void spins(const x86::Cpu &cpu) const;
    bool object(const x86::Cpu &cpu, uint32_t slot, TracedObject &out) const;
    void variables(const x86::Cpu &cpu);
    int slotOfCall(const x86::Cpu &cpu, uint32_t from, uint32_t method) const;
};

} // namespace reluva::stlegacy
