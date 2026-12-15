// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_script.h"

#include "common/archive.h"
#include "common/content_names.h"
#include "common/content_read.h"
#include "common/content_write.h"

#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <new>
#include <set>
#include <type_traits>

namespace reluva {

namespace {

// How many instructions pass between the count hook's calls.
constexpr int kHookEvery = 1000;
// What a script may print, so a loop of prints can't fill the log.
constexpr size_t kLogLines = 200;
constexpr size_t kLogLine = 500;
constexpr size_t kLabelBytes = 100;
constexpr size_t kChoices = 32;
constexpr size_t kChoiceBytes = 64;
constexpr size_t kProblemBytes = 500;

bool validId(std::string_view id) {
    return !id.empty() && id.size() <= 32 && id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == id.npos;
}

std::string numberText(double value) {
    char text[32];
    const auto end = std::to_chars(text, text + sizeof text, value).ptr;
    return {text, end};
}

bool parseNumber(const std::string &text, double &out) {
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), out);
    return ec == std::errc() && end == text.data() + text.size() && std::isfinite(out);
}

// One run's state, reached from Lua through the state's extra space.
struct Runner {
    // First, so a pointer to the runner is one to it: how luaconf.h's
    // luai_matchstep calls it.
    luai_MatchStep step;
    const ContentScriptRun *run;
    size_t memory;
    uint64_t steps;
    bool entry;  // in check() or build(), where the files are
    bool closed; // finalizers run as the state closes, and may do nothing
    uint64_t readBytes;
    uint32_t readFiles;
    uint64_t writtenBytes;
    ContentScriptResult *result;
};
static_assert(std::is_standard_layout_v<Runner> && offsetof(Runner, step) == 0);

Runner &runner(lua_State *lua) {
    return **static_cast<Runner **>(lua_getextraspace(lua));
}

[[noreturn]] void tooLong(lua_State *lua, Runner &r) {
    // From now on every instruction fails again, so a pcall can't swallow it.
    lua_sethook(lua, [](lua_State *thread, lua_Debug *) { tooLong(thread, runner(thread)); }, LUA_MASKCOUNT, 1);
    const std::string message = "the script ran too long (more than " + std::to_string(r.run->limits.steps) + " steps)";
    luaL_error(lua, "%s", message.c_str());
    std::abort(); // luaL_error doesn't return
}

void countHook(lua_State *lua, lua_Debug *) {
    Runner &r = runner(lua);
    r.steps += kHookEvery;
    if (r.steps > r.run->limits.steps)
        tooLong(lua, r);
}

void matchStep(void *state) {
    auto *lua = static_cast<lua_State *>(state);
    Runner &r = runner(lua);
    if (++r.steps > r.run->limits.steps)
        tooLong(lua, r);
}

void *allocate(void *ud, void *ptr, size_t osize, size_t nsize) {
    auto &r = *static_cast<Runner *>(ud);
    // Without a block, osize is the kind of object asked for.
    const size_t old = ptr ? osize : 0;
    if (nsize == 0) {
        std::free(ptr);
        r.memory -= old;
        return nullptr;
    }
    if (nsize > old && nsize - old > r.run->limits.memoryBytes - r.memory)
        return nullptr;
    void *block = std::realloc(ptr, nsize);
    if (block)
        r.memory = r.memory - old + nsize;
    return block;
}

// Run `body`, turning a host failure into the script's error: Lua's own
// errors pass through as they are.
template<typename Body>
int guarded(lua_State *lua, Body body) {
    std::string failure;
    try {
        return body();
    } catch (const std::bad_alloc &) {
        failure = "out of memory";
    } catch (const std::exception &e) {
        failure = e.what();
    }
    return luaL_error(lua, "%s", failure.c_str());
}

// lua_pushfstring has no format for a 64-bit count.
[[noreturn]] void tooMany(lua_State *lua, const char *what, uint64_t limit, const char *unit) {
    const std::string message = std::string("the script ") + what + " " + std::to_string(limit) + " " + unit;
    luaL_error(lua, "%s", message.c_str());
    std::abort(); // luaL_error doesn't return
}

void requireEntry(lua_State *lua, const char *function) {
    const Runner &r = runner(lua);
    if (r.closed || !r.entry)
        luaL_error(lua, "reluva.%s works only in check() and build()", function);
}

