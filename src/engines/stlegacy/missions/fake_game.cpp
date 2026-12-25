// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/missions/fake_game.h"

#include "emulation/x86/format.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace reluva::stlegacy {

namespace {

using x86::Cpu;

// The sizes Legacy.exe news its objects with.
constexpr uint32_t kVariableSize = 0x24; // 0x4077b6
constexpr uint32_t kTimerSize = 0x28;    // 0x407876
constexpr uint32_t kScriptSize = 0x98;   // 0x419867
constexpr uint32_t kRuleSize = 0x80;     // 0x419e07
// The world's isn't traced: room enough for its rules' engine, at +0x28
// (0x4196d0).
constexpr uint32_t kWorldSize = 0x100;
constexpr uint32_t kRulesAt = 0x28;
constexpr uint32_t kNameRoom = 0x40;        // of a name kept in a script, at +4: the fake's, not traced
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

} // namespace

FakeGame::FakeGame(x86::Win32Process &process) : _process(process), _cpu(process.cpu()) {
    for (GameClass type : {GameClass::kScriptInterface, GameClass::kHotInt, GameClass::kDirtyInt, GameClass::kHotFloat,
                           GameClass::kTimerInt, GameClass::kCharacter, GameClass::kIIIE, GameClass::kScript})
        _tables[type] = makeTable(type);
    _interface = newObject(GameClass::kScriptInterface, 0x10, "");
    _zeroVector = alloc(16);
    _stream = alloc(0x40);
    _others[_stream] = "stream";
    for (const GameObjectGetter &g : gameObjectGetters()) {
        uint32_t object = 0;
        if (g.type == GameClass::kCharacter) {
            object = newObject(g.type, kWorldSize, g.name);
            const uint32_t rules = object + kRulesAt;
            _cpu.write32(rules, _tables[GameClass::kIIIE]);
            _objects[rules] = {GameClass::kIIIE, "of " + g.name};
        } else {
            object = newVariable(g.type, g.name);
        }
        _gameObjects[g.offset] = object;
    }
}

uint32_t FakeGame::alloc(uint32_t size) {
    return _process.memory().alloc(size);
}

uint32_t FakeGame::makeTable(GameClass type) {
    const bool isInterface = type == GameClass::kScriptInterface;
    const auto count = uint32_t(isInterface ? kScriptInterfaceSlots : int(methodsOf(type).size()));
    const uint32_t table = alloc(4 * count);
    for (uint32_t slot = 0; slot < count; ++slot) {
        const MethodAbi abi = isInterface ? scriptInterfaceMethod(int(slot)) : methodsOf(type)[slot];
        const int offset = int(4 * slot);
        char name[48];
        std::snprintf(name, sizeof name, "%s+0x%03x", className(type), unsigned(offset));
        _cpu.write32(table + 4 * slot, _cpu.addNative(name, [this, type, offset, abi](Cpu &cpu) {
            return invoke(cpu, type, offset, abi);
        }));
    }
    return table;
}

uint32_t FakeGame::newObject(GameClass type, uint32_t size, const std::string &name) {
    const uint32_t object = alloc(size);
    _cpu.write32(object, _tables[type]);
    _objects[object] = {type, name};
    return object;
}

// As Legacy.exe's constructors leave them: an int's value -1 (0x419c25), a
// float's -1.0, a timer's value and time 0 (0x41b2ef); a dirty_int's word
// at +4 set (0x419afb).
uint32_t FakeGame::newVariable(GameClass type, const std::string &name) {
    const uint32_t object = newObject(type, type == GameClass::kTimerInt ? kTimerSize : kVariableSize, name);
    if (type == GameClass::kHotInt || type == GameClass::kDirtyInt)
        _cpu.write32(object + 0x20, 0xffffffffu);
    else if (type == GameClass::kHotFloat)
        _cpu.write32(object + 0x20, kMinusOne);
    if (type == GameClass::kDirtyInt)
        _cpu.write16(object + 4, 1);
    return object;
}

