// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A trace of the calls the missions make into the game's ScriptInterface,
// a line each with its slot, its arguments and its answer, in a form that
// the hosted program's (host/interface_trace.h) and the native game's
// (game/mission_host.h) share; and the two compared, call by call. See
// docs/engines/stlegacy/systems/native-game.md (The interface's trace).

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::x86 {
class Cpu;
} // namespace reluva::x86

namespace reluva::stlegacy {

/** What a slot gives back, as far as a trace compares it. */
enum class TraceResult {
    kInt,    // EAX
    kByte,   // AL: the method sets only it (`mov al, 1`), the rest of EAX is what it called last left
    kNone,   // nothing: EAX is whatever it last held
    kFloat,  // st(0), read by the missions as a float
    kObject, // a pointer to a game's object (a variable, the world), which differs between processes
    kVector, // a pointer to three floats, compared by them
};

/** What slot `offset` of the interface gives back (by its method, docs/engines/stlegacy/systems/native-game.md). */
TraceResult traceResult(int offset);

/**
 * Where an address is in a mission's DLL, as "STL12S.dsl+0x1000"; empty
 * when it is in none. Each process loads the DLLs where it has room.
 */
using TracePlace = std::function<std::string(uint32_t address)>;

/**
 * An argument as a trace has it: the text it points to when it is a
 * NUL-ended string of printable characters in the process's memory, quoted;
 * else its place in a mission's DLL; else `pointer` for a value from
 * 0x10000 up to 0x30000000; else its value in hex. A process's addresses
 * differ from another's, a string's text and a DLL's offsets don't.
 */
std::string traceArgument(const x86::Cpu &cpu, const TracePlace &place, uint32_t value);

/**
 * A call as a trace line: `+0x144(0x80018038) = 0x1`. `result` is EAX,
 * `real` st(0); a vector's floats are read from the memory EAX points to.
 */
std::string traceLine(const x86::Cpu &cpu, const TracePlace &place, int offset, const std::vector<uint32_t> &args,
                      uint32_t result, double real);
/** A pass of the missions' inference engine beginning, given `dt` game seconds: `pass 12 0.02`. */
std::string tracePassLine(uint64_t pass, float dt);

/**
 * Whether a trace has the objects' states at a pass: the first, and
 * every 50th, as the pass begins.
 */
bool traceObjectsAt(uint64_t pass);

/**
 * How far apart, in the game's units, two traces' places of an object and
 * their float answers may be and still be counted the same: the native
 * flight is a stand-in for the program's, and 0.5 is under a hundredth of
 * the distances STL12's opening waits on and under half of how far its
 * shuttle goes a cycle (docs/engines/stlegacy/systems/native-game.md,
 * The interface's trace).
 */
constexpr double kTraceTolerance = 0.5;
/**
 * How far apart two cameras' forwards, unit vectors, may be and still be
 * counted the same: about a twentieth of a degree.
 */
constexpr double kAimTolerance = 0.001;

/** An object's state as a pass finds it, which a trace begins that pass with (traceObjectsAt). */
struct TracedObject {
    int32_t id = 0;
    int32_t team = 0;        // +0x128
    bool craft = false;      // +0x18's bit 8
    bool dead = false;       // +0x14f
    bool removed = false;    // +0x2b
    float at[3] = {0, 0, 0}; // +0xe8
};
/** `object 0x80018038 team 1 craft 1 dead 0 removed 0 at 1 2 3` */
std::string traceObjectLine(const TracedObject &o);
/**
 * The object a spawn (+0x358) made, told after its call's line:
 * `spawned 0x80008013 team 2 craft 1 dead 0 removed 0 at 1 2 3`.
 */
std::string traceSpawnLine(const TracedObject &o);
/**
 * One of the game's own variables (the getters' +0x024 to +0x090) by its
 * getter's slot, and its value (+0x20, a float's bits): `variable +0x028
 * 0x0`. A trace has each at the first pass, and each that has changed at
 * the others, as the pass begins.
 */
std::string traceVariableLine(int offset, uint32_t value);

/**
 * An input the run was given, as InputScript::onInput tells it (`key f
 * down`, `move 1200,1050`, `button down`), where it came among the
 * passes: `input key f down`.
 */
std::string traceInputLine(const std::string &input);

/**
 * A planet's turning (+0xf8), as the program drew it in making the planet
 * (0x4b8c90), which a hosted trace has as its first pass begins:
 * `spin 0x80028001 -0.0492`. The program's random numbers aren't the
 * native game's, which takes these instead (Game::setSpins).
 */
std::string traceSpinLine(int32_t id, float spin);

/**
 * A craft's hull and shields as a pass finds it, which a trace has of each
 * craft with a hull at the passes traceObjectsAt gives: its hull's health
 * (+0x1c0's +0x10) and its shields' hit points (+0x1c4's +0x40), when it
 * has them: `hull 0x80018038 2800.00024` or `hull 0x80010279 880.000061
 * shields 660`.
 */
std::string traceHullLine(int32_t id, float hull, bool hasShields, float shields);

/**
 * A hit a craft is given (Craft's +0xd4, 0x4aaf40), as it comes: the
 * craft, the damage's words (combat.h's Hit) and the program's random
 * numbers' state then ([0x7d2704]+4), which the hit draws from:
 * `hit 0x80010279 1.94600046 system 0 kind 0 by 0x80018038 weapon 1 state
 * 0x22c676c`.
 */
struct TracedHit {
    int32_t target = 0;
    float amount = 0;
    int32_t system = 0;
    int32_t kind = 0;
    int32_t attacker = 0;
    int32_t weapon = 0;
    uint32_t state = 0;
};
std::string traceHitLine(const TracedHit &h);
/** A craft a hit has killed, after the hit's line: `died 0x80010279`. */
std::string traceDiedLine(int32_t id);

/**
 * One of the AI's draws from the program's random numbers, or its
 * weapons', as it is made, and their state before it: an attack's
 * manoeuvre (0x442d87), a flyby's side (0x443410), a cloverleaf's height
 * (0x444861), the time to its next choice of weapons (0x4a6aa1), that
 * choice's own (0x4a6c09) or a pulse cannon's wait (0x63a65c):
 * `draw side 0x4ac5f65`.
 */
struct TracedDraw {
    enum class Kind { kManoeuvre, kSide, kHeight, kWeapons, kChoice, kShot };
    Kind kind = Kind::kManoeuvre;
    uint32_t state = 0;
};
std::string traceDrawLine(const TracedDraw &d);

/**
 * A craft's flight as a pass begins, which a trace asked for it has of
 * each craft with a smooth control (+0x2e0) from a pass on (`stlegacy run
 * -flight`, `play -flight`): its node's position, forward and up (the
 * matrix at [+4]+0x54, which the AI steers by) and its velocity (+0x118):
 * `flight 0x80018038 at 1 2 3 forward 0 0 1 up 0 1 0 velocity 0 0 50`.
 */
struct TracedFlight {
    int32_t id = 0;
    std::array<float, 3> at = {0, 0, 0};
    std::array<float, 3> forward = {0, 0, 0};
    std::array<float, 3> up = {0, 0, 0};
    std::array<float, 3> velocity = {0, 0, 0};
};
std::string traceFlightLine(const TracedFlight &f);

/**
 * The camera as a pass begins, which every pass of a trace has: whether
 * the cineractive director is there (a cinematic's, [0x7cf754] in 1.0),
 * its eye's track's progress (+4) and whether all its tracks are done
 * (+0x59); the render camera's place, forward and up (the matrix at
 * [0x745fac]+0x28) and field of view (+0x238): `camera director 1
 * progress 0.5 done 0 at 1 2 3 forward 0 0 1 up 0 1 0 fov 0.9`.
 */
struct TracedCamera {
    bool director = false;
    float progress = 0;
    bool done = false;
    std::array<float, 3> at = {0, 0, 0};
    std::array<float, 3> forward = {0, 0, 1};
    std::array<float, 3> up = {0, 1, 0};
    float fov = 0;
    /**
     * The game camera's mode, once it has one (ChaseCamera::Mode, +0x268
     * of the CameraMode 0x52c8d0 last ran for; 0 for none): the seconds
     * of each of its frames since the last pass began ([0x79b678] after
     * each); its free angles, or an object's offsets (0x79b5cc,
     * 0x79b5d0); the object it looks at (+0x2dc); and the ship's matrix
     * it last read (0x79b5e4): ` chase 1 frames 2 seconds 0.02 0.03
     * angles 0.1 0.2 target 1 2 3 ship` and twelve numbers.
     */
    int chase = 0;
    std::vector<float> seconds;
    float pitch = 0;
    float yaw = 0;
    std::array<float, 3> target = {0, 0, 0};
    std::array<float, 12> ship = {};
};
std::string traceCameraLine(const TracedCamera &c);

/** A trace read back. */
struct InterfaceTrace {
    /** A call, its pass (0 for the start-up's) and its index in that pass. */
    struct Call {
        uint64_t pass = 0;
        int offset = 0;
        std::string line; // as traceLine wrote it
    };
    std::vector<float> passes; // each pass's seconds, the first pass's first
    std::vector<Call> calls;
    /** The objects at the passes traceObjectsAt gives, by pass and id: their state, and where they are. */
    std::map<std::pair<uint64_t, int32_t>, std::pair<std::string, std::string>> objects;
    /** The game's variables as each pass began: the pass, and the line. */
    std::vector<std::pair<uint64_t, std::string>> variables;
    /** An object a spawn made: its pass, id, state and place, and the definition its call named. */
    struct Spawn {
        uint64_t pass = 0;
        int32_t id = 0;
        std::string state;
        std::string place;
        std::string odf;
    };
    std::vector<Spawn> spawns;
    /**
     * An input the run was given: the pass it came in (0 before the
     * first), and the input as traceInputLine has it, `input ` taken off.
     */
    struct Input {
        uint64_t pass = 0;
        std::string what;
    };
    std::vector<Input> inputs;
    /** The planets' turning (traceSpinLine), by id. */
    std::map<int32_t, float> spins;
    /** The crafts' hulls and shields (traceHullLine) at the passes traceObjectsAt gives, by pass and id. */
    struct Hull {
        float hull = 0;
        bool hasShields = false;
        float shields = 0;
    };
    std::map<std::pair<uint64_t, int32_t>, Hull> hulls;
    /** The hits, each at the pass it came in, in turn. */
    std::vector<std::pair<uint64_t, TracedHit>> hits;
    /** The crafts hits killed: the pass, and the craft. */
    std::vector<std::pair<uint64_t, int32_t>> deaths;
    /** The AI's draws, each at the pass it came in, in turn. */
    std::vector<std::pair<uint64_t, TracedDraw>> draws;
    /** The crafts' flight (traceFlightLine), by pass and id. */
    std::map<std::pair<uint64_t, int32_t>, TracedFlight> flights;
    /** The camera (traceCameraLine), by pass. */
    std::map<uint64_t, TracedCamera> cameras;
};

/** Reads a trace's lines; those of no kind written here are left out. */
InterfaceTrace readTrace(std::string_view text);

/** Two traces compared, pass by pass and call by call within a pass. */
struct TraceComparison {
    size_t hosted = 0;   // calls in the first trace
    size_t native = 0;   // and in the second, over the passes both have
    size_t compared = 0; // pairs at the same pass and index
    size_t matching = 0; // of those, the same slot, arguments and answer
    size_t near = 0;     // and the same slot and arguments, a float answer within kTraceTolerance, counted the same
    size_t otherSlot = 0;
    size_t otherArguments = 0; // the same slot, other arguments
    size_t otherAnswer = 0;    // the same slot and arguments, another answer
    size_t passes = 0;         // compared
    size_t passesMatching = 0; // with every call the same and as many
    /** The first pair that differs, or the first call one has and the other doesn't. */
    struct Divergence {
        bool found = false;
        uint64_t pass = 0;
        size_t index = 0; // in the pass
        int offset = -1;  // the hosted call's slot, or the native's when the hosted has none there
        std::string hosted;
        std::string native;
    } first;
    /** By the hosted call's slot: how many were compared, and how many of them matched. */
    std::map<int, std::pair<size_t, size_t>> bySlot;
    /**
     * The objects at the passes compared that traceObjectsAt gives, a count
     * an object a pass: in each, in both, of the same state (team, craft,
     * dead, removed), at the same place, and within kTraceTolerance of it;
     * and the furthest apart, of those in both.
     */
    size_t hostedObjects = 0;
    size_t nativeObjects = 0;
    size_t bothObjects = 0;
    size_t sameState = 0;
    size_t samePlace = 0;
    size_t nearPlace = 0;
    double furthest = 0;
    /**
     * Of those in both, the craft the program has moved since the first
     * pass it has them at, as STL12's shuttle: how many, within
     * kTraceTolerance of it, and the furthest apart.
     */
    size_t movedObjects = 0;
    size_t movedNear = 0;
    double movedFurthest = 0;
    /** The game's variables' values and changes, over the passes compared: in each, and in both at the same pass. */
    size_t hostedVariables = 0;
    size_t nativeVariables = 0;
    size_t sameVariables = 0;
    /**
     * The objects spawned over the passes compared, in each, in turn: how
     * many, how many at the same pass with the same id, of those of the
     * same definition (in any case) and state, and within kTraceTolerance
     * of the same place, the furthest apart; and a hash of each side's
     * definitions in turn (FNV-1a of their names in lower case).
     */
    size_t hostedSpawns = 0;
    size_t nativeSpawns = 0;
    size_t sameSpawns = 0;
    size_t sameSpawnDefinitions = 0;
    size_t nearSpawns = 0;
    double spawnFurthest = 0;
    uint64_t hostedSpawnHash = 0;
    uint64_t nativeSpawnHash = 0;
    /**
     * The fight, over the passes compared: the hits in each, and in both
     * at the same pass on the same craft by the same attacker, in turn;
     * the crafts killed in each, and in both at the same pass; and the
     * crafts' hulls and shields at the passes traceObjectsAt gives, in
     * each and both, how many within kTraceTolerance of each other on
     * both, and the furthest apart of either, and where.
     */
    size_t hostedHits = 0;
    size_t nativeHits = 0;
    size_t sameHits = 0;
    size_t hostedDeaths = 0;
    size_t nativeDeaths = 0;
    size_t sameDeaths = 0;
    size_t hostedHulls = 0;
    size_t nativeHulls = 0;
    size_t bothHulls = 0;
    size_t nearHulls = 0;
    double hullFurthest = 0;
    uint64_t hullFurthestPass = 0;
    /**
     * The crafts' flight, of each the hosted program moved: over the
     * passes both have it, the first, the first its node is further than
     * kTraceTolerance from the program's (0 for none), how many passes,
     * how many of them within kTraceTolerance, and the furthest apart.
     */
    struct Flight {
        uint64_t first = 0;
        uint64_t apart = 0;
        size_t both = 0;
        size_t near = 0;
        double furthest = 0;
    };
    std::map<int32_t, Flight> flights;
    /**
     * The camera, over the passes compared that both have it. Its events
     * in each, and in both at the same pass: the cinematics' starts and
     * ends (the director made and deleted), the shots' starts (the
     * director made, or its eye's progress going back) and ends (its
     * tracks all done). The passes the director's camera is held in
     * both, and the chase camera's in both: how many, within
     * kTraceTolerance of the same place and kAimTolerance of the same
     * forward, and the furthest apart in each; and the passes of the
     * same field of view, within a thousandth.
     */
    struct Camera {
        enum class Event { kCinematicStart, kCinematicEnd, kShotStart, kShotEnd };
        std::array<size_t, 4> hostedEvents = {};
        std::array<size_t, 4> nativeEvents = {};
        std::array<size_t, 4> sameEvents = {};
        /** The first event one has and the other doesn't at that pass, and which (0 for none). */
        uint64_t firstApart = 0;
        size_t passes = 0;
        size_t held = 0;
        size_t heldNear = 0;
        double heldFurthest = 0;
        double heldAim = 0;
        uint64_t heldFurthestPass = 0;
        size_t chase = 0;
        size_t chaseNear = 0;
        double chaseFurthest = 0;
        double chaseAim = 0;
        /** Of the chase camera's passes, the first further than kTraceTolerance or kAimTolerance (0 for none). */
        uint64_t chaseApart = 0;
        size_t sameFov = 0;
    } camera;
};

/** Compares the native game's trace with the hosted program's, over the passes both have. */
TraceComparison compareTraces(const InterfaceTrace &hosted, const InterfaceTrace &native);
/** Their cameras alone (TraceComparison::camera), over the first `passes`. */
TraceComparison::Camera compareCameraTraces(const std::map<uint64_t, TracedCamera> &hosted,
                                            const std::map<uint64_t, TracedCamera> &native, uint64_t passes);

/**
 * The answers a trace gave some slots, for the native game to give the
 * same where it doesn't answer as the program yet: each slot's EAX, by
 * the pass and the call's place among that slot's calls in it.
 */
struct TraceAnswers {
    std::vector<int> slots;
    std::map<std::pair<uint64_t, int>, std::vector<uint32_t>> answers;
    /** The answer to the `n`th call of `slot` in `pass`, if the trace has one. */
    bool find(uint64_t pass, int slot, size_t n, uint32_t &out) const;
};
/** The answers `trace` gave `slots`, those an integer (EAX or AL) only. */
TraceAnswers traceAnswers(const InterfaceTrace &trace, const std::vector<int> &slots);

} // namespace reluva::stlegacy