void requireSettings(lua_State *lua, const char *function) {
    requireEntry(lua, function);
    if (runner(lua).run->level < ContentScriptLevel::kSettings)
        luaL_error(lua, "reluva.%s needs the settings level, which the player didn't allow", function);
}

// A name the script gives, normalized; RMS's own and scripts are never files to it.
std::string fileName(lua_State *lua, int arg, bool &reserved) {
    size_t size = 0;
    const char *text = luaL_checklstring(lua, arg, &size);
    const std::string name = normalizeArchiveName({text, size});
    if (!validContentName(name) || name.ends_with('/'))
        luaL_error(lua, "not a file's name: %s", name.c_str());
    reserved = isContentManagementName(name) || name == kContentScriptName;
    return name;
}

void countRead(lua_State *lua, Runner &r) {
    if (++r.readFiles > r.run->limits.readFiles)
        tooMany(lua, "reads more than", r.run->limits.readFiles, "files");
}

std::vector<std::string> listed(lua_State *lua, Runner &r, const std::string &folder) {
    countRead(lua, r);
    std::vector<std::string> names;
    for (std::string &entry : r.run->files->list(folder)) {
        const std::string whole = folder + entry;
        const std::string file = whole.ends_with('/') ? whole.substr(0, whole.size() - 1) : whole;
        if (!isContentManagementName(file) && file != kContentScriptName)
            names.push_back(std::move(entry));
    }
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    return names;
}

int luaRead(lua_State *lua) {
    requireEntry(lua, "read");
    bool reserved = false;
    const std::string name = fileName(lua, 1, reserved);
    return guarded(lua, [&] {
        Runner &r = runner(lua);
        countRead(lua, r);
        std::optional<std::vector<uint8_t>> bytes;
        if (!reserved)
            if (Error e = r.run->files->read(name, r.run->limits.readBytes - r.readBytes, bytes))
                return luaL_error(lua, "%s: %s", name.c_str(), e.message.c_str());
        if (!bytes) {
            lua_pushnil(lua);
            return 1;
        }
        r.readBytes += bytes->size();
        lua_pushlstring(lua, reinterpret_cast<const char *>(bytes->data()), bytes->size());
        return 1;
    });
}

int luaExists(lua_State *lua) {
    requireEntry(lua, "exists");
    bool reserved = false;
    const std::string name = fileName(lua, 1, reserved);
    return guarded(lua, [&] {
        const size_t slash = name.rfind('/');
        const std::string folder = slash == std::string::npos ? std::string() : name.substr(0, slash + 1);
        const auto names = listed(lua, runner(lua), folder);
        lua_pushboolean(lua, !reserved && std::binary_search(names.begin(), names.end(), name.substr(folder.size())));
        return 1;
    });
}

int luaList(lua_State *lua) {
    requireEntry(lua, "list");
    size_t size = 0;
    const char *text = luaL_optlstring(lua, 1, "", &size);
    std::string folder = normalizeArchiveName({text, size});
    if (!folder.empty() && !folder.ends_with('/'))
        folder += '/';
    if (!folder.empty() && !validContentName(folder.substr(0, folder.size() - 1)))
        luaL_error(lua, "not a folder's name: %s", folder.c_str());
    return guarded(lua, [&] {
        const auto names = listed(lua, runner(lua), folder);
        lua_createtable(lua, static_cast<int>(std::min<size_t>(names.size(), INT32_MAX)), 0);
        for (size_t i = 0; i < names.size(); ++i) {
            lua_pushlstring(lua, names[i].data(), names[i].size());
            lua_rawseti(lua, -2, static_cast<lua_Integer>(i + 1));
        }
        return 1;
    });
}

