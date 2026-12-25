// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/ucfb.h"

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

struct lua_State;

namespace reluva::zero {

/** A value given to a script or had from one. */
struct ScriptValue {
    /** What it is. A function, or anything else not here, comes as kOther. */
    enum class Kind : uint8_t { kNothing, kNumber, kText, kObject, kTable, kOther };
    Kind kind = Kind::kNothing;
    float number = 0;
    std::string text; ///< Bytes: a "wide" text is UTF-16 with its ending 0 (wideText).
    void *object = nullptr;
    std::vector<ScriptValue> items;            ///< Of a table: what's at 1, 2 and so on.
    std::map<std::string, ScriptValue> fields; ///< Of a table: what has a name.

    /** Nothing: Lua's nil. */
    ScriptValue() = default;
    /** A value of each kind. The scripts' "true" is 1, and their "false" nothing. */
    ///@{
    ScriptValue(float value) : kind(Kind::kNumber), number(value) {}
    ScriptValue(int value) : ScriptValue(float(value)) {}
    ScriptValue(bool value) : kind(value ? Kind::kNumber : Kind::kNothing), number(value ? 1.0f : 0.0f) {}
    ScriptValue(std::string value) : kind(Kind::kText), text(std::move(value)) {}
    ScriptValue(const char *value) : ScriptValue(std::string(value)) {}
    ScriptValue(const std::u16string &wide);
    static ScriptValue of(void *object);
    static ScriptValue table();
    ///@}

    /** A "wide" text's characters. */
    std::u16string wideText() const;
};

/** What a script gave a function it calls, by place from 0. */
class ScriptArgs {
public:
    /** How many there are. */
    int count() const { return _count; }
    /** What each is; the kind of one that isn't there is kNothing. */
    ScriptValue::Kind kind(int i) const;
    /** Whether it's there and isn't nothing, as the scripts' conditions have it. */
    bool isTrue(int i) const { return kind(i) != ScriptValue::Kind::kNothing; }
    /** Whether it's a number, or a text that reads as one. */
    bool isNumber(int i) const;
    /** One as a number, a text (a number is written out) or an object; `other` if it isn't. */
    ///@{
    float number(int i, float other = 0) const;
    std::string text(int i) const;
    std::u16string wideText(int i) const;
    void *object(int i) const;
    ///@}
    /** All of one, with what a table holds, down to a few tables deep. */
    ScriptValue value(int i) const;

private:
    friend class ScriptHost;
    ScriptArgs(lua_State *state, int count) : _state(state), _count(count) {}
    lua_State *_state;
    int _count;
};

/** What a function gives back to the script. */
using ScriptResults = std::vector<ScriptValue>;
/** A function of the program's that scripts call. */
using ScriptFunction = std::function<ScriptResults(const ScriptArgs &)>;

/**
 * Runs a game's compiled scripts, in Lua 4.0.1
 * (docs/engines/zero/games/swbf/formats/scripts.md). An error in one ends it, as
 * the game has it, and is kept in problems() and logged.
 */
class ScriptHost {
public:
    ScriptHost();
    ~ScriptHost();
    ScriptHost(const ScriptHost &) = delete;
    ScriptHost &operator=(const ScriptHost &) = delete;

    /** Gives the scripts a function by this name. */
    void add(const std::string &name, ScriptFunction function);
    /** Whether a "scr_" chunk's code can be read; what it does then doesn't matter. */
    static Error check(const UcfbChunk &script);
    /** Runs a "scr_" chunk's code. */
    Error run(const UcfbChunk &script);
    /** Runs a script written out, for tests. */
    Error runText(const std::string &code);
    /** Calls a function by name. False if there's none, or it failed. */
    bool call(const std::string &function, const ScriptResults &args = {});
    /** Calls a function in a table by their names, with the table first. */
    bool callIn(const std::string &table, const std::string &function, const ScriptResults &args = {});
    /** A global variable, and setting one. */
    ///@{
    ScriptValue global(const std::string &name) const;
    void setGlobal(const std::string &name, const ScriptValue &value);
    ///@}
    /** Sets what a table has in a global one, leaving the rest of that; makes it if it isn't there. */
    void mergeGlobal(const std::string &name, const ScriptValue &table);
    /** Lets go of what the scripts no longer use. */
    void collect();
    /** What went wrong in the scripts, once each. */
    const std::set<std::string> &problems() const { return _problems; }
    /** Where the scripts' random numbers start. */
    void seedRandom(uint32_t seed) { _seed = seed; }

private:
    struct Entry {
        ScriptHost *host;
        ScriptFunction function;
    };
    static int enter(lua_State *state);
    bool finishCall(int args, const std::string &what);
    void report(std::string message);

    lua_State *_state;
    std::map<std::string, Entry> _functions; // the scripts hold pointers to its entries
    std::set<std::string> _problems;
    std::string _running;
    uint32_t _seed = 1;
};

} // namespace reluva::zero
