// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/mission_host.h"

#include "common/pe.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/format.h"
#include "emulation/x86/win32.h"
#include "engines/stlegacy/missions/interface_trace.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <optional>

namespace reluva::stlegacy {

namespace {

using x86::Cpu;

// Room for the script at its base, 0x10000000, below the natives, as the
// mission probe has it.
constexpr uint32_t kMemory = 512u << 20;
// The clock the missions' C runtime reads, by the instructions run, so
// that a run goes the same way each time.
constexpr uint64_t kInstructionsPerMs = 50000;

// The sizes Legacy.exe news its objects with.
constexpr uint32_t kVariableSize = 0x24; // 0x4077b6
constexpr uint32_t kTimerSize = 0x28;    // 0x407876
constexpr uint32_t kScriptSize = 0x98;   // 0x419867
constexpr uint32_t kRuleSize = 0x80;     // 0x419e07
// The world's own isn't traced; its rules' engine is at +0x28 (0x4196d0).
constexpr uint32_t kWorldSize = 0x100;
constexpr uint32_t kRulesAt = 0x28;
// A timer below this has run out (0x6ad2fc).
constexpr float kExpired = 0.001f;
constexpr uint32_t kMinusOne = 0xbf800000u; // -1.0f, a new hot_float's value (0x419b4e)

// Where a variadic method's format is among its fixed arguments, after
// `this`: (flag, format) and (x, y, z, format).
int fixedArguments(int offset) {
    return offset == 0x334 ? 2 : 4;
}

float asFloat(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

uint32_t floatBits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

// FNV-1a, 64 bits, a word at a time.
void mix(uint64_t &hash, uint32_t word) {
    for (int i = 0; i < 4; ++i) {
        hash ^= uint8_t(word >> (8 * i));
        hash *= 1099511628211ull;
    }
}

std::string hex(uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%x", v);
    return buf;
}

} // namespace

struct MissionHost::Impl {
    Cpu cpu{kMemory};
    x86::Win32Process process{cpu, "Legacy.exe"};
    std::map<GameClass, uint32_t> tables;
    std::map<uint32_t, std::string> names; // for the log
    const x86::Win32Process::Module *script = nullptr;
    const x86::Win32Process::Module *rules = nullptr;
    // An address's place in the DLLs, for the interface's trace.
    TracePlace place = [this](uint32_t address) -> std::string {
        for (const x86::Win32Process::Module *m : {script, rules})
            if (m && address >= m->base && address - m->base < m->size) {
                char buf[24];
                std::snprintf(buf, sizeof buf, "+0x%x", address - m->base);
                return m->name + buf;
            }
        return {};
    };
};

MissionHost::MissionHost(MissionGame &game) : _game(game), _impl(std::make_unique<Impl>()) {
    _hash = 14695981039346656037ull;
    x86::Win32Process &p = _impl->process;
    // The missions' C runtime asks for thread-local storage and the time
    // as a FILETIME as it starts.
    p.useHostThreads();
    p.provideXpCalls();
    p.setProgram("Legacy.exe", "C:\\");
    p.milliseconds = [this] { return uint32_t(_impl->cpu.executed() / kInstructionsPerMs); };
    p.fixedDate = x86::Win32Process::kTestDate;
    p.timeStampFromClock();
    for (GameClass type : {GameClass::kScriptInterface, GameClass::kHotInt, GameClass::kDirtyInt, GameClass::kHotFloat,
                           GameClass::kTimerInt, GameClass::kCharacter, GameClass::kIIIE, GameClass::kScript})
        _impl->tables[type] = makeTable(type);
    _interface = newObject(GameClass::kScriptInterface, 0x10);
    _impl->names[_interface] = "ScriptInterface";
    _zeroVector = allocate(16);
    for (const GameObjectGetter &g : gameObjectGetters()) {
        uint32_t object = 0;
        if (g.type == GameClass::kCharacter) {
            object = newObject(g.type, kWorldSize);
            _impl->names[object] = g.name;
            const uint32_t engine = object + kRulesAt;
            _impl->cpu.write32(engine, _impl->tables[GameClass::kIIIE]);
            _impl->names[engine] = "IIIE of " + g.name;
        } else {
            object = newVariable(g.type, g.name);
        }
        _getters[g.offset] = object;
    }
}

MissionHost::~MissionHost() = default;

x86::Cpu &MissionHost::cpu() {
    return _impl->cpu;
}

uint32_t MissionHost::allocate(uint32_t size) {
    return _impl->process.memory().alloc(size);
}

uint32_t MissionHost::makeTable(GameClass type) {
    const bool isInterface = type == GameClass::kScriptInterface;
    const auto count = uint32_t(isInterface ? kScriptInterfaceSlots : int(methodsOf(type).size()));
    const uint32_t table = allocate(4 * count);
    for (uint32_t slot = 0; slot < count; ++slot) {
        const MethodAbi abi = isInterface ? scriptInterfaceMethod(int(slot)) : methodsOf(type)[slot];
        const int offset = int(4 * slot);
        char name[48];
        std::snprintf(name, sizeof name, "%s+0x%03x", className(type), unsigned(offset));
        _impl->cpu.write32(table + 4 * slot, _impl->cpu.addNative(name, [this, type, offset, abi](Cpu &cpu) {
            return invoke(cpu, type, offset, abi);
        }));
    }
    return table;
}

uint32_t MissionHost::newObject(GameClass type, uint32_t size) {
    const uint32_t object = allocate(size);
    _impl->cpu.write32(object, _impl->tables[type]);
    return object;
}

// As Legacy.exe's constructors leave them: an int's value -1 (0x419c25), a
// float's -1.0, a timer's value and time 0 (0x41b2ef); a dirty_int
// changed and on the changed list from the start (0x419afb, 0x419b01).
uint32_t MissionHost::newVariable(GameClass type, const std::string &name) {
    const uint32_t object = newObject(type, type == GameClass::kTimerInt ? kTimerSize : kVariableSize);
    Variable v;
    v.type = type;
    v.name = name;
    if (type == GameClass::kHotFloat)
        v.value = int32_t(kMinusOne);
    else if (type == GameClass::kTimerInt)
        v.value = 0;
    if (type == GameClass::kDirtyInt) {
        v.changed = true;
        _changed.insert(_changed.begin(), object);
    }
    _variables[object] = v;
    _impl->names[object] = std::string(className(type)) + " " + name;
    return object;
}

std::string MissionHost::text(uint32_t address, size_t max) const {
    const Cpu &cpu = _impl->cpu;
    if (!address || !cpu.valid(address, 1) || address >= cpu.nativeBase())
        return {};
    return cpu.string(address, max);
}

uint32_t MissionHost::variable(const std::string &name) const {
    for (const auto &[address, v] : _variables)
        if (v.name == name)
            return address;
    return 0;
}

int32_t MissionHost::value(uint32_t variable) const {
    const auto it = _variables.find(variable);
    return it == _variables.end() ? 0 : it->second.value;
}

float MissionHost::timeLeft(uint32_t variable) const {
    const auto it = _variables.find(variable);
    return it == _variables.end() ? 0 : it->second.time;
}

bool MissionHost::changedFlag(const Variable &v) const {
    // A dirty_int always reads as changed (0x419a90).
    return v.type == GameClass::kDirtyInt || v.changed;
}

void MissionHost::set(uint32_t variable, int32_t value) {
    const auto it = _variables.find(variable);
    if (it == _variables.end() || it->second.value == value)
        return;
    it->second.value = value;
    if (!changedFlag(it->second)) {
        it->second.changed = true;
        _changed.insert(_changed.begin(), variable);
    }
}

// +0x014: a hot_int's changed flag cleared (0x419ce0); a dirty_int's left
// (0x46d5a0); a timer's value, once it has run out, goes from 1 to 2 and
// from 2 to 0, its flag kept, which is cleared only at 0 (0x41b3b0).
void MissionHost::clearChanged(uint32_t variable) {
    Variable &v = _variables.at(variable);
    if (v.type == GameClass::kDirtyInt)
        return;
    if (v.type == GameClass::kTimerInt && v.value != 0) {
        v.value = v.value == 1 ? 2 : 0;
        return;
    }
    v.changed = false;
}

// +0x024 (0x41b460): a time under the least is run out at once; else the
// timer joins the running ones unless it is one already.
void MissionHost::startTimer(uint32_t timer, float seconds) {
    Variable &v = _variables.at(timer);
    if (seconds < kExpired) {
        stopTimer(timer);
        set(timer, 1);
        return;
    }
    if (!(v.time >= kExpired))
        _timers.insert(_timers.begin(), timer);
    v.time = seconds;
}

// +0x028 (0x41b380).
void MissionHost::stopTimer(uint32_t timer) {
    Variable &v = _variables.at(timer);
    if (v.time > 0)
        std::erase(_timers, timer);
    v.time = 0;
}

// +0x02c (0x41b3d0): what's left of the time is kept, even below zero.
void MissionHost::tick(uint32_t timer, float dt) {
    Variable &v = _variables.at(timer);
    if (!(v.time >= kExpired))
        return;
    v.time -= dt;
    if (v.time < kExpired) {
        ++_counts.timersExpired;
        set(timer, 1);
        std::erase(_timers, timer);
    }
}

void MissionHost::forget(uint32_t variable) {
    std::erase(_changed, variable);
    std::erase(_timers, variable);
    _variables.erase(variable);
}

uint32_t MissionHost::invoke(Cpu &cpu, GameClass type, int offset, const MethodAbi &abi) {
    const uint32_t esp = cpu.reg[Cpu::ESP];
    MissionCall call;
    call.offset = offset;
    call.from = cpu.read32(esp);
    call.x87 = abi.x87;
    uint32_t args = esp + 4;
    int shown = std::max(abi.pops, 0) / 4;
    uint32_t self = 0;
    if (abi.variadic) {
        self = cpu.read32(args);
        args += 4;
        shown = fixedArguments(offset);
    } else {
        self = cpu.reg[Cpu::ECX];
    }
    for (int i = 0; i < shown; ++i)
        call.args.push_back(cpu.read32(args + 4 * uint32_t(i)));
    if (abi.variadic)
        call.text = x86::formatPrintf(cpu, call.args.back(), args + 4 * uint32_t(shown));
    if (abi.pops < 0) {
        char buf[96];
        std::snprintf(buf, sizeof buf, "%s+0x%03x: how many bytes it pops isn't known", className(type),
                      unsigned(offset));
        cpu.abort(buf);
        return 0;
    }
    // IIIE's +0x000 adds a rule whose condition is given a team's value
    // (0x41a050); no mission calls it, so it isn't made, rather than run wrongly.
    if (type == GameClass::kIIIE && offset == 0x000) {
        cpu.abort("IIIE+0x000: not made");
        return 0;
    }
    ++_counts.calls;
    if (type == GameClass::kScriptInterface) {
        ++_counts.slots[offset];
        answerInterface(call);
    } else if (type == GameClass::kHotInt || type == GameClass::kDirtyInt || type == GameClass::kHotFloat ||
               type == GameClass::kTimerInt) {
        answerVariable(type, self, call);
    } else {
        answerOther(type, self, call);
    }
    cpu.reg[Cpu::EAX] = call.result;
    if (abi.x87)
        cpu.fpuPush(call.real);
    note(type, offset, self, call);
    return abi.variadic ? 0 : uint32_t(abi.pops);
}

void MissionHost::note(GameClass type, int offset, uint32_t self, const MissionCall &call) {
    mix(_hash, uint32_t(type));
    mix(_hash, uint32_t(offset));
    for (uint32_t a : call.args)
        mix(_hash, a);
    mix(_hash, call.x87 ? floatBits(float(call.real)) : call.result);
    if (trace && type == GameClass::kScriptInterface) {
        trace(traceLine(_impl->cpu, _impl->place, offset, call.args, call.result, call.real));
        for (const std::string &line : call.traced)
            trace(line);
    }
    if (!log)
        return;
    const auto name = _impl->names.find(self);
    char at[16];
    std::snprintf(at, sizeof at, " +0x%03x(", unsigned(offset));
    std::string line =
        (name == _impl->names.end() ? std::string(className(type)) + " " + hex(self) : name->second) + at;
    for (size_t i = 0; i < call.args.size(); ++i) {
        const uint32_t a = call.args[i];
        const auto named = _impl->names.find(a);
        std::string s = named != _impl->names.end() ? named->second : text(a, 64);
        const bool printable = !s.empty() && std::all_of(s.begin(), s.end(), [](char c) {
            return uint8_t(c) >= 0x20 && uint8_t(c) < 0x7f;
        });
        line += (i ? ", " : "") + (named != _impl->names.end() ? s : printable ? "\"" + s + "\"" : hex(a));
    }
    line += ")";
    if (call.x87) {
        char buf[32];
        std::snprintf(buf, sizeof buf, " = %g", call.real);
        line += buf;
    } else {
        line += " = " + hex(call.result);
    }
    if (type == GameClass::kScriptInterface && _counts.unanswered.count(offset) && call.result == 0)
        line += " (not answered)";
    log(line);
}

void MissionHost::answerInterface(MissionCall &call) {
    const int offset = call.offset;
    // +0x000 to +0x01c: make and delete a variable of each kind, by name;
    // the deletes call its destructor (0x407920).
    static const GameClass kKinds[] = {GameClass::kHotInt, GameClass::kDirtyInt, GameClass::kTimerInt,
                                       GameClass::kHotFloat};
    if (offset < 0x020) {
        const GameClass kind = kKinds[offset / 8];
        if (offset % 8 == 0) {
            call.result = newVariable(kind, text(call.args[0]));
            ++_counts.variables;
        } else if (call.args[0]) {
            forget(call.args[0]);
        }
        return;
    }
    if (const auto it = _getters.find(offset); it != _getters.end()) {
        call.result = it->second;
        return;
    }
    switch (offset) {
    case 0x530:
        _saveCallback = call.args[0];
        call.result = 1;
        return;
    case 0x538:
        _loadCallback = call.args[0];
        call.result = 1;
        return;
    case 0x534:
    case 0x53c:
        return;
    default:
        break;
    }
    // What a save callback writes and a load callback reads: the game's
    // saves aren't made yet, so each is told it worked (a 0 would end it).
    if (offset >= 0x540 && offset <= 0x56c) {
        call.result = 1;
        return;
    }
    if (_game.answer(*this, call))
        return;
    ++_counts.unanswered[offset];
    call.result = 0;
    call.real = 0;
    switch (offset) {
    case 0x34c: // a path's point by index (0x40b7d0)
    case 0x350: // an object's position, or a zero vector (0x40b790)
        call.result = _zeroVector;
        break;
    case 0x3b0: // a Vector3 in the caller's buffer, its first argument (0x409070)
        for (uint32_t i = 0; i < 12; i += 4)
            _impl->cpu.write32(call.args[0] + i, 0);
        call.result = call.args[0];
        break;
    default:
        break;
    }
}

void MissionHost::answerVariable(GameClass type, uint32_t self, MissionCall &call) {
    const auto it = _variables.find(self);
    if (it == _variables.end())
        return;
    Variable &v = it->second;
    switch (call.offset) {
    case 0x000: // the destructor, which returns itself
        call.result = self;
        forget(self);
        break;
    case 0x004: // a rule subscribed (0x419d50)
        v.subscribers.insert(v.subscribers.begin(), call.args[0]);
        ++_counts.subscriptions;
        break;
    case 0x008:
        std::erase(v.subscribers, call.args[0]);
        break;
    case 0x00c: // its rules queued, each once (0x419d00)
        for (uint32_t r : v.subscribers)
            if (const auto rule = _rules.find(r); rule != _rules.end() && !rule->second.queued) {
                rule->second.queued = true;
                _queue.insert(_queue.begin(), r);
            }
        break;
    case 0x010:
        call.result = changedFlag(v) ? 1 : 0;
        break;
    case 0x014:
        clearChanged(self);
        break;
    case 0x018:
        v.changed = true;
        break;
    case 0x01c:
        set(self, int32_t(call.args[0]));
        break;
    case 0x020:
        if (type == GameClass::kHotFloat)
            call.real = asFloat(uint32_t(v.value));
        else
            call.result = uint32_t(v.value);
        break;
    case 0x024:
        if (type == GameClass::kTimerInt)
            startTimer(self, asFloat(call.args[0]));
        break;
    case 0x028:
        if (type == GameClass::kTimerInt)
            stopTimer(self);
        break;
    case 0x02c:
        if (type == GameClass::kTimerInt)
            tick(self, asFloat(call.args[0]));
        break;
    case 0x030:
        call.real = v.time;
        break;
    default:
        break;
    }
}

void MissionHost::answerOther(GameClass type, uint32_t self, MissionCall &call) {
    switch (type) {
    case GameClass::kCharacter:
        if (call.offset == 0x000) {
            call.result = self + kRulesAt;
        } else if (call.offset == 0x004) {
            // The world's state is 1 (0x419555), so no script is dropped
            // to make room (0x41983f).
            const uint32_t s = newObject(GameClass::kScript, kScriptSize);
            Script script;
            script.name = text(call.args[0], 64);
            _scriptsByAddress[s] = script;
            _scripts.insert(_scripts.begin(), s);
            _impl->names[s] = "script " + script.name;
            ++_counts.scripts;
            call.result = s;
        }
        break;
    case GameClass::kIIIE:
        if (call.offset == 0x004) {
            const uint32_t r = allocate(kRuleSize);
            Rule rule;
            rule.condition = call.args[0];
            rule.action = call.args[1];
            rule.name = text(call.args[2]);
            _impl->names[r] = "rule " + rule.name;
            _rules[r] = rule;
            ++_counts.rules;
            call.result = r;
        } else if (call.offset == 0x00c) {
            // 0x419f00: out of the true rules, and gone.
            std::erase(_true, call.args[0]);
            std::erase(_queue, call.args[0]);
            _rules.erase(call.args[0]);
        }
        break;
    case GameClass::kScript:
        if (const auto it = _scriptsByAddress.find(self); it != _scriptsByAddress.end()) {
            it->second.steps.push_back(call.args[0]);
            ++_counts.steps;
        }
        break;
    default:
        break;
    }
}

Error MissionHost::callMission(const std::string &what, uint32_t function, const std::vector<uint32_t> &args,
                               uint32_t &result) {
    Cpu &cpu = _impl->cpu;
    // Visual C++'s code keeps the x87 stack empty between calls.
    cpu.fpu.top = 0;
    cpu.fpu.tags = 0xff;
    cpu.setInstructionLimit(instructionLimit);
    const uint64_t before = cpu.executed();
    result = 0;
    const Error e = cpu.call(function, args, result);
    _counts.instructions += cpu.executed() - before;
    if (e) {
        ++_counts.faults;
        if (log)
            log("fault in " + what + ": " + e.message);
        return Error::fail(what + ": " + e.message);
    }
    return Error::success();
}

Error MissionHost::load(const GameFiles &files, const std::string &script, const std::string &rules) {
    const auto read = [&](const std::string &name, std::vector<uint8_t> &bytes) -> Error {
        const std::optional<std::string> path = files.findByName(name);
        if (!path)
            return Error::fail("No " + name + " in " + files.install().string());
        if (Error e = files.read(*path, bytes))
            return e;
        PeImage pe;
        if (Error e = parsePe(bytes, pe))
            return Error::fail(name + ": " + e.message);
        if (pe.machine != 0x14c || pe.pe32Plus || !(pe.characteristics & 0x2000))
            return Error::fail(name + " isn't a 32-bit x86 DLL");
        return Error::success();
    };
    std::vector<uint8_t> scriptBytes;
    std::vector<uint8_t> rulesBytes;
    if (Error e = read(script, scriptBytes))
        return e;
    if (Error e = read(rules, rulesBytes))
        return e;
    x86::Win32Process &p = _impl->process;
    uint32_t result = 0;
    // The script first, then its ScriptExtendInterface (0x41b0b0): the
    // rules' start-up reads p_WORLD, which only that sets.
    if (Error e = p.load(script, scriptBytes, _impl->script))
        return Error::fail(script + ": " + e.message);
    if (_impl->script->entry) {
        if (Error e = callMission(script + "'s start-up", _impl->script->entry, {_impl->script->base, 1, 0}, result))
            return e;
        if (!result)
            return Error::fail(script + "'s start-up refused to load");
    }
    if (const uint32_t extend = _impl->script->exportAddress("ScriptExtendInterface")) {
        if (Error e = callMission("ScriptExtendInterface", extend, {_interface, kScriptInterfaceVersion}, result))
            return e;
        if (result != kScriptInterfaceVersion)
            return Error::fail("ScriptExtendInterface answered " + hex(result) + ", not " +
                               hex(kScriptInterfaceVersion) + ": the game refuses the mission");
    }
    // The rules, whose imports from the script bind to its exports, and
    // which register in their DllMain (0x41ad24).
    if (Error e = p.load(rules, rulesBytes, _impl->rules))
        return Error::fail(rules + ": " + e.message);
    if (_impl->rules->entry) {
        if (Error e = callMission(rules + "'s start-up", _impl->rules->entry, {_impl->rules->base, 1, 0}, result))
            return e;
        if (!result)
            return Error::fail(rules + "'s start-up refused to load");
    }
    _scriptInit = _impl->script->exportAddress("ScriptInit");
    return Error::success();
}

Error MissionHost::start() {
    if (!_scriptInit)
        return Error::success();
    uint32_t result = 0;
    return callMission("ScriptInit", _scriptInit, {}, result);
}

void MissionHost::pass(float dt) {
    ++_counts.passes;
    if (trace) {
        // The game's variables first, all at the first pass and those
        // changed since at the others, as the hosted program's trace has them.
        for (const auto &[offset, object] : _getters) {
            const auto v = _variables.find(object);
            if (v == _variables.end())
                continue;
            const auto told = _told.find(offset);
            if (told != _told.end() && told->second == v->second.value)
                continue;
            _told[offset] = v->second.value;
            trace(traceVariableLine(offset, uint32_t(v->second.value)));
        }
        trace(tracePassLine(_counts.passes, dt));
    }
    uint32_t result = 0;
    // The running timers (0x41b410), each taken before it's ticked, as one
    // that runs out leaves the list.
    const std::vector<uint32_t> timers = _timers;
    for (uint32_t t : timers)
        if (_variables.count(t))
            tick(t, dt);

    // The changed variables (0x419340): each tells its rules, is cleared,
    // and leaves the list once it reads as unchanged.
    for (size_t i = 0; i < _changed.size();) {
        const uint32_t v = _changed[i];
        for (uint32_t r : _variables.at(v).subscribers)
            if (const auto rule = _rules.find(r); rule != _rules.end() && !rule->second.queued) {
                rule->second.queued = true;
                _queue.insert(_queue.begin(), r);
            }
        clearChanged(v);
        if (changedFlag(_variables.at(v)))
            ++i;
        else
            _changed.erase(_changed.begin() + std::ptrdiff_t(i));
    }

    // The queued rules' conditions (0x419fd0): one whose answer changed
    // joins the true rules, or leaves them.
    for (size_t i = 0; i < _queue.size(); ++i) {
        const uint32_t r = _queue[i];
        const auto rule = _rules.find(r);
        if (rule == _rules.end())
            continue;
        rule->second.queued = false;
        ++_counts.conditions;
        if (callMission("the condition of rule " + rule->second.name, rule->second.condition, {}, result))
            continue;
        if (result == rule->second.last)
            continue;
        rule->second.last = result;
        if (result)
            _true.insert(_true.begin(), r);
        else
            std::erase(_true, r);
    }
    // The world's state is 1 (0x419555), so every true rule's action runs
    // (0x419ea0), the newest first; at 0 one would be drawn at random
    // (0x419e70).
    if (!_queue.empty() || !_true.empty())
        for (size_t i = 0; i < _true.size(); ++i) {
            const auto rule = _rules.find(_true[i]);
            if (rule == _rules.end())
                continue;
            ++_counts.actions;
            (void)callMission("the action of rule " + rule->second.name, rule->second.action, {}, result);
        }
    _queue.clear();

    // The scripts (0x419730), the oldest first: each runs its next step
    // (0x41ae20); one with none left, and not waiting, is dropped. A script
    // a step makes goes first in the list, and the walk goes on by index,
    // as the program's does.
    for (size_t i = _scripts.size(); i-- > 0;) {
        if (i >= _scripts.size())
            continue;
        const uint32_t s = _scripts[i];
        Script &script = _scriptsByAddress.at(s);
        if (script.next == script.steps.size()) {
            if (script.suspended)
                continue;
            _scripts.erase(_scripts.begin() + std::ptrdiff_t(i));
            _scriptsByAddress.erase(s);
            ++_counts.scriptsDone;
            continue;
        }
        if (script.suspended)
            continue;
        const uint32_t step = script.steps[script.next];
        ++_counts.stepsRun;
        // The step's answer isn't looked at (0x41ae51).
        (void)callMission("a step of script " + script.name, step, {s}, result);
        if (const auto again = _scriptsByAddress.find(s); again != _scriptsByAddress.end())
            ++again->second.next;
    }
}

bool MissionHost::suspend(uint32_t script) {
    const auto it = _scriptsByAddress.find(script);
    if (it == _scriptsByAddress.end())
        return false;
    ++it->second.suspended;
    return true;
}

bool MissionHost::resume(uint32_t script) {
    const auto it = _scriptsByAddress.find(script);
    if (it == _scriptsByAddress.end())
        return false;
    --it->second.suspended;
    return true;
}

} // namespace reluva::stlegacy