int luaWrite(lua_State *lua) {
    requireEntry(lua, "write");
    bool reserved = false;
    const std::string name = fileName(lua, 1, reserved);
    size_t size = 0;
    const char *data = luaL_checklstring(lua, 2, &size);
    Runner &r = runner(lua);
    const auto &limits = r.run->limits;
    if (reserved || !limits.writable || !limits.writable(name))
        luaL_error(lua, "the game can't be given %s", name.c_str());
    return guarded(lua, [&] {
        auto &files = r.result->files;
        const auto it = files.find(name);
        const uint64_t replaced = it == files.end() ? 0 : it->second.size();
        if (it == files.end()) {
            if (files.size() >= limits.writeFiles)
                tooMany(lua, "writes more than", limits.writeFiles, "files");
            // A file and a folder of the same name can't both be written.
            for (const auto &[other, bytes] : files)
                if (other.starts_with(name + "/") || name.starts_with(other + "/"))
                    return luaL_error(lua, "%s and %s can't both be written", other.c_str(), name.c_str());
        }
        if (size > limits.writeBytes - (r.writtenBytes - replaced))
            tooMany(lua, "writes more than", limits.writeBytes, "bytes");
        const auto *bytes = reinterpret_cast<const uint8_t *>(data);
        files[name].assign(bytes, bytes + size);
        r.writtenBytes = r.writtenBytes - replaced + size;
        return 0;
    });
}

void addLog(Runner &r, std::string line) {
    auto &log = r.result->log;
    if (log.size() > kLogLines)
        return;
    if (log.size() == kLogLines) {
        log.emplace_back("(more left out)");
        return;
    }
    if (line.size() > kLogLine)
        line.resize(kLogLine);
    log.push_back(std::move(line));
}

int luaLog(lua_State *lua) {
    // print's arguments, as tostring gives them, between tabs.
    std::string line;
    const int count = lua_gettop(lua);
    for (int i = 1; i <= count; ++i) {
        size_t size = 0;
        const char *text = luaL_tolstring(lua, i, &size);
        if (i > 1)
            line += '\t';
        line.append(text, std::min(size, kLogLine));
        lua_pop(lua, 1);
    }
    return guarded(lua, [&] {
        addLog(runner(lua), std::move(line));
        return 0;
    });
}

std::string stringField(lua_State *lua, const char *field, size_t limit, bool required) {
    lua_getfield(lua, 1, field);
    std::string out;
    if (lua_type(lua, -1) == LUA_TSTRING) {
        size_t size = 0;
        const char *text = lua_tolstring(lua, -1, &size);
        if (size > limit)
            luaL_error(lua, "reluva.option: %s is longer than %d bytes", field, static_cast<int>(limit));
        out.assign(text, size);
    } else if (required || !lua_isnil(lua, -1)) {
        luaL_error(lua, "reluva.option: %s must be text", field);
    }
    lua_pop(lua, 1);
    return out;
}

double numberField(lua_State *lua, const char *field) {
    lua_getfield(lua, 1, field);
    int isNumber = 0;
    const double value = lua_tonumberx(lua, -1, &isNumber);
    if (!isNumber || !std::isfinite(value))
        luaL_error(lua, "reluva.option: %s must be a number", field);
    lua_pop(lua, 1);
    return value;
}

// Push a kept value as the option's kind has it.
void pushValue(lua_State *lua, const ContentScriptOption &option, const std::string &value) {
    double number = 0;
    switch (option.kind) {
    case ContentScriptOption::Kind::kToggle:
        lua_pushboolean(lua, value == "1");
        break;
    case ContentScriptOption::Kind::kNumber:
        parseNumber(value, number);
        // A whole number as an integer, as the script would write it.
        if (std::floor(number) == number && std::abs(number) < 0x1p53)
            lua_pushinteger(lua, static_cast<lua_Integer>(number));
        else
            lua_pushnumber(lua, number);
        break;
    case ContentScriptOption::Kind::kChoice:
        lua_pushlstring(lua, value.data(), value.size());
        break;
    }
}

