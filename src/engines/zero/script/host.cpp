// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/script/host.h"

#include "common/log.h"
#include "common/random.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <string>

namespace reluva::zero {

namespace {

constexpr int kDeepestTable = 4;

void push(lua_State *state, const ScriptValue &value) {
    switch (value.kind) {
    case ScriptValue::Kind::kNumber:
        lua_pushnumber(state, value.number);
        break;
    case ScriptValue::Kind::kText:
        lua_pushlstring(state, value.text.data(), value.text.size());
        break;
    case ScriptValue::Kind::kObject:
        lua_pushuserdata(state, value.object);
        break;
    case ScriptValue::Kind::kTable:
        lua_newtable(state);
        for (size_t i = 0; i < value.items.size(); ++i) {
            push(state, value.items[i]);
            lua_rawseti(state, -2, int(i) + 1);
        }
        for (const auto &[name, field] : value.fields) {
            lua_pushlstring(state, name.data(), name.size());
            push(state, field);
            lua_rawset(state, -3);
        }
        break;
    default:
        lua_pushnil(state);
    }
}

ScriptValue::Kind kindAt(lua_State *state, int at) {
    switch (lua_type(state, at)) {
    case LUA_TNONE:
    case LUA_TNIL:
        return ScriptValue::Kind::kNothing;
    case LUA_TNUMBER:
        return ScriptValue::Kind::kNumber;
    case LUA_TSTRING:
        return ScriptValue::Kind::kText;
    case LUA_TUSERDATA:
        return ScriptValue::Kind::kObject;
    case LUA_TTABLE:
        return ScriptValue::Kind::kTable;
    default:
        return ScriptValue::Kind::kOther;
    }
}

// The text there. A number stays one, where lua_tostring would change it.
std::string textAt(lua_State *state, int at) {
    lua_pushvalue(state, at);
    std::string out;
    if (const char *text = lua_tostring(state, -1))
        out.assign(text, size_t(lua_strlen(state, -1)));
    lua_pop(state, 1);
    return out;
}

ScriptValue valueAt(lua_State *state, int at, int depth) {
    ScriptValue out;
    out.kind = kindAt(state, at);
    if (out.kind == ScriptValue::Kind::kNumber) {
        out.number = float(lua_tonumber(state, at));
    } else if (out.kind == ScriptValue::Kind::kText) {
        out.text = textAt(state, at);
    } else if (out.kind == ScriptValue::Kind::kObject) {
        out.object = lua_touserdata(state, at);
    } else if (out.kind == ScriptValue::Kind::kTable && depth < kDeepestTable && lua_stackspace(state) > 8) {
        const int table = at < 0 ? lua_gettop(state) + 1 + at : at;
        const int items = lua_getn(state, table);
        for (int i = 1; i <= items; ++i) {
            lua_rawgeti(state, table, i);
            out.items.push_back(valueAt(state, -1, depth + 1));
            lua_pop(state, 1);
        }
        lua_pushnil(state);
        while (lua_next(state, table) != 0) {
            if (lua_type(state, -2) == LUA_TSTRING)
                out.fields[textAt(state, -2)] = valueAt(state, -1, depth + 1);
            lua_pop(state, 1);
        }
    }
    return out;
}

// Sets a table's fields in the one on top of the stack; but not its functions, which aren't kept in it.
void merge(lua_State *state, const ScriptValue &table) {
    const int target = lua_gettop(state);
    const auto set = [state, target](const ScriptValue &value) {
        // The key is on top.
        if (value.kind == ScriptValue::Kind::kOther) {
            lua_pop(state, 1);
            return;
        }
        if (value.kind == ScriptValue::Kind::kTable) {
            lua_pushvalue(state, -1);
            lua_gettable(state, target);
            if (lua_istable(state, -1)) {
                merge(state, value);
                lua_pop(state, 2);
                return;
            }
            lua_pop(state, 1);
        }
        push(state, value);
        lua_settable(state, target);
    };
    for (size_t i = 0; i < table.items.size(); ++i) {
        lua_pushnumber(state, float(i + 1));
        set(table.items[i]);
    }
    for (const auto &[name, field] : table.fields) {
        lua_pushlstring(state, name.data(), name.size());
        set(field);
    }
}

// What's in a "scr_" chunk: its name and its code.
Error readScript(const UcfbChunk &script, std::string &title, UcfbChunk &code) {
    UcfbChunk name;
    if (!findChunk(script, tag("NAME"), name) || !findChunk(script, tag("BODY"), code) || code.size < 2)
        return Error::fail("A script without a name or code");
    title = name.text();
    // A 0 follows the code.
    --code.size;
    return Error::success();
}

} // namespace

ScriptValue::ScriptValue(const std::u16string &wide) : kind(Kind::kText) {
    for (const char16_t c : wide) {
        text += char(c & 0xff);
        text += char(c >> 8);
    }
    text.append(2, '\0');
}

ScriptValue ScriptValue::of(void *object) {
    ScriptValue out;
    out.kind = Kind::kObject;
    out.object = object;
    return out;
}

ScriptValue ScriptValue::table() {
    ScriptValue out;
    out.kind = Kind::kTable;
    return out;
}

std::u16string ScriptValue::wideText() const {
    std::u16string out;
    for (size_t i = 0; i + 1 < text.size(); i += 2) {
        const auto c = char16_t(uint8_t(text[i]) | uint8_t(text[i + 1]) << 8);
        if (c == 0)
            break;
        out += c;
    }
    return out;
}

ScriptValue::Kind ScriptArgs::kind(int i) const {
    return i >= 0 && i < _count ? kindAt(_state, i + 1) : ScriptValue::Kind::kNothing;
}

bool ScriptArgs::isNumber(int i) const {
    return i >= 0 && i < _count && lua_isnumber(_state, i + 1) != 0;
}

float ScriptArgs::number(int i, float other) const {
    return isNumber(i) ? float(lua_tonumber(_state, i + 1)) : other;
}

std::string ScriptArgs::text(int i) const {
    return i >= 0 && i < _count && lua_isstring(_state, i + 1) != 0 ? textAt(_state, i + 1) : std::string();
}

std::u16string ScriptArgs::wideText(int i) const {
    return ScriptValue(text(i)).wideText();
}

void *ScriptArgs::object(int i) const {
    return i >= 0 && i < _count ? lua_touserdata(_state, i + 1) : nullptr;
}

ScriptValue ScriptArgs::value(int i) const {
    return i >= 0 && i < _count ? valueAt(_state, i + 1, 0) : ScriptValue();
}

ScriptHost::ScriptHost() : _state(lua_open(0)) {
    lua_baselibopen(_state);
    lua_mathlibopen(_state);
    lua_strlibopen(_state);
    // Lua gives a script's errors to this.
    add("_ALERT", [this](const ScriptArgs &args) -> ScriptResults {
        report(args.text(0));
        return {};
    });
    add("print", [](const ScriptArgs &args) -> ScriptResults {
        std::string line;
        for (int i = 0; i < args.count(); ++i)
            line += (i ? "\t" : "") + (args.isTrue(i) ? args.text(i) : std::string("nil"));
        log::debug(1, "script: %s", line.c_str());
        return {};
    });
    // Lua's own takes its numbers from the C library: here, those of the one
    // the game was built with.
    add("random", [this](const ScriptArgs &args) -> ScriptResults {
        constexpr int kMost = 0x7fff;
        const double part = double(random::msvcRand(_seed) % kMost) / kMost;
        if (args.count() == 0)
            return {float(part)};
        const int low = args.count() == 1 ? 1 : int(args.number(0));
        const int high = int(args.number(args.count() == 1 ? 0 : 1));
        return {int(part * (high - low + 1)) + low};
    });
    add("randomseed", [this](const ScriptArgs &args) -> ScriptResults {
        _seed = uint32_t(int(args.number(0)));
        return {};
    });
}

ScriptHost::~ScriptHost() {
    lua_close(_state);
}

int ScriptHost::enter(lua_State *state) {
    // What add() put with the function comes after what the script gave.
    const auto *entry = static_cast<const Entry *>(lua_touserdata(state, -1));
    lua_pop(state, 1);
    const ScriptResults results = entry->function(ScriptArgs(state, lua_gettop(state)));
    for (const ScriptValue &value : results)
        push(state, value);
    return int(results.size());
}

void ScriptHost::add(const std::string &name, ScriptFunction function) {
    Entry &entry = _functions[name];
    entry = {this, std::move(function)};
    lua_pushuserdata(_state, &entry);
    lua_pushcclosure(_state, &ScriptHost::enter, 1);
    lua_setglobal(_state, name.c_str());
}

void ScriptHost::report(std::string message) {
    while (!message.empty() && message.back() == '\n')
        message.pop_back();
    if (!_running.empty())
        message = _running + ": " + message;
    if (_problems.insert(message).second)
        log::warning("script: %s", message.c_str());
}

Error ScriptHost::check(const UcfbChunk &script) {
    std::string title;
    UcfbChunk body;
    if (Error err = readScript(script, title, body))
        return err;
    // Lua 4 has no way to read a script but to run it: on its own it soon
    // stops for want of the program's functions.
    lua_State *state = lua_open(0);
    lua_register(state, "_ALERT", [](lua_State *) { return 0; });
    const int status = lua_dobuffer(state, reinterpret_cast<const char *>(body.data), body.size, ("@" + title).c_str());
    lua_close(state);
    return status == LUA_ERRSYNTAX ? Error::fail("Not a script Lua can read") : Error::success();
}

Error ScriptHost::run(const UcfbChunk &script) {
    std::string title;
    UcfbChunk body;
    if (Error err = readScript(script, title, body))
        return err;
    const std::string before = std::exchange(_running, title);
    // Scripts run others: what the first has on the stack stays.
    const int top = lua_gettop(_state);
    const int status =
        lua_dobuffer(_state, reinterpret_cast<const char *>(body.data), body.size, ("@" + title).c_str());
    lua_settop(_state, top);
    _running = before;
    return status == 0 ? Error::success() : Error::fail("The script " + title + " stopped with an error");
}

Error ScriptHost::runText(const std::string &code) {
    const int top = lua_gettop(_state);
    const int status = lua_dobuffer(_state, code.data(), code.size(), "@text");
    lua_settop(_state, top);
    return status == 0 ? Error::success() : Error::fail("The script stopped with an error");
}

bool ScriptHost::finishCall(int args, const std::string &what) {
    const std::string before = std::exchange(_running, what);
    const bool done = lua_call(_state, args, 0) == 0;
    _running = before;
    return done;
}

bool ScriptHost::call(const std::string &function, const ScriptResults &args) {
    lua_getglobal(_state, function.c_str());
    if (!lua_isfunction(_state, -1)) {
        lua_pop(_state, 1);
        return false;
    }
    for (const ScriptValue &value : args)
        push(_state, value);
    return finishCall(int(args.size()), function);
}

bool ScriptHost::callIn(const std::string &table, const std::string &function, const ScriptResults &args) {
    lua_getglobal(_state, table.c_str());
    if (!lua_istable(_state, -1)) {
        lua_pop(_state, 1);
        return false;
    }
    lua_pushstring(_state, function.c_str());
    lua_gettable(_state, -2);
    if (!lua_isfunction(_state, -1)) {
        lua_pop(_state, 2);
        return false;
    }
    lua_insert(_state, -2);
    for (const ScriptValue &value : args)
        push(_state, value);
    return finishCall(int(args.size()) + 1, table + "." + function);
}

ScriptValue ScriptHost::global(const std::string &name) const {
    lua_getglobal(_state, name.c_str());
    ScriptValue out = valueAt(_state, -1, 0);
    lua_pop(_state, 1);
    return out;
}

void ScriptHost::setGlobal(const std::string &name, const ScriptValue &value) {
    push(_state, value);
    lua_setglobal(_state, name.c_str());
}

void ScriptHost::mergeGlobal(const std::string &name, const ScriptValue &table) {
    lua_getglobal(_state, name.c_str());
    const bool there = lua_istable(_state, -1) != 0;
    if (there)
        merge(_state, table);
    lua_pop(_state, 1);
    if (!there)
        setGlobal(name, table);
}

void ScriptHost::collect() {
    lua_setgcthreshold(_state, 0);
}

} // namespace reluva::zero