std::string FakeGame::nameOf(uint32_t object) const {
    if (const auto it = _objects.find(object); it != _objects.end()) {
        if (it->second.type == GameClass::kScriptInterface)
            return className(it->second.type);
        return std::string(className(it->second.type)) + " " + it->second.name;
    }
    if (const auto it = _others.find(object); it != _others.end())
        return it->second;
    return {};
}

std::string FakeGame::text(uint32_t address, size_t max) const {
    return _cpu.valid(address, 1) ? _cpu.string(address, max) : std::string();
}

uint32_t FakeGame::invoke(Cpu &cpu, GameClass type, int offset, const MethodAbi &abi) {
    const uint32_t esp = cpu.reg[Cpu::ESP];
    Call call;
    call.type = type;
    call.offset = offset;
    call.from = cpu.read32(esp);
    call.x87 = abi.x87;
    uint32_t args = esp + 4;
    int shown = std::max(abi.pops, 0) / 4;
    if (abi.variadic) {
        call.self = cpu.read32(args);
        args += 4;
        shown = fixedArguments(offset);
    } else {
        call.self = cpu.reg[Cpu::ECX];
    }
    for (int i = 0; i < shown; ++i)
        call.args.push_back(cpu.read32(args + 4 * uint32_t(i)));
    if (abi.variadic)
        call.text = x86::formatPrintf(cpu, call.args.back(), args + 4 * uint32_t(shown));
    if (allow && !allow(call)) {
        cpu.abort("stopped by the host");
        return 0;
    }
    if (abi.pops < 0) {
        char buf[96];
        std::snprintf(buf, sizeof buf, "%s+0x%03x: how many bytes it pops isn't known", className(type),
                      unsigned(offset));
        cpu.abort(buf);
        return 0;
    }
    // IIIE's +0x000 adds a rule whose condition is given a team's value
    // (it sets the rule's +0x18, 0x41a09b, which the evaluator passes on,
    // 0x419ffc); +0x008 (0x419f40) isn't traced. No mission calls either,
    // so neither is made up, rather than answered wrongly.
    if (type == GameClass::kIIIE && (offset == 0x000 || offset == 0x008)) {
        char buf[64];
        std::snprintf(buf, sizeof buf, "%s+0x%03x: not made up", className(type), unsigned(offset));
        cpu.abort(buf);
        return 0;
    }
    ++_counts.calls;
    if (type == GameClass::kScriptInterface)
        _counts.slots.insert(offset);
    answer(call);
    cpu.reg[Cpu::EAX] = call.result;
    if (abi.x87)
        cpu.fpuPush(call.real);
    if (called)
        called(call);
    return abi.variadic ? 0 : uint32_t(abi.pops);
}

void FakeGame::answer(Call &call) {
    const uint32_t self = call.self;
    switch (call.type) {
    case GameClass::kScriptInterface:
        answerInterface(call);
        break;
    case GameClass::kHotInt:
    case GameClass::kDirtyInt:
    case GameClass::kHotFloat:
    case GameClass::kTimerInt:
        answerVariable(call);
        break;
    case GameClass::kCharacter:
        if (call.offset == 0x000) {
            call.result = self + kRulesAt;
        } else if (call.offset == 0x004) {
            const std::string name = text(call.args[0], kNameRoom - 1);
            call.result = newObject(GameClass::kScript, kScriptSize, name);
            _cpu.writeString(call.result + 4, name, kNameRoom);
            ++_counts.scripts;
        }
        break;
    case GameClass::kIIIE:
        if (call.offset == 0x004) {
            const Rule rule{alloc(kRuleSize), call.args[0], call.args[1], text(call.args[2], 256)};
            // Where the game keeps them (0x419e3e, 0x419e4c).
            _cpu.write32(rule.object + 0x10, rule.condition);
            _cpu.write32(rule.object + 0x14, rule.action);
            _others[rule.object] = "rule " + rule.name;
            _rules.push_back(rule);
            ++_counts.rules;
            call.result = rule.object;
        } else if (call.offset == 0x00c) {
            ++_counts.rulesRemoved;
        }
        break;
    case GameClass::kScript:
        _steps.push_back({self, call.args[0]});
        ++_counts.steps;
        break;
    }
}