int luaOption(lua_State *lua) {
    Runner &r = runner(lua);
    if (r.closed || r.entry)
        luaL_error(lua, "reluva.option works only at the script's top");
    if (!lua_istable(lua, 1))
        luaL_error(lua, "reluva.option: give it a table");
    ContentScriptOption option;
    option.id = stringField(lua, "id", 32, true);
    if (!validId(option.id))
        luaL_error(lua, "reluva.option: an id is 1 to 32 of a-z, 0-9 and _");
    option.label = stringField(lua, "label", kLabelBytes, false);
    if (option.label.empty())
        option.label = option.id;
    const std::string kind = stringField(lua, "kind", 16, true);
    lua_getfield(lua, 1, "default");
    const int defaultAt = lua_gettop(lua);
    if (kind == "toggle") {
        if (!lua_isboolean(lua, defaultAt))
            luaL_error(lua, "reluva.option: a toggle's default is true or false");
        option.defaultValue = lua_toboolean(lua, defaultAt) ? "1" : "0";
    } else if (kind == "number") {
        option.kind = ContentScriptOption::Kind::kNumber;
        option.min = numberField(lua, "min");
        option.max = numberField(lua, "max");
        int isNumber = 0;
        const double value = lua_tonumberx(lua, defaultAt, &isNumber);
        if (!isNumber || !(option.min <= value && value <= option.max))
            luaL_error(lua, "reluva.option: a number's default must be from min to max");
        option.defaultValue = numberText(value);
    } else if (kind == "choice") {
        option.kind = ContentScriptOption::Kind::kChoice;
        lua_getfield(lua, 1, "choices");
        if (!lua_istable(lua, -1))
            luaL_error(lua, "reluva.option: a choice needs its choices");
        const auto count = luaL_len(lua, -1);
        if (count < 1 || count > static_cast<lua_Integer>(kChoices))
            luaL_error(lua, "reluva.option: a choice has 1 to %d choices", static_cast<int>(kChoices));
        for (lua_Integer i = 1; i <= count; ++i) {
            lua_rawgeti(lua, -1, i);
            size_t size = 0;
            const char *text = lua_tolstring(lua, -1, &size);
            if (lua_type(lua, -1) != LUA_TSTRING || size == 0 || size > kChoiceBytes)
                luaL_error(lua, "reluva.option: each choice is text of 1 to %d bytes", static_cast<int>(kChoiceBytes));
            option.choices.emplace_back(text, size);
            lua_pop(lua, 1);
        }
        lua_pop(lua, 1);
        size_t size = 0;
        const char *text = lua_type(lua, defaultAt) == LUA_TSTRING ? lua_tolstring(lua, defaultAt, &size) : nullptr;
        option.defaultValue = text ? std::string(text, size) : std::string();
        if (std::find(option.choices.begin(), option.choices.end(), option.defaultValue) == option.choices.end())
            luaL_error(lua, "reluva.option: a choice's default must be one of its choices");
    } else {
        luaL_error(lua, "reluva.option: kind is toggle, number or choice");
    }
    return guarded(lua, [&] {
        auto &options = r.result->options;
        if (std::any_of(options.begin(), options.end(), [&](const auto &o) { return o.id == option.id; }))
            return luaL_error(lua, "reluva.option: %s is given twice", option.id.c_str());
        if (options.size() >= r.run->limits.options)
            tooMany(lua, "has more than", r.run->limits.options, "settings");
        // The player's value, where the player let it have settings.
        std::string value = option.defaultValue;
        const auto &settings = r.run->data.settings;
        if (const auto it = settings.find(option.id); r.run->level >= ContentScriptLevel::kSettings &&
                                                      it != settings.end() &&
                                                      validContentScriptValue(option, it->second))
            value = it->second;
        options.push_back(option);
        pushValue(lua, options.back(), value);
        return 1;
    });
}

size_t storedSize(const std::map<std::string, std::string> &stored) {
    size_t total = 0;
    for (const auto &[key, value] : stored)
        total += key.size() + value.size();
    return total;
}

int luaStore(lua_State *lua) {
    requireSettings(lua, "store");
    size_t size = 0;
    const char *text = luaL_checklstring(lua, 1, &size);
    const std::string key(text, size);
    if (!validId(key))
        luaL_error(lua, "reluva.store: a name is 1 to 32 of a-z, 0-9 and _");
    const bool remove = lua_isnoneornil(lua, 2);
    const char *value = remove ? "" : luaL_checklstring(lua, 2, &size);
    return guarded(lua, [&] {
        Runner &r = runner(lua);
        auto stored = r.result->data.stored;
        if (remove)
            stored.erase(key);
        else
            stored[key].assign(value, size);
        if (storedSize(stored) > r.run->limits.storedBytes)
            tooMany(lua, "keeps more than", r.run->limits.storedBytes, "bytes");
        r.result->data.stored = std::move(stored);
        return 0;
    });
}

int luaStored(lua_State *lua) {
    requireSettings(lua, "stored");
    const std::string key = luaL_checkstring(lua, 1);
    const auto &stored = runner(lua).result->data.stored;
    if (const auto it = stored.find(key); it != stored.end())
        lua_pushlstring(lua, it->second.data(), it->second.size());
    else
        lua_pushnil(lua);
    return 1;
}

