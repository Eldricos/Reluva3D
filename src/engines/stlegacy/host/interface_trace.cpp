// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/host/interface_trace.h"

#include "common/fs.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "engines/stlegacy/host/game_process.h"
#include "engines/stlegacy/missions/interface_trace.h"
#include "engines/stlegacy/missions/script_interface.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>

namespace reluva::stlegacy {

namespace {

using x86::Cpu;

// Where each release has ScriptInterfaceImp's table, the missions'
// pass (0x419380 in 1.0, found in the others by its code), the id
// table (0x76705c, read by 0x485eb0), the list of planets (0x789a90,
// which the warp's check walks, 0x4abfd8; in the others found by its
// code), Craft's hit (its vtable's +0xd4, 0x4aaf40) and the random
// numbers' generator its damage draws from (0x7d2704, as 0x62eaf0 reads
// it); the generator's draw and its draw of a share (0x62eaf0, 0x62ec20),
// and where the AI's and the weapons' draws come back to (TracedDraw's
// order: 0x442d8c, 0x443415, 0x444866, 0x4a6aa6, 0x4a6c0e, 0x63a661;
// found in the others by their code).
struct Addresses {
    const char *version;
    uint32_t table;
    uint32_t pass;
    uint32_t ids;
    uint32_t planets;
    uint32_t hit;
    uint32_t random;
    uint32_t draw;
    uint32_t share;
    std::array<uint32_t, 6> drawn;
    uint32_t camera;   // the render camera's pointer
    uint32_t director; // the cineractive director's
    uint32_t chase;    // the game camera's frame (0x52c8d0)
    uint32_t statics;  // and its statics' first (0x79b56c)
};
constexpr Addresses kReleases[] = {
    {"1.0",
     0x6ab314,
     0x419380,
     0x76705c,
     0x789a90,
     0x4aaf40,
     0x7d2704,
     0x62eaf0,
     0x62ec20,
     {0x442d8c, 0x443415, 0x444866, 0x4a6aa6, 0x4a6c0e, 0x63a661},
     0x745fac,
     0x7cf754,
     0x52c8d0,
     0x79b56c},
    {"1.1",
     0x6a9304,
     0x4194c0,
     0x76505c,
     0x787a90,
     0x4aaff0,
     0x7cfa74,
     0x62cc30,
     0x62cd60,
     {0x442f1c, 0x4435a5, 0x4449f6, 0x4a6b16, 0x4a6c7e, 0x6386e1},
     0x743fac,
     0x7ccac0,
     0x52ca60,
     0x79956c},
    {"1.2",
     0x6a930c,
     0x419780,
     0x76505c,
     0x787a90,
     0x4ab5c0,
     0x7cfa7c,
     0x62cd80,
     0x62ceb0,
     {0x4431ac, 0x443835, 0x444c86, 0x4a7126, 0x4a728e, 0x638861},
     0x743fac,
     0x7ccac8,
     0x52cfe0,
     0x79956c},
};
// The id table's slots: an id's low 15 bits (0x485ebf).
constexpr uint32_t kIdSlots = 0x8000;

float asFloat(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

} // namespace

Error HostedInterfaceTrace::attach(GameProcess &game, const std::string &version) {
    const Addresses *at = nullptr;
    for (const Addresses &a : kReleases)
        if (version == a.version)
            at = &a;
    const x86::Win32Process::Module *program = game.program();
    if (!at || !program)
        return Error::fail("The interface's trace knows only releases 1.0, 1.1 and 1.2");
    _table = at->table;
    _pass0 = at->pass;
    _ids = at->ids;
    _planets = at->planets;
    _hit = at->hit;
    _random = at->random;
    _draw = at->draw;
    _share = at->share;
    _drawn = at->drawn;
    _camera = at->camera;
    _director = at->director;
    _chase = at->chase;
    _chaseStatics = at->statics;
    _chaseMode = 0;
    _chaseSeconds.clear();
    _chaseFrame = false;
    _hits.clear();
    _programLow = program->base;
    _programHigh = program->base + program->size;
    Cpu &cpu = game.cpu();
    _methods.clear();
    _low = UINT32_MAX;
    _high = 0;
    for (int slot = 0; slot < kScriptInterfaceSlots; ++slot) {
        const uint32_t method = cpu.read32(_table + 4 * uint32_t(slot));
        const auto [it, added] = _methods.emplace(method, slot);
        if (!added)
            it->second = -1;
        _low = std::min(_low, method);
        _high = std::max(_high, method);
    }
    _pending.clear();
    _variables.clear();
    _pass = 0;
    _calls = 0;
    _untold = 0;
    _done = false;
    // The missions' DLLs are the program's .dsl and .drl files (0x41b029).
    x86::Win32Process *process = &game.process();
    _process = process;
    _given.clear();
    process->inputTaken = [this](uint64_t input) { taken(input); };
    _place = [process](uint32_t address) -> std::string {
        const x86::Win32Process::Module *m = process->moduleContaining(address);
        if (!m || m->name.size() < 4)
            return {};
        const std::string ext = fs::toLower(m->name.substr(m->name.size() - 4));
        if (ext != ".dsl" && ext != ".drl")
            return {};
        char buf[24];
        std::snprintf(buf, sizeof buf, "+0x%x", address - m->base);
        return m->name + buf;
    };
    cpu.transferTrace = [this](Cpu &c, uint32_t from) { transfer(c, from); };
    return Error::success();
}

// The object in an id table's slot, with the state the missions ask of:
// one whose own id (+0x2c) is the slot's, as 0x485e70 registers it.
bool HostedInterfaceTrace::object(const Cpu &cpu, uint32_t slot, TracedObject &out) const {
    const uint32_t id = cpu.read32(_ids + 8 * slot);
    const uint32_t o = cpu.read32(_ids + 8 * slot + 4);
    if (!(id & 0x80000000u) || (id & (kIdSlots - 1)) != slot || !o || !cpu.valid(o, 0x150) ||
        cpu.read32(o + 0x2c) != id)
        return false;
    out.id = int32_t(id);
    out.team = int32_t(cpu.read32(o + 0x128));
    out.craft = (cpu.read32(o + 0x18) & 8) != 0;
    out.dead = cpu.read8(o + 0x14f) != 0;
    out.removed = cpu.read8(o + 0x2b) != 0;
    for (uint32_t i = 0; i < 3; ++i)
        out.at[i] = asFloat(cpu.read32(o + 0xe8 + 4 * i));
    return true;
}

// The objects in the id table, by id.
void HostedInterfaceTrace::input(const std::string &what) {
    if (!_done && _process && _process->lastInput())
        _given[_process->lastInput()] = what;
}

void HostedInterfaceTrace::taken(uint64_t input) {
    const auto it = _given.find(input);
    if (it == _given.end())
        return;
    if (!_done && line)
        line(traceInputLine(it->second));
    _given.erase(it);
}

void HostedInterfaceTrace::objects(const Cpu &cpu) const {
    std::map<int32_t, TracedObject> found;
    for (uint32_t slot = 0; slot < kIdSlots; ++slot) {
        TracedObject t;
        if (object(cpu, slot, t))
            found[t.id] = t;
    }
    for (const auto &[id, t] : found)
        line(traceObjectLine(t));
    // The crafts' hulls (+0x1c0) and shields (+0x1c4), each a ShipSystem
    // its health at +0x10; the shields' hit points at +0x40.
    for (const auto &[id, t] : found) {
        const uint32_t o = cpu.read32(_ids + 8 * (uint32_t(id) & (kIdSlots - 1)) + 4);
        if (!t.craft || !cpu.valid(o, 0x1c8))
            continue;
        const uint32_t hull = cpu.read32(o + 0x1c0);
        const uint32_t shields = cpu.read32(o + 0x1c4);
        if (!hull || !cpu.valid(hull, 0x14))
            continue;
        const bool hasShields = shields && cpu.valid(shields, 0x44);
        line(traceHullLine(id, asFloat(cpu.read32(hull + 0x10)), hasShields,
                           hasShields ? asFloat(cpu.read32(shields + 0x40)) : 0));
    }
}

// The crafts with a smooth control (+0x2e0), by id: their node's matrix
// ([+4]+0x54: right, up, forward, position) and velocity (+0x118).
void HostedInterfaceTrace::flights(const Cpu &cpu) const {
    std::map<int32_t, TracedFlight> found;
    for (uint32_t slot = 0; slot < kIdSlots; ++slot) {
        TracedObject t;
        if (!object(cpu, slot, t) || !t.craft || t.removed)
            continue;
        const uint32_t o = cpu.read32(_ids + 8 * slot + 4);
        const uint32_t node = cpu.valid(o, 0x2e4) ? cpu.read32(o + 4) : 0;
        if (!cpu.read32(o + 0x2e0) || !cpu.valid(node, 0x84))
            continue;
        TracedFlight f;
        f.id = t.id;
        for (uint32_t i = 0; i < 3; ++i) {
            f.up[i] = asFloat(cpu.read32(node + 0x60 + 4 * i));
            f.forward[i] = asFloat(cpu.read32(node + 0x6c + 4 * i));
            f.at[i] = asFloat(cpu.read32(node + 0x78 + 4 * i));
            f.velocity[i] = asFloat(cpu.read32(o + 0x118 + 4 * i));
        }
        found[t.id] = f;
    }
    for (const auto &[id, f] : found)
        line(traceFlightLine(f));
}

// The render camera (its matrix at +0x28: right, up, forward, place; its
// field of view at +0x238), and the director's tracks (+0x24 to +0x30:
// the eye's progress at +4, each done at +0x59), as 0x620720 reads them.
void HostedInterfaceTrace::camera(const Cpu &cpu) {
    TracedCamera c;
    const uint32_t director = cpu.read32(_director);
    if (director && cpu.valid(director, 0x34)) {
        c.director = true;
        c.done = true;
        for (uint32_t i = 0; i < 4; ++i) {
            const uint32_t track = cpu.read32(director + 0x24 + 4 * i);
            if (!cpu.valid(track, 0x5c))
                continue;
            if (i == 0)
                c.progress = asFloat(cpu.read32(track + 4));
            c.done = c.done && cpu.read8(track + 0x59) != 0;
        }
    }
    const uint32_t camera = cpu.read32(_camera);
    if (camera && cpu.valid(camera, 0x23c)) {
        for (uint32_t i = 0; i < 3; ++i) {
            c.up[i] = asFloat(cpu.read32(camera + 0x34 + 4 * i));
            c.forward[i] = asFloat(cpu.read32(camera + 0x40 + 4 * i));
            c.at[i] = asFloat(cpu.read32(camera + 0x4c + 4 * i));
        }
        c.fov = asFloat(cpu.read32(camera + 0x238));
    }
    // The game camera's, from the statics its frame keeps (0x52b9a0) and
    // the mode it last ran for: the seconds at +0x10c, the angles at
    // +0x60, the ship's matrix at +0x78.
    if (_chaseMode && cpu.valid(_chaseMode, 0x2e8)) {
        const uint32_t at = _chaseStatics;
        c.chase = int(cpu.read32(_chaseMode + 0x268));
        c.seconds = std::move(_chaseSeconds);
        if (_chaseFrame)
            c.seconds.push_back(asFloat(cpu.read32(at + 0x10c)));
        c.pitch = asFloat(cpu.read32(at + 0x60));
        c.yaw = asFloat(cpu.read32(at + 0x64));
        for (uint32_t i = 0; i < 3; ++i)
            c.target[i] = asFloat(cpu.read32(_chaseMode + 0x2dc + 4 * i));
        for (uint32_t i = 0; i < 12; ++i)
            c.ship[i] = asFloat(cpu.read32(at + 0x78 + 4 * i));
    }
    _chaseSeconds.clear();
    _chaseFrame = false;
    line(traceCameraLine(c));
}

// The planets' turning, from the list of them (a pointer to its begin
// and end at +4 and +8, as 0x4abfe6 walks it), by id.
void HostedInterfaceTrace::spins(const Cpu &cpu) const {
    const uint32_t list = cpu.read32(_planets);
    if (!list || !cpu.valid(list, 12))
        return;
    std::map<int32_t, float> found;
    for (uint32_t at = cpu.read32(list + 4), end = cpu.read32(list + 8); at < end && cpu.valid(at, 4); at += 4) {
        const uint32_t o = cpu.read32(at);
        if (cpu.valid(o, 0xfc))
            found[int32_t(cpu.read32(o + 0x2c))] = asFloat(cpu.read32(o + 0xf8));
    }
    for (const auto &[id, spin] : found)
        line(traceSpinLine(id, spin));
}

// The game's variables, each the static a getter gives (`mov eax, imm32`,
// 0xb8): all at the first pass, those changed since at the others.
void HostedInterfaceTrace::variables(const Cpu &cpu) {
    for (const GameObjectGetter &g : gameObjectGetters()) {
        if (g.type == GameClass::kCharacter)
            continue;
        const uint32_t method = cpu.read32(_table + uint32_t(g.offset));
        if (cpu.read8(method) != 0xb8)
            continue;
        const uint32_t value = cpu.read32(cpu.read32(method + 1) + 0x20);
        const auto it = _variables.find(g.offset);
        if (it != _variables.end() && it->second == value)
            continue;
        _variables[g.offset] = value;
        line(traceVariableLine(g.offset, value));
    }
}

// The slot a call into the interface was made through: the table's entry
// its `call dword ptr [reg + disp]` (or `jmp`) read, when the register
// holds the table; else the method's, when no other slot has it.
int HostedInterfaceTrace::slotOfCall(const Cpu &cpu, uint32_t from, uint32_t method) const {
    if (from && cpu.read8(from) == 0xff) {
        const uint8_t modrm = cpu.read8(from + 1);
        const int mod = modrm >> 6;
        const int rm = modrm & 7;
        const int op = (modrm >> 3) & 7;
        if ((op == 2 || op == 4) && mod != 3 && rm != 4 && !(mod == 0 && rm == 5)) {
            uint32_t disp = 0;
            if (mod == 1)
                disp = uint32_t(int32_t(int8_t(cpu.read8(from + 2))));
            else if (mod == 2)
                disp = cpu.read32(from + 2);
            const uint32_t entry = cpu.reg[rm] + disp;
            if (cpu.reg[rm] == _table && disp % 4 == 0 && disp < 4u * kScriptInterfaceSlots &&
                cpu.read32(entry) == method)
                return int(disp);
        }
    }
    const auto it = _methods.find(method);
    return it == _methods.end() || it->second < 0 ? -1 : 4 * it->second;
}

void HostedInterfaceTrace::transfer(Cpu &cpu, uint32_t from) {
    if (_done)
        return;
    const uint32_t eip = cpu.eip;
    const uint32_t esp = cpu.reg[Cpu::ESP];
    if (!_hits.empty() && eip == _hits.back().returnTo && esp == _hits.back().esp) {
        // Dead (+0x14f) at its end, and not as it began: the hit killed it.
        const PendingHit hit = _hits.back();
        _hits.pop_back();
        if (line && cpu.read8(hit.craft + 0x14f) != 0)
            line(traceDiedLine(hit.id));
        return;
    }
    if ((eip == _draw || eip == _share) && _pass > 0) {
        // The side's and the height's are plain draws, the others shares.
        const uint32_t back = cpu.read32(esp);
        for (size_t k = 0; k < _drawn.size(); ++k)
            if (back == _drawn[k] && (eip == _share) == (k != 1 && k != 2)) {
                // A pulse's wait may draw from another generator (0x63a649).
                const uint32_t generator = cpu.read32(_random);
                if (cpu.reg[Cpu::ECX] != generator)
                    continue;
                TracedDraw d;
                d.kind = TracedDraw::Kind(k);
                d.state = generator && cpu.valid(generator, 8) ? cpu.read32(generator + 4) : 0;
                if (line)
                    line(traceDrawLine(d));
            }
        return;
    }
    if (eip == _hit && _pass > 0) {
        // Its one argument, the damage's seven words (0x4aaf5c); a stdcall's 0xc taken off (0x4ab21c).
        const uint32_t craft = cpu.reg[Cpu::ECX];
        const uint32_t damage = cpu.read32(esp + 4);
        const uint32_t generator = cpu.read32(_random);
        if (!cpu.valid(craft, 0x150) || !cpu.valid(damage, 0x1c))
            return;
        TracedHit h;
        h.target = int32_t(cpu.read32(craft + 0x2c));
        h.amount = asFloat(cpu.read32(damage));
        h.system = int32_t(cpu.read32(damage + 4));
        h.kind = int32_t(cpu.read32(damage + 8));
        h.attacker = int32_t(cpu.read32(damage + 0x10));
        h.weapon = int32_t(cpu.read32(damage + 0x18));
        h.state = generator && cpu.valid(generator, 8) ? cpu.read32(generator + 4) : 0;
        if (line)
            line(traceHitLine(h));
        if (cpu.read8(craft + 0x14f) == 0)
            _hits.push_back({cpu.read32(esp), esp + 0x10, craft, h.target});
        return;
    }
    if (!_pending.empty() && eip == _pending.back().returnTo && esp == _pending.back().esp) {
        const Pending call = std::move(_pending.back());
        _pending.pop_back();
        ++_calls;
        if (!line)
            return;
        line(traceLine(cpu, _place, call.offset, call.args, cpu.reg[Cpu::EAX], cpu.fpu.regs[cpu.fpu.top & 7]));
        // A spawn answers its object's id (0x40c0ec), 0 for none.
        TracedObject made;
        if (call.offset == 0x358 && cpu.reg[Cpu::EAX] && object(cpu, cpu.reg[Cpu::EAX] & (kIdSlots - 1), made))
            line(traceSpawnLine(made));
        return;
    }
    if (eip == _chase) {
        // Only an active mode's frame moves the camera (+0x240, 0x52c8d4).
        const uint32_t mode = cpu.reg[Cpu::ECX];
        if (cpu.valid(mode, 0x2e8) && cpu.read8(mode + 0x240)) {
            // The frame before's seconds, as it left them ([0x79b678]).
            if (_chaseFrame)
                _chaseSeconds.push_back(asFloat(cpu.read32(_chaseStatics + 0x10c)));
            _chaseFrame = true;
            _chaseMode = mode;
        }
        return;
    }
    if (eip == _pass0) {
        if (passes && _pass >= passes) {
            _done = true;
            return;
        }
        ++_pass;
        if (traceObjectsAt(_pass) && line)
            objects(cpu);
        if (flightFrom && _pass >= flightFrom && line)
            flights(cpu);
        if (_pass == 1 && line)
            spins(cpu);
        if (line)
            camera(cpu);
        if (line) {
            variables(cpu);
            line(tracePassLine(_pass, asFloat(cpu.read32(esp + 4))));
        }
        return;
    }
    if (eip < _low || eip > _high || !_methods.count(eip))
        return;
    // The program's own calls of its interface aren't the missions'; a
    // mission's jump to a method as its last (ScriptInit's to +0x4bc)
    // returns to the program.
    if (from >= _programLow && from < _programHigh)
        return;
    const uint32_t returnTo = cpu.read32(esp);
    const int offset = slotOfCall(cpu, from, eip);
    if (offset < 0) {
        ++_untold;
        return;
    }
    const MethodAbi abi = scriptInterfaceMethod(offset / 4);
    if (abi.pops < 0)
        return;
    Pending call;
    call.returnTo = returnTo;
    call.offset = offset;
    // A variadic method's `this` is its first argument; its fixed ones
    // follow, as the native host counts them.
    uint32_t args = esp + 4;
    int shown = abi.pops / 4;
    if (abi.variadic) {
        args += 4;
        shown = offset == 0x334 ? 2 : 4;
    }
    for (int i = 0; i < shown; ++i)
        call.args.push_back(cpu.read32(args + 4 * uint32_t(i)));
    call.esp = esp + 4 + (abi.variadic ? 0 : uint32_t(abi.pops));
    _pending.push_back(std::move(call));
}

} // namespace reluva::stlegacy
