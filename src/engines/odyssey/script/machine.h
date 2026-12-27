// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/odyssey/formats/ncs.h"
#include "engines/odyssey/formats/nwscript.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::odyssey {

class GFFStruct;

/** An object's number, as the scripts hold it. */
using ObjectId = uint32_t;
/**
 * The number for no object. Reluva's own: what the program uses isn't
 * traced, and nothing a script can see depends on it but
 * `OBJECT_INVALID`'s constant, 1 (docs/engines/odyssey/games/kotor/systems/scripts.md).
 */
constexpr ObjectId kInvalidObject = 0x7f000000;

/** The value of an engine structure (effect, event, location, talent), made and read by the routines alone. */
class EngineValue {
public:
    virtual ~EngineValue() = default;
    /** Whether two hold the same, for `EQUAL` and `NEQUAL`. */
    virtual bool equals(const EngineValue &other) const = 0;
};

/** One element of the stack: 4 bytes in the program, whatever its type. */
struct ScriptValue {
    uint8_t type = ncs_type::kInt; ///< As ncs.md's types: 3 to 6, or 0x10 plus an engine structure's number.
    int32_t integer = 0;           ///< An int, or an object's number.
    float real = 0;
    std::string text;
    std::shared_ptr<const EngineValue> engine; ///< nullptr for one never set.

    static ScriptValue ofInt(int32_t v);
    static ScriptValue ofFloat(float v);
    static ScriptValue ofString(std::string v);
    static ScriptValue ofObject(ObjectId v);
    /** An engine structure's, `structure` 0 to 3. */
    static ScriptValue ofEngine(int structure, std::shared_ptr<const EngineValue> v);
};

/**
 * Code held to run later, as `STORE_STATE` saves it for an `action`
 * argument: the script, where to go on, and the stack it needs, its
 * globals at the bottom.
 */
struct ScriptSituation {
    std::string name; ///< The script's resref.
    std::shared_ptr<const NCSScript> script;
    uint32_t resumeAt = 0;   ///< From the file's start, as jumps count.
    int32_t secondary = 0;   ///< The save's `SecondaryPtr`, kept as read (what it holds isn't traced).
    int32_t basePointer = 0; ///< In elements: where the globals end.
    std::vector<ScriptValue> stack;
    ObjectId self = kInvalidObject; ///< Who it runs as: `OBJECT_SELF`.
};

/** A routine call, as the routine sees it. */
class ScriptCall {
public:
    uint16_t routine = 0;
    const NWScriptRoutine *declaration = nullptr;
    ObjectId self = kInvalidObject;
    /**
     * By the declaration's order, those left out filled with their
     * defaults; a vector as three floats in one argument's `vector`.
     */
    struct Argument {
        ScriptValue value;
        std::array<float, 3> vector{};
    };
    std::vector<Argument> arguments;
    /** An `action` argument's code, the last `STORE_STATE`'s. */
    std::optional<ScriptSituation> action;

    int32_t intArgument(size_t i) const;
    float floatArgument(size_t i) const;
    const std::string &stringArgument(size_t i) const;
    ObjectId objectArgument(size_t i) const;
    std::array<float, 3> vectorArgument(size_t i) const;
    const std::shared_ptr<const EngineValue> &engineArgument(size_t i) const;

    /**
     * The value to give back, by the declaration's return type; one not
     * set gives that type's empty value.
     */
    ///@{
    void returnInt(int32_t v);
    void returnFloat(float v);
    void returnString(std::string v);
    void returnObject(ObjectId v);
    void returnVector(std::array<float, 3> v);
    void returnEngine(std::shared_ptr<const EngineValue> v);
    ///@}

    /** Stops the script, as an error in the routine does: `why` is given back by run(). */
    void abort(std::string why);

    // Read by the machine.
    std::optional<Argument> result;
    std::string aborted;
};

/**
 * A parameter's default, as `nwscript.nss` writes it: a number, a string,
 * `OBJECT_SELF` or `OBJECT_INVALID`, `[x,y,z]`, or one of `constants`'
 * names; an engine structure's is empty.
 * @return false if it has none, or none that reads.
 */
bool defaultArgument(const NWScriptParameter &parameter, ObjectId self, ScriptCall::Argument &out,
                     const NWScript *constants = nullptr);

/** What runs the routines a script calls. */
class ScriptHost {
public:
    virtual ~ScriptHost() = default;
    /** Runs `call.routine`, its arguments read; a routine not written should say so and give back nothing. */
    virtual void callRoutine(ScriptCall &call) = 0;
};

/**
 * Runs compiled scripts as Torlack's notes have NWScript's machine run
 * them (docs/engines/odyssey/games/kotor/systems/scripts.md).
 */
class ScriptMachine {
public:
    ScriptMachine(const NWScript &routines, ScriptHost &host);

    /** How a run ended. */
    struct Result {
        bool finished = false; ///< Whether it reached its last RETN.
        /** A `StartingConditional`'s value: the bottom of the stack when it ends, if an int. */
        std::optional<int32_t> value;
        std::string error; ///< Why it stopped, if not finished.
        size_t instructions = 0;
    };

    /** Runs a script from its first instruction as `self`. */
    Result run(std::shared_ptr<const NCSScript> script, const std::string &name, ObjectId self);
    /** Runs held code, from where it goes on. */
    Result resume(const ScriptSituation &situation);

    /**
     * How many instructions a run may take before it's stopped, as a
     * script that never ends would hang. Reluva's own: the program's
     * isn't traced.
     */
    void setInstructionLimit(size_t limit) { _limit = limit; }

private:
    struct Run;
    Result execute(Run &run);

    const NWScript &_routines;
    ScriptHost &_host;
    size_t _limit = 10'000'000;
};

/**
 * A held script written as the program writes one into a save (0x5d1440,
 * 0x5ce9f0), and read back (0x5cf390, 0x5ceb90). An engine structure's
 * value is written and read by the routines' side.
 */
class EngineValueSaver {
public:
    virtual ~EngineValueSaver() = default;
    virtual void save(int structure, const EngineValue *value, GFFStruct &element) const = 0;
    virtual std::shared_ptr<const EngineValue> load(int structure, const GFFStruct &element) const = 0;
};
void saveSituation(const ScriptSituation &situation, GFFStruct &out, const EngineValueSaver *engines);
/**
 * @param loadScript for a save with no `Code`: the script by its name, or
 *        nullptr.
 * @return An error naming what's missing or doesn't read.
 */
Error loadSituation(const GFFStruct &in, ScriptSituation &out, const EngineValueSaver *engines,
                    const std::function<std::shared_ptr<const NCSScript>(const std::string &)> &loadScript);

} // namespace reluva::odyssey