// math.randomseed with a seed only: without one it would take the time.
int luaRandomSeed(lua_State *lua) {
    luaL_checknumber(lua, 1);
    lua_pushvalue(lua, lua_upvalueindex(1));
    lua_insert(lua, 1);
    lua_call(lua, lua_gettop(lua) - 1, LUA_MULTRET);
    return lua_gettop(lua);
}

// The libraries a script gets, without anything that reaches outside
// Lua (files, the clock, programs) or loads code but its own text.
void openLibraries(lua_State *lua, ContentScriptLevel level) {
    const std::pair<const char *, lua_CFunction> libraries[] = {
        {LUA_GNAME, luaopen_base},       {LUA_STRLIBNAME, luaopen_string}, {LUA_TABLIBNAME, luaopen_table},
        {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8},  {LUA_COLIBNAME, luaopen_coroutine},
    };
    for (const auto &[name, open] : libraries) {
        luaL_requiref(lua, name, open, 1);
        lua_pop(lua, 1);
    }
    for (const char *name : {"dofile", "loadfile", "load", "collectgarbage"}) {
        lua_pushnil(lua);
        lua_setglobal(lua, name);
    }
    lua_pushcfunction(lua, luaLog);
    lua_setglobal(lua, "print");
    lua_getglobal(lua, LUA_STRLIBNAME);
    lua_pushnil(lua);
    lua_setfield(lua, -2, "dump");
    lua_pop(lua, 1);
    // Seeded alike every run, as the tables are.
    lua_getglobal(lua, LUA_MATHLIBNAME);
    lua_getfield(lua, -1, "randomseed");
    lua_pushvalue(lua, -1);
    lua_pushinteger(lua, 0);
    lua_call(lua, 1, 0);
    lua_pushcclosure(lua, luaRandomSeed, 1);
    lua_setfield(lua, -2, "randomseed");
    lua_pop(lua, 1);

    const luaL_Reg functions[] = {
        {"read", luaRead},     {"exists", luaExists}, {"list", luaList},     {"write", luaWrite}, {"log", luaLog},
        {"option", luaOption}, {"store", luaStore},   {"stored", luaStored}, {nullptr, nullptr},
    };
    luaL_newlib(lua, functions);
    lua_pushstring(lua, contentScriptLevelName(level));
    lua_setfield(lua, -2, "level");
    lua_setglobal(lua, "reluva");
}

// Call the global `name`, a function, if the script has one.
int callEntry(lua_State *lua, const char *name, int results) {
    lua_getglobal(lua, name);
    if (lua_isnil(lua, -1)) {
        lua_pop(lua, 1);
        return LUA_OK;
    }
    if (!lua_isfunction(lua, -1)) {
        lua_pop(lua, 1);
        lua_pushfstring(lua, "%s must be a function", name);
        return LUA_ERRRUN;
    }
    return lua_pcall(lua, 0, results, 0);
}

// Finalizers run as the state closes: by then the script may do nothing.
struct CloseState {
    void operator()(lua_State *lua) const {
        runner(lua).closed = true;
        lua_close(lua);
    }
};

} // namespace

const char *contentScriptLevelName(ContentScriptLevel level) {
    switch (level) {
    case ContentScriptLevel::kContent:
        return "content";
    case ContentScriptLevel::kSettings:
        return "settings";
    default:
        return "none";
    }
}

const char *contentScriptLevelDescription(ContentScriptLevel level) {
    switch (level) {
    case ContentScriptLevel::kContent:
        return "read the game's and its mods' files, and add or change files for the game";
    case ContentScriptLevel::kSettings:
        return "read the game's and its mods' files, add or change files for the game, show settings on its "
               "mod's page, keep its own data, and stop a start it finds can't work";
    default:
        return "nothing: it doesn't run";
    }
}