void FakeGame::answerInterface(Call &call) {
    const int offset = call.offset;
    // +0x000 to +0x01c: make and delete a variable of each kind, by name;
    // the deletes call its destructor (0x407920).
    static const GameClass kKinds[] = {GameClass::kHotInt, GameClass::kDirtyInt, GameClass::kTimerInt,
                                       GameClass::kHotFloat};
    if (offset < 0x020) {
        const GameClass kind = kKinds[offset / 8];
        if (offset % 8 == 0) {
            call.result = newVariable(kind, text(call.args[0], 256));
            ++_counts.made[kind];
        } else if (call.args[0]) {
            const auto it = _objects.find(call.args[0]);
            ++_counts.deleted[it == _objects.end() ? kind : it->second.type];
        }
        return;
    }
    if (const auto it = _gameObjects.find(offset); it != _gameObjects.end()) {
        call.result = it->second;
        ++_counts.taken[_objects.at(it->second).type];
        return;
    }
    switch (offset) {
    case 0x34c: // a path's point by index (0x40b7d0)
    case 0x350: // an object's position, or a zero vector (0x40b790)
        call.result = _zeroVector;
        break;
    case 0x3b0: // a Vector3 returned in the caller's buffer, its first argument (0x409070)
        for (uint32_t i = 0; i < 12; i += 4)
            _cpu.write32(call.args[0] + i, 0);
        call.result = call.args[0];
        break;
    case 0x530:
        _saveCallback = call.args[0];
        ++_counts.callbacks;
        call.result = 1;
        break;
    case 0x538:
        _loadCallback = call.args[0];
        ++_counts.callbacks;
        call.result = 1;
        break;
    case 0x534:
    case 0x53c:
        ++_counts.callbacksRemoved;
        break;
    default:
        // What a save callback writes and a load callback reads; a 0 would
        // end them (test al, al after each).
        if (offset >= 0x540 && offset <= 0x56c) {
            ++_counts.streamCalls;
            call.result = 1;
        }
        break;
    }
}

void FakeGame::answerVariable(Call &call) {
    const uint32_t self = call.self;
    const bool real = call.type == GameClass::kHotFloat;
    switch (call.offset) {
    case 0x000: // the destructor, which returns itself
        call.result = self;
        break;
    case 0x004:
        ++_counts.subscribed[call.type];
        break;
    case 0x008:
        ++_counts.unsubscribed[call.type];
        break;
    // A dirty_int always reads as changed, and isn't cleared, as the game's
    // own table has it (0x6ad0c0: +0x010 mov ax,1 at 0x419a90; +0x014 a
    // bare ret, 0x46d5a0).
    case 0x010:
        call.result = call.type == GameClass::kDirtyInt ? 1 : _cpu.read16(self + 4);
        break;
    case 0x014:
        if (call.type != GameClass::kDirtyInt)
            _cpu.write16(self + 4, 0);
        break;
    case 0x018:
        _cpu.write16(self + 4, 1);
        break;
    case 0x01c:
        _cpu.write32(self + 0x20, call.args[0]);
        break;
    case 0x020:
        if (real)
            call.real = asFloat(_cpu.read32(self + 0x20));
        else
            call.result = _cpu.read32(self + 0x20);
        break;
    case 0x024: // a timer started, for a time in seconds
        _cpu.write32(self + 0x24, call.args[0]);
        break;
    case 0x030:
        call.real = asFloat(_cpu.read32(self + 0x24));
        break;
    default:
        break;
    }
}

} // namespace reluva::stlegacy