Error parseContentScriptHeader(std::span<const uint8_t> script, ContentScriptLevel &wants) {
    std::string_view text(reinterpret_cast<const char *>(script.data()), script.size());
    auto line = [&text]() {
        const size_t end = text.find('\n');
        std::string_view out = text.substr(0, end);
        text.remove_prefix(end == text.npos ? text.size() : end + 1);
        if (out.ends_with('\r'))
            out.remove_suffix(1);
        return out;
    };
    if (line() != "-- reluva-script 1")
        return Error::fail("not a Reluva script: its first line isn't \"-- reluva-script 1\"");
    const std::string_view level = line();
    if (level == "-- level content")
        wants = ContentScriptLevel::kContent;
    else if (level == "-- level settings")
        wants = ContentScriptLevel::kSettings;
    else
        return Error::fail("its second line must be \"-- level content\" or \"-- level settings\"");
    return Error::success();
}

bool validContentScriptValue(const ContentScriptOption &option, const std::string &value) {
    double number = 0;
    switch (option.kind) {
    case ContentScriptOption::Kind::kToggle:
        return value == "0" || value == "1";
    case ContentScriptOption::Kind::kNumber:
        return parseNumber(value, number) && option.min <= number && number <= option.max;
    case ContentScriptOption::Kind::kChoice:
        return std::find(option.choices.begin(), option.choices.end(), value) != option.choices.end();
    }
    return false;
}

Error runContentScript(std::span<const uint8_t> script, const std::string &chunk, const ContentScriptRun &run,
                       ContentScriptResult &out) {
    if (run.level == ContentScriptLevel::kNone)
        return Error::fail("The script isn't allowed to run");
    if (script.size() > run.limits.scriptBytes)
        return Error::fail("The script is larger than " + std::to_string(run.limits.scriptBytes) + " bytes");
    ContentScriptResult result;
    result.data = run.data;
    Runner r{matchStep, &run, 0, 0, false, false, 0, 0, 0, &result};
    std::unique_ptr<lua_State, CloseState> state(lua_newstate(allocate, &r));
    if (!state)
        return Error::fail("The script's limits leave it no memory");
    lua_State *lua = state.get();
    *static_cast<Runner **>(lua_getextraspace(lua)) = &r;
    lua_sethook(lua, countHook, LUA_MASKCOUNT, kHookEvery);

    auto failed = [&](int status) {
        if (status == LUA_ERRMEM)
            return Error::fail(chunk + ": the script needs more than " + std::to_string(run.limits.memoryBytes) +
                               " bytes of memory");
        const char *message = lua_tostring(lua, -1);
        return Error::fail(message ? message : chunk + ": the script failed");
    };
    // The libraries open under the limits too: memory may run out here.
    lua_pushcfunction(lua, [](lua_State *thread) {
        openLibraries(thread, runner(thread).run->level);
        return 0;
    });
    if (int status = lua_pcall(lua, 0, 0, 0))
        return failed(status);
    // Text only: Lua's compiled form can break out of the interpreter.
    const std::string name = "=" + chunk;
    if (int status =
            luaL_loadbufferx(lua, reinterpret_cast<const char *>(script.data()), script.size(), name.c_str(), "t");
        status || (status = lua_pcall(lua, 0, 0, 0)))
        return failed(status);
    if (run.files) {
        r.entry = true;
        if (run.level >= ContentScriptLevel::kSettings) {
            if (int status = callEntry(lua, "check", 1))
                return failed(status);
            if (lua_gettop(lua) > 0 && !lua_isnil(lua, -1)) {
                size_t size = 0;
                const char *text = lua_type(lua, -1) == LUA_TSTRING ? lua_tolstring(lua, -1, &size) : nullptr;
                if (!text || size == 0)
                    return Error::fail(chunk + ": check() must give nil or why the game can't start");
                result.problem.assign(text, std::min(size, kProblemBytes));
            }
            lua_settop(lua, 0);
        }
        if (result.problem.empty())
            if (int status = callEntry(lua, "build", 0))
                return failed(status);
    }
    state.reset();
    out = std::move(result);
    return Error::success();
}

std::filesystem::path contentScriptDataPath(const std::filesystem::path &savePath, const std::string &localId) {
    return savePath / "scripts" / (localId + ".txt");
}

namespace {

constexpr std::string_view kDataHeader = "reluva-script-data 1";

std::string hex(std::string_view bytes) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const char c : bytes) {
        const auto b = static_cast<uint8_t>(c);
        out += kDigits[b >> 4];
        out += kDigits[b & 15];
    }
    return out;
}

bool unhex(std::string_view text, std::string &out) {
    if (text.size() % 2)
        return false;
    out.clear();
    for (size_t i = 0; i < text.size(); i += 2) {
        uint8_t b = 0;
        const auto [end, ec] = std::from_chars(text.data() + i, text.data() + i + 2, b, 16);
        if (ec != std::errc() || end != text.data() + i + 2)
            return false;
        out += static_cast<char>(b);
    }
    return true;
}

} // namespace

Error loadContentScriptData(const std::filesystem::path &file, size_t limit, ContentScriptData &out) {
    std::error_code ec;
    if (std::filesystem::symlink_status(file, ec).type() == std::filesystem::file_type::not_found) {
        out = {};
        return Error::success();
    }
    std::vector<uint8_t> bytes;
    if (Error e = readContentFile(file, limit, bytes))
        return e;
    std::string_view text(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    ContentScriptData data;
    bool first = true;
    while (!text.empty()) {
        const size_t end = text.find('\n');
        if (end == text.npos)
            return Error::fail(file.generic_string() + ": not ended");
        const std::string_view line = text.substr(0, end);
        text.remove_prefix(end + 1);
        if (first) {
            if (line != kDataHeader)
                return Error::fail(file.generic_string() + ": not a script's data");
            first = false;
            continue;
        }
        const size_t space = line.find(' ');
        const size_t second = space == line.npos ? line.npos : line.find(' ', space + 1);
        if (second == line.npos)
            return Error::fail(file.generic_string() + ": a line isn't \"<kind> <name> <value>\"");
        const std::string_view kind = line.substr(0, space);
        const std::string key(line.substr(space + 1, second - space - 1));
        std::string value;
        auto *into = kind == "setting" ? &data.settings : kind == "stored" ? &data.stored : nullptr;
        if (!into || !validId(key) || !unhex(line.substr(second + 1), value) || !into->emplace(key, value).second)
            return Error::fail(file.generic_string() + ": a line isn't \"<kind> <name> <value>\"");
    }
    if (first)
        return Error::fail(file.generic_string() + ": not a script's data");
    out = std::move(data);
    return Error::success();
}

Error saveContentScriptData(const std::filesystem::path &file, const ContentScriptData &data) {
    std::string text(kDataHeader);
    text += '\n';
    for (const auto &[key, value] : data.settings)
        text += "setting " + key + " " + hex(value) + "\n";
    for (const auto &[key, value] : data.stored)
        text += "stored " + key + " " + hex(value) + "\n";
    return replaceContentRecord(file, text);
}

ContentScriptFiles contentScriptFiles(const std::shared_ptr<const SearchSet> &view) {
    const auto read = [view](const std::string &name, uint64_t limit, std::optional<std::vector<uint8_t>> &out) {
        const Archive *archive = view->find(name);
        if (!archive) {
            out.reset();
            return Error::success();
        }
        std::vector<uint8_t> bytes;
        std::unique_ptr<ContentReader> reader;
        if (!archive->openReader(name, {limit, limit}, reader)) {
            if (reader->size() > limit)
                return Error::fail(name + " is larger than a script may read");
            if (Error err = reader->read(reader->size(), bytes))
                return err;
        } else {
            if (Error err = archive->read(name, bytes))
                return err;
            if (bytes.size() > limit)
                return Error::fail(name + " is larger than a script may read");
        }
        out = std::move(bytes);
        return Error::success();
    };
    const auto list = [view](const std::string &folder) {
        std::set<std::string> names;
        for (const std::string &file : view->list()) {
            const std::string name = normalizeArchiveName(file);
            if (!name.starts_with(folder))
                continue;
            const std::string rest = name.substr(folder.size());
            const auto slash = rest.find('/');
            names.insert(slash == std::string::npos ? rest : rest.substr(0, slash + 1));
        }
        return std::vector<std::string>(names.begin(), names.end());
    };
    return {read, list};
}

bool portableContentScriptName(std::string_view name) {
    if (name.size() > 200 || name.find_first_of("<>:\"|?*\\") != std::string_view::npos)
        return false;
    for (size_t start = 0; start <= name.size();) {
        const size_t end = (std::min)(name.find('/', start), name.size());
        const std::string_view part = name.substr(start, end - start);
        if (part.ends_with('.') || part.ends_with(' '))
            return false;
        start = end + 1;
    }
    return std::none_of(name.begin(), name.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20; });
}

} // namespace reluva
